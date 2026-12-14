#include "xboxCommonEffectImpl.h"

#include <math.h>

using namespace mutalisk;
using namespace mutalisk::effects;

mutalisk::effects::Context mutalisk::effects::gContext;

namespace
{
float saturate(float value)
{
    return (value < 0.0f) ? 0.0f : (value > 1.0f) ? 1.0f : value;
}

D3DCOLORVALUE colorValue(float r, float g, float b, float a)
{
    D3DCOLORVALUE c = {r, g, b, a};
    return c;
}

D3DCOLORVALUE colorValue(mutalisk::data::Color const &c)
{
    return colorValue(c.r, c.g, c.b, c.a);
}

D3DCOLORVALUE colorValue(D3DXCOLOR const &c)
{
    return colorValue(c.r, c.g, c.b, c.a);
}

D3DCOLOR packed(D3DCOLORVALUE const &c)
{
    return D3DCOLOR_COLORVALUE(saturate(c.r), saturate(c.g), saturate(c.b), saturate(c.a));
}

  // the light's color less its ambient, which the DirectionalExt light adds on both sides
D3DCOLORVALUE overAmbient(mutalisk::data::Color const &color, mutalisk::data::Color const &ambient)
{
    return colorValue(saturate(color.r - ambient.r), saturate(color.g - ambient.g), saturate(color.b - ambient.b), saturate(color.a - ambient.a));
}

D3DVECTOR vector(float x, float y, float z)
{
    D3DVECTOR v = {x, y, z};
    return v;
}

  // Direct3D lights are infinite in range unless told otherwise
float const LightRange = 1.0e15f;
} // namespace

size_t CommonEffectImpl::organizeLightsInPasses(BaseEffect::Input::Lights const &lights, std::vector<LightsPerPass> &lightsInPasses)
{
    size_t estimatedPassCount = (max(1, lights.count) - 1) / 4 + 1;
    lightsInPasses.reserve(estimatedPassCount);

    unsigned light = 0;
    for (unsigned q = 0; q < estimatedPassCount; ++q)
    {
        LightsPerPass pass;
        pass.count = 0;
        for (unsigned w = 0; w < 4 && light < lights.count; ++w, ++light)
        {
            pass.lights[w] = &lights.data[light];
            pass.matrices[w] = &lights.matrices[light];
            ++pass.count;
        }
        lightsInPasses.push_back(pass);
    }

    if (lightsInPasses.empty())
    {
        LightsPerPass emptyPass;
        emptyPass.count = 0;
        lightsInPasses.push_back(emptyPass);
    }
    return estimatedPassCount;
}

void CommonEffectImpl::setupLights(LightsPerPass const &input)
{
    D3DCOLORVALUE ambient = colorValue(0, 0, 0, 0);
    unsigned hardwareLight = 0;
    float alpha = 0.0f;

    for (unsigned q = 0; q < input.count; ++q)
    {
        ASSERT(q < MAX_LIGHTS);
        ASSERT(input.lights[q]);
        ASSERT(input.matrices[q]);

        data::scene::Light const &light = *input.lights[q];
        D3DXMATRIX const &worldMatrix = *input.matrices[q];
        D3DXVECTOR3 lightDir(worldMatrix._31, worldMatrix._32, worldMatrix._33);
        D3DXVec3Normalize(&lightDir, &lightDir);

        D3DLIGHT8 native;
        ZeroMemory(&native, sizeof(native));
        native.Diffuse = colorValue(light.diffuse);
        native.Range = LightRange;
        native.Attenuation0 = light.attenuation[0];
        native.Attenuation1 = light.attenuation[1];
        native.Attenuation2 = light.attenuation[2];
        if (native.Attenuation0 == 0.0f && native.Attenuation1 == 0.0f && native.Attenuation2 == 0.0f)
        {
            native.Attenuation0 = 1.0f;
        }

    // the shader lights a surface by dot(normal, lightDir): the light travels along -lightDir
        switch (light.type)
        {
        case data::scene::Light::Directional:
            native.Type = D3DLIGHT_DIRECTIONAL;
            native.Direction = vector(-lightDir.x, -lightDir.y, -lightDir.z);
            break;
        case data::scene::Light::Point:
            native.Type = D3DLIGHT_POINT;
            native.Position = vector(worldMatrix._41, worldMatrix._42, worldMatrix._43);
            break;
        case data::scene::Light::Spot:
      // Warning: Direct3D's falloff differs from the shader's pow(cos - cos(phi), 2) by a constant factor.
            native.Type = D3DLIGHT_SPOT;
            native.Position = vector(worldMatrix._41, worldMatrix._42, worldMatrix._43);
            native.Direction = vector(lightDir.x, lightDir.y, lightDir.z);
            native.Theta = 0.0f;
            native.Phi = 2.0f * light.phi;
            native.Falloff = 2.0f;
            break;
        case data::scene::Light::DirectionalExt:
      // lerp(ambient, diffuse, dot) in front and lerp(ambient, aux0, -dot) behind: two lights over the ambient
            native.Type = D3DLIGHT_DIRECTIONAL;
            native.Diffuse = overAmbient(light.diffuse, light.ambient);
            native.Direction = vector(-lightDir.x, -lightDir.y, -lightDir.z);
            device().SetLight(hardwareLight, &native);
            device().LightEnable(hardwareLight++, TRUE);

            native.Diffuse = overAmbient(light.diffuseAux0, light.ambient);
            native.Direction = vector(lightDir.x, lightDir.y, lightDir.z);
            break;
        }
        device().SetLight(hardwareLight, &native);
        device().LightEnable(hardwareLight++, TRUE);

        ambient.r += light.ambient.r;
        ambient.g += light.ambient.g;
        ambient.b += light.ambient.b;

    // As on PSP: the alpha of a lit surface comes from the ambient alpha of the lights,
    // without lights blended materials (glass) are invisible apart from their reflection.
        alpha += light.ambient.a;
    }

    for (; hardwareLight < MAX_HARDWARE_LIGHTS; ++hardwareLight)
    {
        device().LightEnable(hardwareLight, FALSE);
    }

    device().SetRenderState(D3DRS_LIGHTING, TRUE);
    ambient.a = 1.0f;
    device().SetRenderState(D3DRS_AMBIENT, packed(ambient));
    gContext.litAlpha = saturate(alpha);
}

