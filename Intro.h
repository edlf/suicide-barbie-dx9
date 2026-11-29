#ifndef INTRO_H_
#define INTRO_H_

#include <d3d9.h>
#include <d3dx9.h>
#include <string>
#include <vector>
#include <Modules/mutalisk/com_ptr.h>

// The animated intro of the PSP release: looping logo, blinking dots, group name and the PSP logo.
// It is drawn at the PSP resolution and stretched to the back buffer.
class Intro
{
public:
  Intro();

  // throws std::runtime_error when the data cannot be loaded
  void onCreateDevice(IDirect3DDevice9& device, std::string const& dataFolder);
  // Warning: the render targets live in the default pool, release them before a device reset.
  HRESULT onResetDevice();
  void onLostDevice();
  void onDestroyDevice();

  void advance(float seconds);
  // must be called between BeginScene() and EndScene()
  void render();
  void skip();
  bool isFinished() const;

private:
  typedef com_ptr<IDirect3DTexture9> Texture;

  enum Image { CenterDot, WhiteDot, BlueDot, RedDot, TextLeft, TextRight, LogoLeft, LogoRight, ImageCount };

  Texture loadImage(std::string const& path) const;
  std::vector<Texture> loadFrames(std::string const& path) const;

  void drawStep();
  void drawLogoLoop(float time, float fadeOut);
  void drawDots(float time, float fadeOut);
  void drawGroupName(float time, float fadeOut);
  void drawPspLogo(float time);
  // weights in the range 0..255: a target weight of zero selects alpha blending
  void drawBlended(IDirect3DTexture9* texture, int x, int y, int sourceWeight, int targetWeight);
  void drawTexture(IDirect3DTexture9* texture, int x, int y, D3DCOLOR color);
  void clearArea(int left, int top, int width, int height);
  void drawRectangle(float left, float top, float width, float height, D3DCOLOR color);

  IDirect3DDevice9* mDevice;
  Texture mImages[ImageCount];
  std::vector<Texture> mWideFrames;
  std::vector<Texture> mNarrowFrames;
  // drawn to alternately and never cleared, which leaves the trails of the PSP double buffering
  Texture mBuffers[2];
  com_ptr<IDirect3DStateBlock9> mSavedState;

  float mElapsed;
  int mSteps;
  int mLoopFrame;
  int mBlinkFrame;
};

#endif // INTRO_H_
