#ifndef NEWAGE_XBOX_SCREEN_AREA_H_
#define NEWAGE_XBOX_SCREEN_AREA_H_

#include <xtl.h>

namespace mutalisk
{

// The part of the back buffer the demo draws into. The scenes and the intro are framed for the PSP's
// 480 x 272 screen, a little narrower than 16:9. The back buffer goes out at 4:3 or 16:9, whatever its
// size in pixels, so the picture keeps the PSP's shape in a centred band, with black bars where the
// TV is wider or taller: thin ones at the sides on a 16:9 TV, wide ones above and below on a 4:3 TV.
// In fill mode on a 16:9 TV the picture covers the whole screen instead: it is enlarged until the bars
// are gone, keeping its shape, and the part that no longer fits is cut off (crop > 1).
struct ScreenArea
{
    DWORD left, top, width, height;
  // how much larger than the area the picture is across and down, centred on it: the rest is cut off
    float cropX = 1.0f, cropY = 1.0f;

    static ScreenArea whole(DWORD bufferWidth, DWORD bufferHeight)
    {
        ScreenArea const area = {0, 0, bufferWidth, bufferHeight};
        return area;
    }

  // the PSP picture over the whole of a 16:9 TV, cut at the top and bottom or at the sides
    static ScreenArea fill(DWORD bufferWidth, DWORD bufferHeight)
    {
        float const pictureAspect = 480.0f / 272.0f;
        float const screenAspect = 16.0f / 9.0f;
        ScreenArea area = whole(bufferWidth, bufferHeight);
        if (pictureAspect < screenAspect)
        {
            area.cropY = screenAspect / pictureAspect;
        }
        else
        {
            area.cropX = pictureAspect / screenAspect;
        }
        return area;
    }

  // the rectangle the whole picture would take, reaching past the area where it is cut off
    void pictureRect(float &pictureLeft, float &pictureTop, float &pictureWidth, float &pictureHeight) const
    {
        pictureWidth = width * cropX;
        pictureHeight = height * cropY;
        pictureLeft = static_cast<float>(left) - (pictureWidth - width) * 0.5f;
        pictureTop = static_cast<float>(top) - (pictureHeight - height) * 0.5f;
    }

  // the PSP picture on a TV of the given shape, for a back buffer of the given size
    static ScreenArea fit(DWORD bufferWidth, DWORD bufferHeight, bool widescreen)
    {
        float const pictureAspect = 480.0f / 272.0f;
        float const screenAspect = widescreen ? 16.0f / 9.0f : 4.0f / 3.0f;
        ScreenArea area = whole(bufferWidth, bufferHeight);
    // even sizes, so that the bars on both sides are the same
        if (pictureAspect < screenAspect)
        {
            area.width = static_cast<DWORD>(bufferWidth * pictureAspect / screenAspect) & ~1u;
        }
        else
        {
            area.height = static_cast<DWORD>(bufferHeight * screenAspect / pictureAspect) & ~1u;
        }
        area.left = (bufferWidth - area.width) / 2;
        area.top = (bufferHeight - area.height) / 2;
        return area;
    }
};

// set once, when the device is created
inline ScreenArea &screenArea()
{
    static ScreenArea area = {0, 0, 640, 480};
    return area;
}

// the viewport of the 3D drawing; Clear() without rectangles clears only the viewport
inline void setViewport(IDirect3DDevice8 &device, ScreenArea const &area)
{
    D3DVIEWPORT8 const viewport = {area.left, area.top, area.width, area.height, 0.0f, 1.0f};
    device.SetViewport(&viewport);
}

} // namespace mutalisk

#endif // NEWAGE_XBOX_SCREEN_AREA_H_
