#include "DebugText.h"

#include <stdio.h>
#include <vector>

namespace
{
  // 5 x 7 pixels, a row per byte, the highest of the five bits on the left
struct Glyph
{
    char character;
    unsigned char rows[7];
};

Glyph const Glyphs[] = {
    {'A', {0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11}},  {'B', {0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e}},  {'C', {0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e}},
    {'D', {0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e}},  {'E', {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f}},  {'F', {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10}},
    {'G', {0x0e, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0f}},  {'H', {0x11, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11}},  {'I', {0x0e, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0e}},
    {'J', {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0c}},  {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},  {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f}},
    {'M', {0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11}},  {'N', {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}},  {'O', {0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e}},
    {'P', {0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10}},  {'Q', {0x0e, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0d}},  {'R', {0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11}},
    {'S', {0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e}},  {'T', {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},  {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0a, 0x04}},  {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0a}},  {'X', {0x11, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x11, 0x0a, 0x04, 0x04, 0x04}},  {'Z', {0x1f, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f}},  {'0', {0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e}},
    {'1', {0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e}},  {'2', {0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f}},  {'3', {0x1f, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0e}},
    {'4', {0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02}},  {'5', {0x1f, 0x10, 0x1e, 0x01, 0x01, 0x11, 0x0e}},  {'6', {0x06, 0x08, 0x10, 0x1e, 0x11, 0x11, 0x0e}},
    {'7', {0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},  {'8', {0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e}},  {'9', {0x0e, 0x11, 0x11, 0x0f, 0x01, 0x02, 0x0c}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x0c}},  {',', {0x00, 0x00, 0x00, 0x00, 0x0c, 0x04, 0x08}},  {':', {0x00, 0x0c, 0x0c, 0x00, 0x0c, 0x0c, 0x00}},
    {'-', {0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00}},  {'_', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1f}},  {'/', {0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00}},
    {'\\', {0x00, 0x10, 0x08, 0x04, 0x02, 0x01, 0x00}}, {'\'', {0x0c, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00}}, {'`', {0x08, 0x04, 0x02, 0x00, 0x00, 0x00, 0x00}},
    {'(', {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}},  {')', {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}},  {'!', {0x04, 0x04, 0x04, 0x04, 0x00, 0x00, 0x04}},
    {'?', {0x0e, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04}},  {'=', {0x00, 0x00, 0x1f, 0x00, 0x1f, 0x00, 0x00}},  {'+', {0x00, 0x04, 0x04, 0x1f, 0x04, 0x04, 0x00}},
    {'%', {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}},  {'#', {0x0a, 0x0a, 0x1f, 0x0a, 0x1f, 0x0a, 0x0a}},  {'<', {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}},
    {'>', {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}},
};

Glyph const *find(char character)
{
    if (character >= 'a' && character <= 'z')
    {
        character = static_cast<char>(character - 'a' + 'A');
    }
    for (unsigned q = 0; q < sizeof(Glyphs) / sizeof(Glyphs[0]); ++q)
    {
        if (Glyphs[q].character == character)
        {
            return &Glyphs[q];
        }
    }
    return 0;
}

struct Vertex
{
    float x, y, z, rhw;
    D3DCOLOR color;
};

void appendQuad(std::vector<Vertex> &vertices, debug_text::Box const &box)
{
    float const right = box.left + box.width, bottom = box.top + box.height;
    Vertex const quad[4] = {{box.left, box.top, 0.0f, 1.0f, box.color},
                            {box.left, bottom, 0.0f, 1.0f, box.color},
                            {right, bottom, 0.0f, 1.0f, box.color},
                            {right, box.top, 0.0f, 1.0f, box.color}};
    vertices.insert(vertices.end(), quad, quad + 4);
}

void setFillStates(IDirect3DDevice8 &device)
{
    device.SetTexture(0, NULL);
    device.SetRenderState(D3DRS_LIGHTING, FALSE);
    device.SetRenderState(D3DRS_ZENABLE, FALSE);
    device.SetRenderState(D3DRS_STENCILENABLE, FALSE);
    device.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    device.SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
    device.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    device.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    device.SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    device.SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
    device.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    device.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    device.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    device.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    device.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    device.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    device.SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
}

  // the lit pixels of a glyph's row, as runs of neighbouring pixels
