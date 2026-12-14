#include "dx9ScreenEffects.h"

namespace mutalisk
{

namespace
{
  // same resolution as the PSP bloom buffers, the blur offsets depend on it
unsigned const BloomSize = 128;
unsigned const MaxBlurQuality = 4;

com_ptr<IDirect3DSurface9> surfaceOf(IDirect3DTexture9 *texture)
{
    com_ptr<IDirect3DSurface9> surface;
    texture->GetSurfaceLevel(0, &surface);
    return surface;
}

D3DCOLOR grey(unsigned level)
{
    return D3DCOLOR_ARGB(255, level, level, level);
}
} // namespace

struct ScreenEffects::Quad
{
    float x, y, z, rhw;
    D3DCOLOR color;
    float u, v;

    enum
    {
        Format = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1
    };
};

HRESULT ScreenEffects::onCreateDevice(IDirect3DDevice9 &device, wchar_t const *effectPath)
{
    mDevice = &device;
    mEffect = 0;
    return D3DXCreateEffectFromFileW(&device, effectPath, NULL, NULL, D3DXFX_NOT_CLONEABLE, NULL, &mEffect, NULL);
}

HRESULT ScreenEffects::onResetDevice()
{
    com_ptr<IDirect3DSurface9> backBuffer;
    D3DSURFACE_DESC description;
    HRESULT result = mDevice->GetRenderTarget(0, &backBuffer);
    if (FAILED(result))
    {
        return result;
    }
    backBuffer->GetDesc(&description);

    mSceneCopy = 0;
    mBright = 0;
    mScratch = 0;
    mSavedState = 0;
    result = mDevice->CreateTexture(description.Width, description.Height, 1, D3DUSAGE_RENDERTARGET, description.Format, D3DPOOL_DEFAULT, &mSceneCopy, NULL);
    if (SUCCEEDED(result))
    {
        result = mDevice->CreateTexture(BloomSize, BloomSize, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &mBright, NULL);
    }
    if (SUCCEEDED(result))
    {
        result = mDevice->CreateTexture(BloomSize, BloomSize, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &mScratch, NULL);
    }
    if (SUCCEEDED(result))
    {
        result = mDevice->CreateStateBlock(D3DSBT_ALL, &mSavedState);
    }
    if (SUCCEEDED(result))
    {
        result = mEffect->OnResetDevice();
    }
    return result;
}

void ScreenEffects::onLostDevice()
{
    mSceneCopy = 0;
    mBright = 0;
    mScratch = 0;
    mSavedState = 0;
    if (mEffect != 0)
    {
        mEffect->OnLostDevice();
    }
}

void ScreenEffects::onDestroyDevice()
{
    onLostDevice();
    mEffect = 0;
}

void ScreenEffects::flash(D3DCOLOR color, float intensity, bool replace)
{
    unsigned const level = static_cast<unsigned>(intensity * 255.0f);
    blendColor(color, grey(level), replace ? D3DBLEND_ZERO : D3DBLEND_ONE);
}

void ScreenEffects::fade(float intensity)
{
    unsigned const remaining = 255 - static_cast<unsigned>(intensity * 255.0f);
  // scales the frame by the source alpha
    blendColor(D3DCOLOR_ARGB(remaining, 0, 0, 0), grey(0), D3DBLEND_SRCALPHA);
}

void ScreenEffects::blendColor(D3DCOLOR color, D3DCOLOR sourceFactor, D3DBLEND targetBlend)
{
    D3DSURFACE_DESC description;
    surfaceOf(mSceneCopy)->GetDesc(&description);

    mSavedState->Capture();
    mDevice->SetPixelShader(NULL);
    mDevice->SetTexture(0, NULL);
    mDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
    mDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    mDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    mDevice->SetRenderState(D3DRS_BLENDFACTOR, sourceFactor);
    mDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_BLENDFACTOR);
    mDevice->SetRenderState(D3DRS_DESTBLEND, targetBlend);
    mDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    mDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    mDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    mDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    drawQuad(color, static_cast<float>(description.Width), static_cast<float>(description.Height));
    mSavedState->Apply();
}

void ScreenEffects::drawQuad(D3DCOLOR color, float width, float height)
{
  // Warning: the half pixel offset maps texels to pixels in Direct3D 9.
    float const left = -0.5f;
    float const top = -0.5f;
    Quad const corners[4] = {
        {left, top, 0.0f, 1.0f, color, 0.0f, 0.0f},
        {left + width, top, 0.0f, 1.0f, color, 1.0f, 0.0f},
        {left, top + height, 0.0f, 1.0f, color, 0.0f, 1.0f},
        {left + width, top + height, 0.0f, 1.0f, color, 1.0f, 1.0f},
    };
    mDevice->SetVertexShader(NULL);
    mDevice->SetFVF(Quad::Format);
    mDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(Quad));
}