void CommonEffectImpl::setupConstantColor(ColorT const &color)
{
    for (unsigned light = 0; light < MAX_HARDWARE_LIGHTS; ++light)
    {
        device().LightEnable(light, FALSE);
    }
    device().SetRenderState(D3DRS_LIGHTING, TRUE);
    device().SetRenderState(D3DRS_AMBIENT, packed(colorValue(color.r, color.g, color.b, 1.0f)));

    ZeroMemory(&gContext.material, sizeof(gContext.material));
    gContext.material.Ambient = colorValue(1, 1, 1, 1);
    gContext.material.Diffuse = colorValue(0, 0, 0, 1);
    gContext.vertexColorTint = colorValue(1, 1, 1, 1);
    gContext.litAlpha = 1.0f;
}

void CommonEffectImpl::setupSurface(BaseEffect::Input const &input)
{
    ASSERT(input.surface);
    BaseEffect::Input::Surface const &surface = *input.surface;

  // as the shader: the material ambient is the diffuse color
    ZeroMemory(&gContext.material, sizeof(gContext.material));
    gContext.material.Diffuse = colorValue(surface.diffuse);
    gContext.material.Ambient = colorValue(surface.diffuse);
    gContext.material.Emissive = colorValue(surface.emissive);
    gContext.vertexColorTint = colorValue(surface.diffuse);
    gContext.opacity = 1.0f - surface.transparency;

    TextureT *diffuseTexture = const_cast<TextureT *>(surface.diffuseTexture);
    gContext.textured = (diffuseTexture != 0);
    device().SetTexture(0, diffuseTexture);
    device().SetTextureStageState(0, D3DTSS_ADDRESSU, surface.xTexWrap);
    device().SetTextureStageState(0, D3DTSS_ADDRESSV, surface.yTexWrap);
    device().SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
    device().SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
  // A scrolled texture (the logo's letters, revealed by scrolling v) clamps to its edge rows past the scroll, as on
  // the PSP: an outline row on one side, a transparent row on the other. Those rows are one texel thick, and the
  // smaller mip levels blend them with their neighbours, so the hidden letters would show early: the full size only.
    bool const scrolled = surface.uOffset != 0.0f || surface.vOffset != 0.0f || surface.uScale != 1.0f || surface.vScale != 1.0f;
    device().SetTextureStageState(0, D3DTSS_MIPFILTER, scrolled ? D3DTEXF_NONE : D3DTEXF_LINEAR);

  // uv * scale + offset: two texture coordinates are transformed as (u, v, 1)
    D3DXMATRIX uv;
    D3DXMatrixIdentity(&uv);
    uv._11 = surface.uScale;
    uv._22 = surface.vScale;
    uv._31 = surface.uOffset;
    uv._32 = surface.vOffset;
    device().SetTransform(D3DTS_TEXTURE0, &uv);
    device().SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_PASSTHRU | 0);
    device().SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);

    bool const alphaBlendEnable = !((surface.srcBlend == D3DBLEND_ONE) && (surface.dstBlend == D3DBLEND_ZERO));
    device().SetRenderState(D3DRS_ALPHABLENDENABLE, alphaBlendEnable);
    device().SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
    device().SetRenderState(D3DRS_SRCBLEND, surface.srcBlend);
    device().SetRenderState(D3DRS_DESTBLEND, surface.dstBlend);

    device().SetRenderState(D3DRS_CULLMODE, gContext.reflected ? D3DCULL_CCW : D3DCULL_CW);
}

