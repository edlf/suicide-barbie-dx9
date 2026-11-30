#ifndef MUTALISK_DATA_XBOX_PLATFORM_H_
#define MUTALISK_DATA_XBOX_PLATFORM_H_

#include "cfg.h"
#include <xtl.h>
#include "com_ptr.h"
#include "xboxHelpers.h"
#include "dx9Mesh.h"
#include "dx9Texture.h"

namespace mutalisk { namespace data
{
  // The Xbox reads the exported Direct3D 9 files as they are, see dx9_mesh::primitive_type.
  typedef dx9_mesh  mesh;
  typedef dx9_texture  texture;

} // namespace data
} // namespace mutalisk

#endif // MUTALISK_DATA_XBOX_PLATFORM_H_
