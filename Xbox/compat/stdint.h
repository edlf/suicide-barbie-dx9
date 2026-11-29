// stdint.h for the XDK, whose 2003 C library predates it. Only on the Xbox include path.
#ifndef XBOX_COMPAT_STDINT_H_
#define XBOX_COMPAT_STDINT_H_

typedef signed char        int8_t;
typedef short              int16_t;
typedef int                int32_t;
typedef __int64            int64_t;
typedef unsigned char      uint8_t;
typedef unsigned short     uint16_t;
typedef unsigned int       uint32_t;
typedef unsigned __int64   uint64_t;

// the Xbox is 32-bit
#ifndef _INTPTR_T_DEFINED
typedef int                intptr_t;
#define _INTPTR_T_DEFINED
#endif
#ifndef _UINTPTR_T_DEFINED
typedef unsigned int       uintptr_t;
#define _UINTPTR_T_DEFINED
#endif

#define INT8_MIN    (-127 - 1)
#define INT16_MIN   (-32767 - 1)
#define INT32_MIN   (-2147483647 - 1)
#define INT64_MIN   (-9223372036854775807i64 - 1)
#define INT8_MAX    127
#define INT16_MAX   32767
#define INT32_MAX   2147483647
#define INT64_MAX   9223372036854775807i64
#define UINT8_MAX   0xff
#define UINT16_MAX  0xffff
#define UINT32_MAX  0xffffffffu
#define UINT64_MAX  0xffffffffffffffffui64

#endif // XBOX_COMPAT_STDINT_H_
