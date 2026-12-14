#include "Intro.h"
#include <Modules/player/xboxScreenArea.h>

#include <stdexcept>

// The drawing of the intro on the Xbox. The images and buffers are not powers of two, so they are
// linear textures, which the Xbox addresses in texels instead of 0..1.

namespace
{
struct Vertex
{
    float x, y, z, rhw;
    D3DCOLOR color;
    float u, v;
};
DWORD const VertexFormat = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1;

D3DCOLOR grey(int level)
{
    return D3DCOLOR_ARGB(level, level, level, level);
}

com_ptr<IDirect3DSurface8> surfaceOf(IDirect3DTexture8 *texture)
{
    com_ptr<IDirect3DSurface8> surface;
    texture->GetSurfaceLevel(0, &surface);
    return surface;
}
} // namespace

Intro::Texture Intro::loadImage(std::string const &path) const
{
    Texture texture;
    HRESULT const result = D3DXCreateTextureFromFileExA(mDevice,
                                                        path.c_str(),
                                                        D3DX_DEFAULT,
                                                        D3DX_DEFAULT,
                                                        1,
                                                        0,
                                                        D3DFMT_LIN_A8R8G8B8,
                                                        D3DPOOL_MANAGED,
                                                        D3DX_FILTER_NONE,
                                                        D3DX_FILTER_NONE,
                                                        0,
                                                        NULL,
                                                        NULL,
                                                        &texture);
    if (FAILED(result))
    {
        throw std::runtime_error("cannot load intro image: " + path);
    }
    return texture;
}

Intro::Texture Intro::createFrame(unsigned width, unsigned height, std::vector<unsigned char> const &levels) const
{
    Texture frame;
    D3DLOCKED_RECT locked;
    if (FAILED(mDevice->CreateTexture(width, height, 1, 0, D3DFMT_LIN_X8R8G8B8, D3DPOOL_MANAGED, &frame)) || FAILED(frame->LockRect(0, &locked, NULL, 0)))
    {
        throw std::runtime_error("cannot create a texture for the intro animation");
    }

    for (unsigned pixel = 0; pixel < width * height; ++pixel)
    {
        unsigned const level = levels[pixel];
        D3DCOLOR *const row = reinterpret_cast<D3DCOLOR *>(static_cast<char *>(locked.pBits) + (pixel / width) * locked.Pitch);
        row[pixel % width] = D3DCOLOR_XRGB(level, level, level);
    }
    frame->UnlockRect(0);
    return frame;
}

HRESULT Intro::onResetDevice()
{
    onLostDevice();
    com_ptr<IDirect3DSurface8> backBuffer;
    com_ptr<IDirect3DSurface8> depthBuffer;
    mDevice->GetRenderTarget(&backBuffer);
    mDevice->GetDepthStencilSurface(&depthBuffer);

    HRESULT result = S_OK;
    for (int buffer = 0; buffer < 2 && SUCCEEDED(result); ++buffer)
    {
        result = mDevice->CreateTexture(ScreenWidth, ScreenHeight, 1, D3DUSAGE_RENDERTARGET, D3DFMT_LIN_X8R8G8B8, D3DPOOL_DEFAULT, &mBuffers[buffer]);
        if (SUCCEEDED(result))
        {
            mDevice->SetRenderTarget(surfaceOf(mBuffers[buffer]), NULL);
            mDevice->Clear(0, NULL, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
        }
    }
    mDevice->SetRenderTarget(backBuffer, depthBuffer);
    return result;
}

void Intro::onLostDevice()
{
    mBuffers[0] = 0;
    mBuffers[1] = 0;
}

void Intro::onDestroyDevice()
{
    onLostDevice();
    for (int image = 0; image < ImageCount; ++image)
    {
        mImages[image] = 0;
    }
    mWideFrames.clear();
    mNarrowFrames.clear();
}

void Intro::beginRender()
{
    mBackBuffer = 0;
    mDepthBuffer = 0;
    mDevice->GetRenderTarget(&mBackBuffer);
    mDevice->GetDepthStencilSurface(&mDepthBuffer);

    mDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
    mDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
    mDevice->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    mDevice->SetRenderState(D3DRS_STENCILENABLE, FALSE);
    mDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    mDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    mDevice->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
    mDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    mDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    mDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    mDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    mDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    mDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    mDevice->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
    mDevice->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
    mDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    mDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    mDevice->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
    mDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
    mDevice->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
    mDevice->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
    mDevice->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
}

void Intro::selectBuffer(int buffer)
{
    mDevice->SetRenderTarget(surfaceOf(mBuffers[buffer]), NULL);
    mutalisk::ScreenArea const screen = {0, 0, ScreenWidth, ScreenHeight};
    mutalisk::setViewport(*mDevice, screen);
}

// stretches the PSP screen over the picture, cut off at the screen's edges in fill mode
void Intro::endRender(int buffer)
{
    mDevice->SetRenderTarget(mBackBuffer, mDepthBuffer);
    mutalisk::ScreenArea const &area = mutalisk::screenArea();
    mutalisk::setViewport(*mDevice, area);

    mDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    mDevice->SetTexture(0, mBuffers[buffer]);
    float left, top, width, height;
    area.pictureRect(left, top, width, height);
    drawRectangle(left, top, width, height, D3DCOLOR_XRGB(255, 255, 255), static_cast<float>(ScreenWidth), static_cast<float>(ScreenHeight));
    mDevice->SetTexture(0, NULL);

    mBackBuffer = 0;
    mDepthBuffer = 0;
}

void Intro::drawBlended(IDirect3DTexture8 *texture, int x, int y, int sourceWeight, int targetWeight)
{
    mDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    mDevice->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
    if (targetWeight == 0)
    {
        mDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        mDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    }
    else
    {
    // the source weight goes into the vertex color, the target weight into the constant blend color
        mDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
        mDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_CONSTANTCOLOR);
        mDevice->SetRenderState(D3DRS_BLENDCOLOR, grey(targetWeight));
    }
    drawTexture(texture, x, y, grey(sourceWeight));
}

void Intro::drawTexture(IDirect3DTexture8 *texture, int x, int y, D3DCOLOR color)
{
    D3DSURFACE_DESC description;
    texture->GetLevelDesc(0, &description);
    mDevice->SetTexture(0, texture);
    float const width = static_cast<float>(description.Width);
    float const height = static_cast<float>(description.Height);
    drawRectangle(static_cast<float>(x), static_cast<float>(y), width, height, color, width, height);
}

void Intro::clearArea(int left, int top, int width, int height)
{
    D3DRECT const area = {left, top, left + width, top + height};
    mDevice->Clear(1, &area, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
}

void Intro::drawRectangle(float left, float top, float width, float height, D3DCOLOR color, float uMax, float vMax)
{
  // the half pixel offset maps texels to pixels, as in Direct3D 9
    left -= 0.5f;
    top -= 0.5f;
    Vertex const corners[4] = {
        {left, top, 0.0f, 1.0f, color, 0.0f, 0.0f},
        {left + width, top, 0.0f, 1.0f, color, uMax, 0.0f},
        {left, top + height, 0.0f, 1.0f, color, 0.0f, vMax},
        {left + width, top + height, 0.0f, 1.0f, color, uMax, vMax},
    };
    mDevice->SetVertexShader(VertexFormat);
    mDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(Vertex));
}
