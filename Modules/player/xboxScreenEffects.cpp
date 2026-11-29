#include "xboxScreenEffects.h"

#include <stdexcept>
#include <xgraphics.h>

namespace mutalisk
{

namespace
{
  // same resolution as the PSP bloom buffers, the blur offsets depend on it
  unsigned const BloomSize = 128;
  unsigned const MaxBlurQuality = 4;
  unsigned const MaxStages = 4;

  D3DCOLOR grey(unsigned level)
  {
    return D3DCOLOR_ARGB(255, level, level, level);
  }

  struct FlatVertex
  {
    float x, y, z, rhw;
    D3DCOLOR color;
  };
  DWORD const FlatVertexFormat = D3DFVF_XYZRHW | D3DFVF_DIFFUSE;

  struct TexturedVertex
  {
    float x, y, z, rhw;
    float uv[MaxStages][2];
  };
  DWORD const TexturedVertexFormat = D3DFVF_XYZRHW | D3DFVF_TEX4;

  com_ptr<IDirect3DSurface8> surfaceOf(IDirect3DTexture8* texture)
  {
    com_ptr<IDirect3DSurface8> surface;
    texture->GetSurfaceLevel(0, &surface);
    return surface;
  }
}

ScreenEffects::ScreenEffects()
: mDevice(0)
{
  ZeroMemory(&mFrame, sizeof(mFrame));
}

void ScreenEffects::onCreateDevice(IDirect3DDevice8& device)
{
  mDevice = &device;
  // linear, as render targets on the Xbox are; their texture coordinates are in texels
  if(FAILED(mDevice->CreateTexture(BloomSize, BloomSize, 1, D3DUSAGE_RENDERTARGET, D3DFMT_LIN_A8R8G8B8, D3DPOOL_DEFAULT, &mBright))
    || FAILED(mDevice->CreateTexture(BloomSize, BloomSize, 1, D3DUSAGE_RENDERTARGET, D3DFMT_LIN_A8R8G8B8, D3DPOOL_DEFAULT, &mScratch)))
    throw std::runtime_error("cannot create the bloom buffers");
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

void ScreenEffects::setFlatStates()
{
  mDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
  mDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
  mDevice->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
  mDevice->SetRenderState(D3DRS_STENCILENABLE, FALSE);
  mDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
  mDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
  mDevice->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
  mDevice->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
}

// color * sourceFactor + frame * targetBlend over the whole screen, as dx9ScreenEffects.cpp does with
// the blend factor of Direct3D 9: the Xbox has the constant blend color
void ScreenEffects::blendColor(D3DCOLOR color, D3DCOLOR sourceFactor, D3DBLEND targetBlend)
{
  com_ptr<IDirect3DSurface8> backBuffer;
  mDevice->GetRenderTarget(&backBuffer);
  D3DSURFACE_DESC description;
  backBuffer->GetDesc(&description);

  setFlatStates();
  mDevice->SetTexture(0, NULL);
  mDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
  mDevice->SetRenderState(D3DRS_BLENDCOLOR, sourceFactor);
  mDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_CONSTANTCOLOR);
  mDevice->SetRenderState(D3DRS_DESTBLEND, targetBlend);
  mDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
  mDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
  mDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
  mDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
  mDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
  mDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

  float const width = static_cast<float>(description.Width);
  float const height = static_cast<float>(description.Height);
  FlatVertex const corners[4] = {
    { 0.0f,  0.0f,   0.0f, 1.0f, color },
    { width, 0.0f,   0.0f, 1.0f, color },
    { 0.0f,  height, 0.0f, 1.0f, color },
    { width, height, 0.0f, 1.0f, color },
  };
  mDevice->SetVertexShader(FlatVertexFormat);
  mDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(FlatVertex));
  mDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
}

void ScreenEffects::drawQuad(float width, float height, float textureWidth, float textureHeight, Tap const* taps, unsigned tapCount)
{
  // the half pixel offset maps texels to pixels, as in Direct3D 9
  float const left = -0.5f, top = -0.5f;
  float const xs[4] = { left, left + width, left, left + width };
  float const ys[4] = { top, top, top + height, top + height };
  float const us[4] = { 0.0f, textureWidth, 0.0f, textureWidth };
  float const vs[4] = { 0.0f, 0.0f, textureHeight, textureHeight };

  TexturedVertex corners[4];
  ZeroMemory(corners, sizeof(corners));
  for(unsigned corner = 0; corner < 4; ++corner)
  {
    corners[corner].x = xs[corner];
    corners[corner].y = ys[corner];
    corners[corner].rhw = 1.0f;
    for(unsigned stage = 0; stage < tapCount; ++stage)
    {
      corners[corner].uv[stage][0] = us[corner] + taps[stage].u;
      corners[corner].uv[stage][1] = vs[corner] + taps[stage].v;
    }
  }
  mDevice->SetVertexShader(TexturedVertexFormat);
  mDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(TexturedVertex));
}

