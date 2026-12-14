#include "Intro.h"
#include "D3DLeakCheck.h"

#include <stdexcept>

// The drawing of the intro with Direct3D 9.

namespace
{
struct Vertex
{
    float x, y, z, rhw;
    D3DCOLOR color;
    float u, v;

    enum
    {
        Format = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1
    };
};

D3DCOLOR grey(int level)
{
    return D3DCOLOR_ARGB(level, level, level, level);
}

com_ptr<IDirect3DSurface9> surfaceOf(IDirect3DTexture9 *texture)
{
    com_ptr<IDirect3DSurface9> surface;
    texture->GetSurfaceLevel(0, &surface);
    return surface;
}

  // held only between beginRender() and endRender()
com_ptr<IDirect3DSurface9> gBackBuffer;
com_ptr<IDirect3DSurface9> gDepthBuffer;
} // namespace

Intro::Texture Intro::loadImage(std::string const &path) const
{
    Texture texture;
    HRESULT const result = D3DXCreateTextureFromFileExA(mDevice,
                                                        path.c_str(),
                                                        D3DX_DEFAULT_NONPOW2,
                                                        D3DX_DEFAULT_NONPOW2,
                                                        1,
                                                        0,
                                                        D3DFMT_A8R8G8B8,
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
    if (FAILED(mDevice->CreateTexture(width, height, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &frame, NULL)) || FAILED(frame->LockRect(0, &locked, NULL, 0)))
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
    HRESULT result = S_OK;
    for (int buffer = 0; buffer < 2 && SUCCEEDED(result); ++buffer)
    {
        result = mDevice->CreateTexture(ScreenWidth, ScreenHeight, 1, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &mBuffers[buffer], NULL);
        if (SUCCEEDED(result))
        {
            result = mDevice->ColorFill(surfaceOf(mBuffers[buffer]), NULL, D3DCOLOR_XRGB(0, 0, 0));
        }
    }
    if (SUCCEEDED(result))
    {
        result = mDevice->CreateStateBlock(D3DSBT_ALL, &mSavedState);
    }
    return result;
}

void Intro::onLostDevice()
{
  // a held back buffer makes the device reset fail and keeps the device alive
#if D3D_LEAK_CHECK
    if (gBackBuffer || gDepthBuffer)
    {
        leakcheck::report("[D3D leak] the intro still holds the back or depth buffer: beginRender() without endRender()\n");
    }
#endif
    gBackBuffer = 0;
    gDepthBuffer = 0;
    mBuffers[0] = 0;
    mBuffers[1] = 0;
    mSavedState = 0;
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
    gBackBuffer = 0;
    gDepthBuffer = 0;
    mDevice->GetRenderTarget(0, &gBackBuffer);
    mDevice->GetDepthStencilSurface(&gDepthBuffer);
    mSavedState->Capture();

    mDevice->SetDepthStencilSurface(NULL);
    mDevice->SetVertexShader(NULL);
    mDevice->SetPixelShader(NULL);
    mDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
    mDevice->SetRenderState(D3DRS_STENCILENABLE, FALSE);
    mDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    mDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    mDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
    mDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    mDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    mDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    mDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    mDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    mDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    mDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    mDevice->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    mDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    mDevice->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    mDevice->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
}

void Intro::selectBuffer(int buffer)
{
    mDevice->SetRenderTarget(0, surfaceOf(mBuffers[buffer]));
}

void Intro::endRender(int buffer)
{
  // drawn rather than copied with StretchRect, which cannot stretch into a multisampled back buffer
    D3DSURFACE_DESC target;
    gBackBuffer->GetDesc(&target);
    mDevice->SetRenderTarget(0, gBackBuffer);
    mDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    mDevice->SetTexture(0, mBuffers[buffer]);
    drawRectangle(0.0f, 0.0f, static_cast<float>(target.Width), static_cast<float>(target.Height), D3DCOLOR_ARGB(255, 255, 255, 255), 1.0f, 1.0f);
    mDevice->SetTexture(0, NULL);
    mDevice->SetDepthStencilSurface(gDepthBuffer);
    mSavedState->Apply();
    gBackBuffer = 0;
    gDepthBuffer = 0;
}

void Intro::drawBlended(IDirect3DTexture9 *texture, int x, int y, int sourceWeight, int targetWeight)
{
    mDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    if (targetWeight == 0)
    {
        mDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        mDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    }
    else
    {
    // the source weight goes into the vertex color, Direct3D has only one constant blend factor
        mDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
        mDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_BLENDFACTOR);
        mDevice->SetRenderState(D3DRS_BLENDFACTOR, grey(targetWeight));
    }
    drawTexture(texture, x, y, grey(sourceWeight));
}

void Intro::drawTexture(IDirect3DTexture9 *texture, int x, int y, D3DCOLOR color)
{
    D3DSURFACE_DESC description;
    texture->GetLevelDesc(0, &description);
    mDevice->SetTexture(0, texture);
    drawRectangle(
        static_cast<float>(x), static_cast<float>(y), static_cast<float>(description.Width), static_cast<float>(description.Height), color, 1.0f, 1.0f);
}

void Intro::clearArea(int left, int top, int width, int height)
{
    D3DRECT const area = {left, top, left + width, top + height};
    mDevice->Clear(1, &area, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
}

void Intro::drawRectangle(float left, float top, float width, float height, D3DCOLOR color, float uMax, float vMax)
{
  // Warning: the half pixel offset maps texels to pixels in Direct3D 9.
    left -= 0.5f;
    top -= 0.5f;
    Vertex const corners[4] = {
        {left, top, 0.0f, 1.0f, color, 0.0f, 0.0f},
        {left + width, top, 0.0f, 1.0f, color, uMax, 0.0f},
        {left, top + height, 0.0f, 1.0f, color, 0.0f, vMax},
        {left + width, top + height, 0.0f, 1.0f, color, uMax, vMax},
    };
    mDevice->SetFVF(Vertex::Format);
    mDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(Vertex));
}