void ScreenEffects::drawTexture(IDirect3DTexture9 *source, IDirect3DTexture9 *target, char const *technique)
{
    com_ptr<IDirect3DSurface9> targetSurface = surfaceOf(target);
    D3DSURFACE_DESC description;
    targetSurface->GetDesc(&description);
    mDevice->SetRenderTarget(0, targetSurface);
    drawPass(source, technique, description.Width, description.Height);
}

void ScreenEffects::drawPass(IDirect3DTexture9 *source, char const *technique, unsigned width, unsigned height)
{
    mEffect->SetTexture("tSource", source);
    mEffect->SetTechnique(technique);
    UINT passes = 0;
    mEffect->Begin(&passes, D3DXFX_DONOTSAVESTATE);
    mEffect->BeginPass(0);
    drawQuad(D3DCOLOR_ARGB(255, 255, 255, 255), static_cast<float>(width), static_cast<float>(height));
    mEffect->EndPass();
    mEffect->End();
}

void ScreenEffects::bloom(BaseDemoPlayer::PostProcessSettings const &settings)
{
    if (settings.strength <= 0.0f || settings.srcModifier == 0)
    {
        return;
    }

    com_ptr<IDirect3DSurface9> backBuffer;
    com_ptr<IDirect3DSurface9> depthBuffer;
    mDevice->GetRenderTarget(0, &backBuffer);
    mDevice->GetDepthStencilSurface(&depthBuffer);
    mDevice->StretchRect(backBuffer, NULL, surfaceOf(mSceneCopy), NULL, D3DTEXF_NONE);

    mSavedState->Capture();
    mDevice->SetDepthStencilSurface(NULL);
    mDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);

    extractBrightAreas(settings.threshold);
    blur(settings.strength, settings.quality);

    mDevice->SetRenderTarget(0, backBuffer);
    composite(settings.srcModifier, settings.dstModifier);

    mDevice->SetDepthStencilSurface(depthBuffer);
    mSavedState->Apply();
}

void ScreenEffects::extractBrightAreas(unsigned threshold)
{
    D3DXCOLOR const cut(grey(threshold));
    mEffect->SetVector("vThreshold", reinterpret_cast<D3DXVECTOR4 const *>(&cut));
    drawTexture(mSceneCopy, mBright, "Threshold");
}

void ScreenEffects::blur(float strength, unsigned quality)
{
    quality = (quality < 2u) ? 2u : (quality > MaxBlurQuality) ? MaxBlurQuality : quality;
    float const spread = strength * static_cast<float>(2 + MaxBlurQuality - quality);
    float const step = 0.5f * spread / static_cast<float>(BloomSize);

    int const iterations = 2;
    for (int iteration = 0; iteration < iterations; ++iteration)
    {
        blurPass(mBright, mScratch, D3DXVECTOR2(step, 0.0f), quality);
        blurPass(mScratch, mBright, D3DXVECTOR2(0.0f, step), quality);
    }
}

void ScreenEffects::blurPass(IDirect3DTexture9 *source, IDirect3DTexture9 *target, D3DXVECTOR2 const &step, unsigned quality)
{
    D3DXVECTOR4 offsets[MaxBlurQuality * 2];
    float weights[MaxBlurQuality * 2];
    for (unsigned pair = 0; pair < MaxBlurQuality; ++pair)
    {
        float const distance = static_cast<float>(2 * pair + 1);
        offsets[2 * pair] = D3DXVECTOR4(step.x * distance, step.y * distance, 0.0f, 0.0f);
        offsets[2 * pair + 1] = D3DXVECTOR4(-step.x * distance, -step.y * distance, 0.0f, 0.0f);
        weights[2 * pair] = weights[2 * pair + 1] = (pair < quality) ? 1.0f / (2 * quality) : 0.0f;
    }
    mEffect->SetVectorArray("vSampleOffsets", offsets, MaxBlurQuality * 2);
    mEffect->SetFloatArray("fSampleWeights", weights, MaxBlurQuality * 2);

  // unbind the target before sampling from the other buffer
    mDevice->SetTexture(0, NULL);
    drawTexture(source, target, "Blur");
}

void ScreenEffects::composite(unsigned sourceWeight, unsigned targetWeight)
{
    D3DSURFACE_DESC description;
    surfaceOf(mSceneCopy)->GetDesc(&description);

    mDevice->SetRenderState(D3DRS_BLENDFACTOR, grey(targetWeight));
    mEffect->SetFloat("fIntensity", sourceWeight / 255.0f);
    drawPass(mBright, "Scale", description.Width, description.Height);
}

} // namespace mutalisk