void ScreenEffects::bloom(BaseDemoPlayer::PostProcessSettings const& settings)
{
  if(settings.strength <= 0.0f || settings.srcModifier == 0 || !mBright)
    return;

  com_ptr<IDirect3DSurface8> backBuffer;
  com_ptr<IDirect3DSurface8> depthBuffer;
  mDevice->GetRenderTarget(&backBuffer);
  mDevice->GetDepthStencilSurface(&depthBuffer);
  D3DSURFACE_DESC description;
  backBuffer->GetDesc(&description);
  float const frameWidth = static_cast<float>(description.Width);
  float const frameHeight = static_cast<float>(description.Height);

  // the back buffer, read as a linear texture
  XGSetTextureHeader(description.Width, description.Height, 1, 0, D3DFMT_LIN_X8R8G8B8, 0, &mFrame, 0, description.Width * 4);
  mFrame.Data = backBuffer->Data;

  setFlatStates();
  mDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
  for(unsigned stage = 0; stage < MaxStages; ++stage)
  {
    mDevice->SetTextureStageState(stage, D3DTSS_TEXCOORDINDEX, stage);
    mDevice->SetTextureStageState(stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
    mDevice->SetTextureStageState(stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
    mDevice->SetTextureStageState(stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
    mDevice->SetTextureStageState(stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
    mDevice->SetTextureStageState(stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
    mDevice->SetTextureStageState(stage, D3DTSS_MIPFILTER, D3DTEXF_NONE);
  }

  // bright areas: saturate(frame - threshold)
  Tap const centre = { 0.0f, 0.0f };
  mDevice->SetRenderTarget(surfaceOf(mBright), NULL);
  mDevice->SetTexture(0, &mFrame);
  mDevice->SetRenderState(D3DRS_TEXTUREFACTOR, grey(settings.threshold));
  mDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SUBTRACT);
  mDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
  mDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
  mDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
  mDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
  mDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
  mDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
  drawQuad(static_cast<float>(BloomSize), static_cast<float>(BloomSize), frameWidth, frameHeight, &centre, 1);
  mDevice->SetTexture(0, NULL);

  // the blur of dx9ScreenEffects.cpp: the step in texels of the 128 x 128 buffers
  unsigned const quality = (settings.quality < 2u) ? 2u : (settings.quality > MaxBlurQuality) ? MaxBlurQuality : settings.quality;
  float const spread = settings.strength * static_cast<float>(2 + MaxBlurQuality - quality);
  float const step = 0.5f * spread;
  int const iterations = 2;
  for(int iteration = 0; iteration < iterations; ++iteration)
  {
    blurPass(mBright, mScratch, step, 0.0f, quality);
    blurPass(mScratch, mBright, 0.0f, step, quality);
  }

  // added to the frame: bright * source weight + frame * target weight
  mDevice->SetRenderTarget(backBuffer, depthBuffer);
  mDevice->SetTexture(0, mBright);
  mDevice->SetRenderState(D3DRS_TEXTUREFACTOR, grey(settings.srcModifier));
  mDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
  mDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
  mDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
  mDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
  mDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
  mDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
  mDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
  mDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
  mDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
  mDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_CONSTANTCOLOR);
  mDevice->SetRenderState(D3DRS_BLENDCOLOR, grey(settings.dstModifier));
  drawQuad(frameWidth, frameHeight, static_cast<float>(BloomSize), static_cast<float>(BloomSize), &centre, 1);

  mDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
  for(unsigned stage = 0; stage < MaxStages; ++stage)
  {
    mDevice->SetTexture(stage, NULL);
    mDevice->SetTextureStageState(stage, D3DTSS_TEXCOORDINDEX, stage);
  }
}

// taps at +-1, +-3, +-5, +-7 steps, the first 2 * quality of them, each weighted 1 / (2 * quality):
// four per pass, the stages summing them with multiply-add, the second pass added by blending
void ScreenEffects::blurPass(IDirect3DTexture8* source, IDirect3DTexture8* target, float stepU, float stepV, unsigned quality)
{
  Tap taps[MaxBlurQuality * 2];
  unsigned const tapCount = 2 * quality;
  for(unsigned pair = 0; pair < quality; ++pair)
  {
    float const distance = static_cast<float>(2 * pair + 1);
    Tap const forward = { stepU * distance, stepV * distance };
    Tap const backward = { -stepU * distance, -stepV * distance };
    taps[2 * pair] = forward;
    taps[2 * pair + 1] = backward;
  }
  unsigned const weight = static_cast<unsigned>(255.0f / tapCount + 0.5f);

  mDevice->SetRenderTarget(surfaceOf(target), NULL);
  mDevice->SetRenderState(D3DRS_TEXTUREFACTOR, grey(weight));
  for(unsigned first = 0; first < tapCount; first += MaxStages)
  {
    unsigned const count = (tapCount - first < MaxStages) ? tapCount - first : MaxStages;
    for(unsigned stage = 0; stage < count; ++stage)
    {
      mDevice->SetTexture(stage, source);
      if(stage == 0)
      {
        mDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        mDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        mDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
      }
      else
      {
        mDevice->SetTextureStageState(stage, D3DTSS_COLOROP, D3DTOP_MULTIPLYADD);
        mDevice->SetTextureStageState(stage, D3DTSS_COLORARG0, D3DTA_CURRENT);
        mDevice->SetTextureStageState(stage, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        mDevice->SetTextureStageState(stage, D3DTSS_COLORARG2, D3DTA_TFACTOR);
      }
      mDevice->SetTextureStageState(stage, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
      mDevice->SetTextureStageState(stage, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
    }
    if(count < MaxStages)
    {
      mDevice->SetTextureStageState(count, D3DTSS_COLOROP, D3DTOP_DISABLE);
      mDevice->SetTextureStageState(count, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    }

    // the first pass replaces, the next ones add
    mDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, first > 0);
    mDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
    mDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
    drawQuad(static_cast<float>(BloomSize), static_cast<float>(BloomSize),
      static_cast<float>(BloomSize), static_cast<float>(BloomSize), &taps[first], count);
  }
  mDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
  for(unsigned stage = 0; stage < MaxStages; ++stage)
    mDevice->SetTexture(stage, NULL);
}

} // namespace mutalisk