void appendRuns(std::vector<debug_text::Box> &runs, unsigned char row, float left, float top, float scale, D3DCOLOR color)
{
    int column = 0;
    while (column < 5)
    {
        if (!(row & (0x10 >> column)))
        {
            ++column;
            continue;
        }
        int const first = column;
        while (column < 5 && (row & (0x10 >> column)))
        {
            ++column;
        }
        debug_text::Box const run = {left + first * scale, top, (column - first) * scale, scale, color};
        runs.push_back(run);
    }
}
} // namespace

namespace debug_text
{

void draw(IDirect3DDevice8 &device, char const *text, float left, float top, float scale, D3DCOLOR color)
{
    std::vector<Box> boxes;
    layout(device, text, left, top, scale, color, boxes);
    if (!boxes.empty())
    {
        fill(device, &boxes[0], boxes.size());
    }
}

void layout(IDirect3DDevice8 &device, char const *text, float left, float top, float scale, D3DCOLOR color, std::vector<Box> &runs)
{
    float const advance = 6.0f * scale;
    float const lineHeight = 9.0f * scale;
    D3DVIEWPORT8 viewport;
    device.GetViewport(&viewport);
    float const right = static_cast<float>(viewport.X + viewport.Width) - 24.0f;

    runs.resize(0);
    float x = left, y = top;
    for (char const *c = text; *c; ++c)
    {
        if (*c == '\n' || x + advance > right)
        {
            x = left;
            y += lineHeight;
            if (*c == '\n')
            {
                continue;
            }
        }
        Glyph const *glyph = find(*c);
        if (glyph)
        {
            for (int row = 0; row < 7; ++row)
            {
                appendRuns(runs, glyph->rows[row], x, y + row * scale, scale, color);
            }
        }
        x += advance;
    }
}

void drawProgress(IDirect3DDevice8 &device, char const *label, float part, float textScale)
{
    part = (part < 0.0f) ? 0.0f : (part > 1.0f) ? 1.0f : part;
    D3DVIEWPORT8 viewport;
    device.GetViewport(&viewport);
    float const scale = 2.0f * textScale;
    float const barWidth = viewport.Width * 0.5f, barHeight = 12.0f * textScale;
    float const left = viewport.X + (viewport.Width - barWidth) * 0.5f;
    float const top = viewport.Y + viewport.Height * 0.5f;
    char text[96];
    _snprintf(text, sizeof(text), "%s  %d%%", label, static_cast<int>(part * 100.0f));
    text[sizeof(text) - 1] = 0;

    draw(device, text, left, top - 18.0f * textScale - 9.0f * scale, scale, D3DCOLOR_XRGB(200, 200, 200));
    fill(device, left, top, barWidth, barHeight, D3DCOLOR_ARGB(255, 40, 40, 40));
    fill(device, left, top, barWidth * part, barHeight, D3DCOLOR_ARGB(255, 200, 200, 200));
}

void progress(IDirect3DDevice8 &device, char const *label, float part, float textScale)
{
    device.Clear(0, NULL, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
    device.BeginScene();
    drawProgress(device, label, part, textScale);
    device.EndScene();
    device.Present(NULL, NULL, NULL, NULL);
}

float width(char const *text, float scale)
{
    unsigned longest = 0, length = 0;
    for (char const *c = text; *c; ++c)
    {
        length = (*c == '\n') ? 0 : length + 1;
        longest = (length > longest) ? length : longest;
    }
    return longest * 6.0f * scale - scale;
}

void fill(IDirect3DDevice8 &device, Box const *boxes, size_t count)
{
    if (count == 0)
    {
        return;
    }
    std::vector<Vertex> vertices;
    vertices.reserve(count * 4);
    for (size_t q = 0; q < count; ++q)
    {
        appendQuad(vertices, boxes[q]);
    }
    setFillStates(device);
    device.DrawPrimitiveUP(D3DPT_QUADLIST, static_cast<UINT>(count), &vertices[0], sizeof(Vertex));
    device.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
}

void fill(IDirect3DDevice8 &device, float left, float top, float width, float height, D3DCOLOR color)
{
    Box const box = {left, top, width, height, color};
    fill(device, &box, 1);
}

} // namespace debug_text
