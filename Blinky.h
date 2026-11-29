#ifndef BLINKY_H_
#define BLINKY_H_

#include <d3d9.h>

// The beat synchronised flashes of the demo, taken from the PSP release.
// A positive intensity flashes the returned color, a negative one fades to black.
float blinkyIntensity(float demoTime, D3DCOLOR& color);

#endif // BLINKY_H_
