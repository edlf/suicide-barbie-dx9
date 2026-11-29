#include "xboxHelpers.h"

#include <string>
#include "errors.h"

namespace dx {

ResultCheck::ResultCheck( char const* errorMessage_, char const* messagePrefix_, char const* messagePostfix_ )
:  errorMessage( errorMessage_ ),
  messagePrefix( messagePrefix_ ),
  messagePostfix( messagePostfix_ )
{
}

ResultCheck& ResultCheck::operator= ( HRESULT result )
{
  if( FAILED(result) )
  {
    std::string const message = std::string( messagePrefix ) + std::string( errorMessage ) + std::string( messagePostfix );
    OutputDebugStringA( (message + "\n").c_str() );
    THROW_DXERROR( result, message );
  }
  return *this;
}

} // namespace dx
