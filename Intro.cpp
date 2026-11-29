#include "Intro.h"

#include <fstream>
#include <stdexcept>

namespace
{
  int const ScreenWidth = 480;
  int const ScreenHeight = 272;
  float const StepsPerSecond = 60.0f;
  float const Duration = 11.0f;
  float const PspLogoStart = 8.0f;

  D3DCOLOR const White = 0xffffffff;

  struct Vertex
  {
    float x, y, z, rhw;
    D3DCOLOR color;
    float u, v;

    enum { Format = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1 };
  };

  float saturate(float value)
  {
    return (value < 0.0f) ? 0.0f : (value > 1.0f) ? 1.0f : value;
  }

  D3DCOLOR grey(int level)
  {
    return D3DCOLOR_ARGB(level, level, level, level);
  }

  com_ptr<IDirect3DSurface9> surfaceOf(IDirect3DTexture9* texture)
  {
    com_ptr<IDirect3DSurface9> surface;
    texture->GetSurfaceLevel(0, &surface);
    return surface;
  }
}

Intro::Intro()
: mDevice(0), mElapsed(0.0f), mSteps(0), mLoopFrame(0), mBlinkFrame(0)
{
}

void Intro::onCreateDevice(IDirect3DDevice9& device, std::string const& dataFolder)
{
  mDevice = &device;
  mElapsed = 0.0f;
  mSteps = 0;

  char const* const fileNames[ImageCount] = { "o2.tga", "v.tga", "b.tga", "o.tga", "tA.tga", "tB.tga", "pspA.tga", "pspB.tga" };
  for(int image = 0; image < ImageCount; ++image)
    mImages[image] = loadImage(dataFolder + fileNames[image]);
  mWideFrames = loadFrames(dataFolder + "loop128.bin");
  mNarrowFrames = loadFrames(dataFolder + "loop16.bin");
}

Intro::Texture Intro::loadImage(std::string const& path) const
{
  Texture texture;
  HRESULT const result = D3DXCreateTextureFromFileExA(mDevice, path.c_str(), D3DX_DEFAULT_NONPOW2, D3DX_DEFAULT_NONPOW2, 1, 0,
    D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, D3DX_FILTER_NONE, D3DX_FILTER_NONE, 0, NULL, NULL, &texture);
  if(FAILED(result))
    throw std::runtime_error("cannot load intro image: " + path);
  return texture;
}

// the file stores four grey levels, two bits per pixel, in the order written by CompressIntroAnim
std::vector<Intro::Texture> Intro::loadFrames(std::string const& path) const
{
  std::ifstream file(path.c_str(), std::ios::binary);
  unsigned header[3] = { 0, 0, 0 };
  if(file.read(reinterpret_cast<char*>(header), sizeof(header)).fail())
    throw std::runtime_error("cannot load intro animation: " + path);
  unsigned const frameCount = header[0];
  unsigned const width = header[1];
  unsigned const height = header[2];

  std::vector<unsigned> packed(width * height / 16);
  std::vector<Texture> frames(frameCount);
  for(unsigned frame = 0; frame < frameCount; ++frame)
  {
    if(file.read(reinterpret_cast<char*>(&packed[0]), packed.size() * sizeof(unsigned)).fail())
      throw std::runtime_error("intro animation is truncated: " + path);

    D3DLOCKED_RECT locked;
    if(FAILED(mDevice->CreateTexture(width, height, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &frames[frame], NULL))
      || FAILED(frames[frame]->LockRect(0, &locked, NULL, 0)))
      throw std::runtime_error("cannot create a texture for: " + path);

    for(unsigned pixel = 0; pixel < width * height; ++pixel)
    {
      // sixteen pixels per word: four bytes for each of the bit pairs, from the highest pair down
      unsigned const word = packed[pixel / 16];
      unsigned const shift = 8 * (pixel % 4) + 6 - 2 * ((pixel % 16) / 4);
      unsigned const level = ((word >> shift) & 3) * 0x55;
      D3DCOLOR* const row = reinterpret_cast<D3DCOLOR*>(static_cast<char*>(locked.pBits) + (pixel / width) * locked.Pitch);
      row[pixel % width] = D3DCOLOR_XRGB(level, level, level);
    }
    frames[frame]->UnlockRect(0);
  }
  return frames;
}

