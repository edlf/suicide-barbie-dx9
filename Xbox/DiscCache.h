#ifndef XBOX_DISC_CACHE_H_
#define XBOX_DISC_CACHE_H_

// The demo's data, packed into one zip file on the disc (assets.zip, made by Xbox\PackAssets.ps1), unpacked
// to the title's utility partition on the hard disk (Z:), from where everything is loaded: the hard disk
// is faster and quieter than the DVD, and one file reads from the disc in one go.
//
// The partition is formatted and the zip unpacked when it does not hold this build's data already: the XDK
// may give the partition to other titles in between. A marker file, written last, names the zip the data
// came from (its size and time).

#include <xtl.h>
#include <string>

// unpacks the data if needed, drawing the progress; returns the folder to load from ("Z:\"), or throws
// std::runtime_error when the hard disk cannot be used
std::string cacheDisc(IDirect3DDevice8& device, float textScale);

#endif // XBOX_DISC_CACHE_H_
