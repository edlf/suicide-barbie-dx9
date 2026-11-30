#ifndef XBOX_DEBUG_TEXT_H_
#define XBOX_DEBUG_TEXT_H_

// Text on screen without a font file, for errors: the retail kernel shows no debug output.
// Upper case letters, digits and some punctuation; lower case is drawn as upper case.

#include <xtl.h>

namespace debug_text
{
  // draws between BeginScene() and EndScene(); wraps near the right edge of the viewport
  void draw(IDirect3DDevice8& device, char const* text, float left, float top, float scale, D3DCOLOR color);
  // the width of the longest line, in pixels
  float width(char const* text, float scale);
  // a rectangle blended over the screen by the color's alpha
  void fill(IDirect3DDevice8& device, float left, float top, float width, float height, D3DCOLOR color);
}

#endif // XBOX_DEBUG_TEXT_H_
