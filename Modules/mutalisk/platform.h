#ifndef MUTALISK_DATA_PLATFORM_H_
#define MUTALISK_DATA_PLATFORM_H_

#include "cfg.h"

#if defined _XBOX
#  include "xboxPlatform.h"
#elif defined WIN32
#  include "dx9Platform.h"
#else
  MUTALISK_NOT_IMPLEMENTED("Platform not supported");
#endif

#endif // MUTALISK_DATA_PLATFORM_H_