void CommonEffectImpl::setupSphereMap(BaseEffect::Input const &input)
{
    ASSERT(input.surface);
    ASSERT(input.matrices);
    BaseEffect::Input::Surface const &surface = *input.surface;

    TextureT *envmapTexture = const_cast<TextureT *>(surface.envmapTexture);
    gContext.textured = (envmapTexture != 0);
    device().SetTexture(0, envmapTexture);
    device().SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
    device().SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);

  // The shader maps the world normal N along the camera axes: u = 0.5 + 0.5 * dot(N, right),
  // with right = the view matrix's first column with y negated (up: the second column), as the PSP does.
  // From the camera space normal n = N * V, N = n * transpose(V), so dot(N, right) = dot(n, V * right).
    D3DXMATRIX const &view = input.matrices[BaseEffect::ViewMatrix];
    float const sign[3] = {1.0f, -1.0f, 1.0f};
    D3DXMATRIX sphere;
    D3DXMatrixIdentity(&sphere);
    for (int axis = 0; axis < 2; ++axis)
    {
        for (int row = 0; row < 3; ++row)
        {
            float sum = 0.0f;
            for (int column = 0; column < 3; ++column)
            {
                sum += view.m[row][column] * view.m[column][axis] * sign[column];
            }
            sphere.m[row][axis] = 0.5f * sum;
        }
        sphere.m[3][axis] = 0.5f;
    }
    sphere.m[2][2] = 0.0f;
    device().SetTransform(D3DTS_TEXTURE0, &sphere);
    device().SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACENORMAL);
    device().SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);

    device().SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    device().SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
    device().SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);

    setupConstantColor(surface.ambient);
    gContext.opacity = 1.0f;
}

void CommonEffectImpl::setAlpha(float alpha)
{
    gContext.litAlpha = alpha;
}

void CommonEffectImpl::setupGeometry(BaseEffect::Input const &input)
{
    ASSERT(input.matrices);
    device().SetTransform(D3DTS_WORLD, &input.matrices[BaseEffect::WorldMatrix]);
    device().SetTransform(D3DTS_VIEW, &input.matrices[BaseEffect::ViewMatrix]);
    device().SetTransform(D3DTS_PROJECTION, &input.matrices[BaseEffect::ProjMatrix]);
}

void CommonEffectImpl::setupBuffers(BaseEffect::Input const &input)
{
    ASSERT(input.bufferControl);
    BaseEffect::Input::BufferControl const &bufferControl = *input.bufferControl;

    device().SetRenderState(
        D3DRS_COLORWRITEENABLE,
        (bufferControl.colorWriteEnable) ? D3DCOLORWRITEENABLE_ALPHA | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_RED : 0);
    device().SetRenderState(D3DRS_ZWRITEENABLE, bufferControl.zWriteEnable);
    device().SetRenderState(D3DRS_ZENABLE, bufferControl.zReadEnable);
    device().SetRenderState(D3DRS_ZFUNC, (bufferControl.zEqual) ? D3DCMP_EQUAL : D3DCMP_LESSEQUAL);
}

IDirect3DDevice8 &CommonEffectImpl::device() const
{
    ASSERT(gContext.device);
    return *gContext.device;
}

void CommonEffectImpl::begin()
{
    passIndex = ~0U;
    device().SetRenderState(D3DRS_NORMALIZENORMALS, TRUE);
    device().SetRenderState(D3DRS_SPECULARENABLE, FALSE);
    device().SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
}

void CommonEffectImpl::end()
{
}

void CommonEffectImpl::pass(unsigned i)
{
    passIndex = i;
}

void mutalisk::effects::commitDraw(bool vertexColors)
{
    IDirect3DDevice8 &device = *gContext.device;

  // with vertex colors, they take the place of the material color, which then tints the result instead
    D3DCOLORVALUE tint = colorValue(1, 1, 1, 1);
    device.SetRenderState(D3DRS_COLORVERTEX, vertexColors);
    if (vertexColors)
    {
        device.SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1);
        device.SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_COLOR1);
        tint = gContext.vertexColorTint;
    }
    else
    {
        device.SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_MATERIAL);
        device.SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_MATERIAL);
    }
    device.SetMaterial(&gContext.material);

    tint.a = gContext.litAlpha * gContext.opacity;
    device.SetRenderState(D3DRS_TEXTUREFACTOR, packed(tint));

    if (gContext.textured)
    {
        device.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        device.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        device.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        device.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        device.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        device.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
    }
    else
    {
        device.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        device.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
        device.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        device.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
    }
    device.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
    device.SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
    device.SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    device.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    device.SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
    device.SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
    device.SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
}
