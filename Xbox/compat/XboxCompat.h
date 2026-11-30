// Included first in every Xbox source file (ScenePlayer_Xbox.vcxproj, ForcedIncludeFiles):
// what the shared code uses from newer Visual C++ runtimes than the XDK's 2003 one.
#ifndef XBOX_COMPAT_H_
#define XBOX_COMPAT_H_

#ifndef _countof
#  define _countof(array) (sizeof(array) / sizeof((array)[0]))
#endif

#endif // XBOX_COMPAT_H_
