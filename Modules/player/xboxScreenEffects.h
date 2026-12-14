#ifndef NEWAGE_XBOX_SCREEN_EFFECTS_H_
#define NEWAGE_XBOX_SCREEN_EFFECTS_H_

#include <xtl.h>
#include "DemoPlayer.h"

namespace mutalisk
{

// Full screen effects of the PSP release on the Xbox: colored flash, fade to black and bloom.
// The bloom does what ScreenEffects.fx does on Windows, with texture stages in place of pixel shaders:
// bright areas (color - threshold) into a 128 x 128 buffer, blurred across and down twice with up to
// eight taps, four texture stages per pass, then added to the frame, which the constant blend color scales.
class ScreenEffects
{
  public:
    ScreenEffects();

  // throws std::runtime_error when the buffers cannot be created
    void onCreateDevice(IDirect3DDevice8 &device);

  // must be called between BeginScene() and EndScene()
    void flash(D3DCOLOR color, float intensity, bool replace);
    void fade(float intensity);
    void bloom(BaseDemoPlayer::PostProcessSettings const &settings);

  private:
    struct Tap
    {
        float u, v;
    };
  // in pixels of the target, or in texels of the source
    struct Rect
    {
        float left, top, width, height;
    };
    static Rect square(unsigned size);

    void blendColor(D3DCOLOR color, D3DCOLOR sourceFactor, D3DBLEND targetBlend);
    void setFlatStates();
    void blurPass(IDirect3DTexture8 *source, IDirect3DTexture8 *target, float stepU, float stepV, unsigned quality);
  // a quad over the target rectangle, sampling the source rectangle of each of the given stages' textures,
  // offset by its tap, in texels
    void drawQuad(Rect const &target, Rect const &source, Tap const *taps, unsigned tapCount);

    IDirect3DDevice8 *mDevice;
    com_ptr<IDirect3DTexture8> mBright;
    com_ptr<IDirect3DTexture8> mScratch;
  // a texture header over the back buffer's memory, so that the frame is read without a copy
    D3DTexture mFrame;
};

} // namespace mutalisk

#endif // NEWAGE_XBOX_SCREEN_EFFECTS_H_
