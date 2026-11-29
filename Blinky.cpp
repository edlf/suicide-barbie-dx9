#include "Blinky.h"

#include <stdlib.h>

namespace
{
  struct ColorPop
  {
    int frame;
    D3DCOLOR color;
  };

  struct Envelope
  {
    float attack;
    float peak;
    float release;
    float amplitude;
  };

  float const Beat = 0.928f;
  int const ColorPopHalfLength = 3;

  ColorPop const colorPops[] = {
    { 140, D3DCOLOR_XRGB(0xd2, 0x28, 0x78) },
    { 396, D3DCOLOR_XRGB(0xde, 0x8c, 0x00) },
    { 682, D3DCOLOR_XRGB(0xda, 0x5a, 0x25) },
  };

  Envelope const envelopes[] = {
    { 23.045f - Beat,  23.045f, 23.045f + Beat,  1.0f },
    { 61.466f - Beat,  61.466f, 61.466f + Beat,  1.0f },
    { 92.191f - Beat,  92.191f, 92.191f + Beat,  1.0f },
    { 154.13f - Beat,  154.13f, 154.13f + Beat,  1.0f },
    { 184.34f - Beat,  184.34f, 184.34f + Beat,  1.0f },
    { 115.22f,         115.22f, 115.22f + Beat,  1.0f },
    { 122.90f,         122.90f, 122.90f + Beat,  1.0f },
    { 245.94f,         245.94f, 245.94f + Beat,  1.0f },
    { 276.64f,         276.64f, 276.64f + Beat,  1.0f },
    { 554.00f,         557.00f, 10000.0f,       -1.0f },
  };

  float sample(Envelope const& envelope, float time)
  {
    if(time < envelope.peak)
      return envelope.amplitude * (time - envelope.attack) / (envelope.peak - envelope.attack);
    return envelope.amplitude * (envelope.release - time) / (envelope.release - envelope.peak);
  }
}

float blinkyIntensity(float demoTime, D3DCOLOR& color)
{
  color = D3DCOLOR_XRGB(0xff, 0xff, 0xff);

  int const frame = static_cast<int>(demoTime * 60.0f);
  for(size_t index = 0; index < _countof(colorPops); ++index)
  {
    if(abs(colorPops[index].frame - frame) < ColorPopHalfLength)
    {
      color = colorPops[index].color;
      return 1.0f;
    }
  }

  for(size_t index = 0; index < _countof(envelopes); ++index)
  {
    if(demoTime >= envelopes[index].attack && demoTime < envelopes[index].release)
      return sample(envelopes[index], demoTime);
  }
  return 0.0f;
}