HRESULT Intro::onResetDevice()
{
  onLostDevice();
  HRESULT result = S_OK;
  for(int buffer = 0; buffer < 2 && SUCCEEDED(result); ++buffer)
  {
    result = mDevice->CreateTexture(ScreenWidth, ScreenHeight, 1, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8,
      D3DPOOL_DEFAULT, &mBuffers[buffer], NULL);
    if(SUCCEEDED(result))
      result = mDevice->ColorFill(surfaceOf(mBuffers[buffer]), NULL, D3DCOLOR_XRGB(0, 0, 0));
  }
  if(SUCCEEDED(result))
    result = mDevice->CreateStateBlock(D3DSBT_ALL, &mSavedState);
  return result;
}

void Intro::onLostDevice()
{
  mBuffers[0] = 0;
  mBuffers[1] = 0;
  mSavedState = 0;
}

void Intro::onDestroyDevice()
{
  onLostDevice();
  for(int image = 0; image < ImageCount; ++image)
    mImages[image] = 0;
  mWideFrames.clear();
  mNarrowFrames.clear();
}

void Intro::advance(float seconds)
{
  mElapsed += seconds;
}

void Intro::skip()
{
  mElapsed = Duration;
}

bool Intro::isFinished() const
{
  return mElapsed >= Duration;
}

void Intro::render()
{
  com_ptr<IDirect3DSurface9> backBuffer;
  com_ptr<IDirect3DSurface9> depthBuffer;
  mDevice->GetRenderTarget(0, &backBuffer);
  mDevice->GetDepthStencilSurface(&depthBuffer);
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

  // the PSP animation runs at a fixed 60 steps per second
  int const dueSteps = static_cast<int>((mElapsed < Duration ? mElapsed : Duration) * StepsPerSecond);
  while(mSteps < dueSteps)
  {
    ++mSteps;
    mDevice->SetRenderTarget(0, surfaceOf(mBuffers[mSteps % 2]));
    drawStep();
  }

  mDevice->SetRenderTarget(0, backBuffer);
  mDevice->SetDepthStencilSurface(depthBuffer);
  mSavedState->Apply();
  mDevice->StretchRect(surfaceOf(mBuffers[mSteps % 2]), NULL, backBuffer, NULL, D3DTEXF_LINEAR);
}

void Intro::drawStep()
{
  float const time = mSteps / StepsPerSecond;
  if(time > PspLogoStart)
  {
    drawPspLogo(time);
    return;
  }

  float const fadeOutStart = 6.5f;
  float const fadeOut = (time > fadeOutStart) ? saturate(1.0f - (time - fadeOutStart)) : 1.0f;
  drawLogoLoop(time, fadeOut);
  drawDots(time + 3.0f, fadeOut);
  drawGroupName(time, fadeOut);
}

void Intro::drawLogoLoop(float time, float fadeOut)
{
  float const strength = saturate(time) * fadeOut;
  mLoopFrame = (mLoopFrame + 1) % static_cast<int>(mWideFrames.size());
  drawBlended(mWideFrames[mLoopFrame], 168, 48, static_cast<int>(200 * strength), static_cast<int>(160 * strength));
  drawBlended(mNarrowFrames[mLoopFrame], 168 + 128, 48, static_cast<int>(200 * strength), static_cast<int>(160 * strength));

  float const dotStrength = saturate(time * 2.0f) * fadeOut;
  drawBlended(mImages[CenterDot], 168 + 49, 88, static_cast<int>(255 * dotStrength), 0);
}

