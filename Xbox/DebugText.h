#ifndef XBOX_DEBUG_TEXT_H_
#define XBOX_DEBUG_TEXT_H_

// Text on screen without a font file, for errors: the retail kernel shows no debug output.
// Upper case letters, digits and some punctuation; lower case is drawn as upper case.

#include <xtl.h>
#include <vector>

namespace debug_text
{
  struct Box
  {
    float left, top, width, height;
    D3DCOLOR color;
  };

  // draws between BeginScene() and EndScene(); wraps near the right edge of the viewport
  void draw(IDirect3DDevice8& device, char const* text, float left, float top, float scale, D3DCOLOR color);
  // the boxes draw() fills for the text, to keep and fill again on later frames without laying it out
  void layout(IDirect3DDevice8& device, char const* text, float left, float top, float scale, D3DCOLOR color,
    std::vector<Box>& boxes);
  // the width of the longest line, in pixels
  float width(char const* text, float scale);
  // boxes blended over the screen by their colors' alpha, in their order, with one draw
  void fill(IDirect3DDevice8& device, Box const* boxes, size_t count);
  void fill(IDirect3DDevice8& device, float left, float top, float width, float height, D3DCOLOR color);
  // a whole frame of a progress bar under a label, part from 0 to 1, for unpacking and loading
  void progress(IDirect3DDevice8& device, char const* label, float part, float textScale);
  // the same bar alone, between BeginScene() and EndScene()
  void drawProgress(IDirect3DDevice8& device, char const* label, float part, float textScale);
}

#endif // XBOX_DEBUG_TEXT_H_
