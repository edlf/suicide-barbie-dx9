#ifndef MUTALISK_XBOX_HELPERS_H_
#define MUTALISK_XBOX_HELPERS_H_

// DX_MSG and DX_CHK of dx9Helpers.h for the Xbox: throw EDXError when a Direct3D call fails.

#include "cfg.h"
#include <xtl.h>

namespace dx {

class ResultCheck
{
public:
  ResultCheck( char const* errorMessage_ = "execute DirectX function",
    char const* messagePrefix_ = "Failed to ",
    char const* messagePostfix_ = "." );

  ResultCheck& operator= (HRESULT result);

private:
  char const*  errorMessage;
  char const*  messagePrefix;
  char const*  messagePostfix;
};

} // namespace dx

#ifndef DX_MSG
#define DX_MSG(msg) dx::ResultCheck(msg)
#endif

#ifndef DX_CHK
#define DX_CHK dx::ResultCheck()
#endif

#endif // MUTALISK_XBOX_HELPERS_H_