void Intro::drawDots(float time, float fadeOut)
{
  struct Dot { int column; int row; Image image; };
  Dot const dots[] = {
    { 1, 0, WhiteDot }, { 0, 1, WhiteDot }, { 1, 1, RedDot },   { 2, 1, WhiteDot }, { 1, 2, WhiteDot }, { 3, 0, WhiteDot },
    { 3, 1, WhiteDot }, { 4, 1, WhiteDot }, { 3, 2, WhiteDot }, { 5, 1, WhiteDot }, { 4, 2, WhiteDot }, { 6, 0, WhiteDot },
    { 6, 1, WhiteDot }, { 5, 2, WhiteDot }, { 6, 2, WhiteDot }, { 7, 2, WhiteDot }, { 8, 2, BlueDot },
  };
  int const dotCount = _countof(dots);
  int const dotSpacing = 15;
  float const appearStart = 5.1f;
  float const appearEnd = 5.88f;
  float const blinkDuration = 0.26f;

  clearArea(100, 172, 280, 70);

  float const progress = (time - appearStart) / (appearEnd - appearStart);
  int const visible = static_cast<int>(dotCount * saturate(progress));
  int const steady = static_cast<int>(dotCount * saturate(progress - blinkDuration));
  int const blinkPhase = (++mBlinkFrame >> 1) & 1;

  for(int dot = 0; dot < visible; ++dot)
  {
    bool const lit = dot < steady || (blinkPhase ^ (dot & 1));
    drawBlended(mImages[dots[dot].image], 166 + dots[dot].column * dotSpacing, 175 + dots[dot].row * dotSpacing,
      lit ? static_cast<int>(255 * fadeOut) : 0, 0);
  }
}

void Intro::drawGroupName(float time, float fadeOut)
{
  float const appearStart = 3.5f;
  if(time <= appearStart)
    return;

  int const alpha = static_cast<int>(255 * saturate(time - appearStart) * fadeOut);
  drawBlended(mImages[TextLeft], 160, 225, alpha, 0);
  drawBlended(mImages[TextRight], 160 + 128, 225, alpha, 0);
}

void Intro::drawPspLogo(float time)
{
  float const fadeOutStart = 9.5f;
  float const mirrored = (time > fadeOutStart) ? time - (time - fadeOutStart) * 2.0f : time;
  int const alpha = static_cast<int>(255 * saturate(mirrored - PspLogoStart));

  clearArea(0, 0, ScreenWidth, ScreenHeight);
  drawBlended(mImages[LogoLeft], 90, 72, alpha, 0);
  drawBlended(mImages[LogoRight], 90 + 256, 72, alpha, 0);
}

void Intro::drawBlended(IDirect3DTexture9* texture, int x, int y, int sourceWeight, int targetWeight)
{
  mDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
  if(targetWeight == 0)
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

void Intro::drawTexture(IDirect3DTexture9* texture, int x, int y, D3DCOLOR color)
{
  D3DSURFACE_DESC description;
  texture->GetLevelDesc(0, &description);
  mDevice->SetTexture(0, texture);
  drawRectangle(static_cast<float>(x), static_cast<float>(y),
    static_cast<float>(description.Width), static_cast<float>(description.Height), color);
}

void Intro::clearArea(int left, int top, int width, int height)
{
  D3DRECT const area = { left, top, left + width, top + height };
  mDevice->Clear(1, &area, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
}

void Intro::drawRectangle(float left, float top, float width, float height, D3DCOLOR color)
{
  // Warning: the half pixel offset maps texels to pixels in Direct3D 9.
  left -= 0.5f;
  top -= 0.5f;
  Vertex const corners[4] = {
    { left,         top,          0.0f, 1.0f, color, 0.0f, 0.0f },
    { left + width, top,          0.0f, 1.0f, color, 1.0f, 0.0f },
    { left,         top + height, 0.0f, 1.0f, color, 0.0f, 1.0f },
    { left + width, top + height, 0.0f, 1.0f, color, 1.0f, 1.0f },
  };
  mDevice->SetFVF(Vertex::Format);
  mDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(Vertex));
}
