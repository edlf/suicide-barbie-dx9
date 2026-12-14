#ifndef D3D_LEAK_CHECK_H_
#define D3D_LEAK_CHECK_H_

// Debug-only checks for leaked Direct3D 9 objects.
// Direct3D 9 cannot list its live objects, but every resource holds a reference to its device,
// so the device reference count tells whether the objects created between two points were all released.
// The reports go to the debugger output and to the console.

#if !defined _XBOX
#include <d3d9.h>
#endif

#if defined _DEBUG && !defined _XBOX
#define D3D_LEAK_CHECK 1
#else
#define D3D_LEAK_CHECK 0
#endif

#if D3D_LEAK_CHECK

#include <cstdarg>
#include <cstdio>
#include <windows.h>

namespace leakcheck
{
inline ULONG refCount(IUnknown *object)
{
    if (!object)
    {
        return 0;
    }
    object->AddRef();
    return object->Release();
}

inline void report(char const *format, ...)
{
    char message[512];
    va_list arguments;
    va_start(arguments, format);
    _vsnprintf_s(message, sizeof(message), _TRUNCATE, format, arguments);
    va_end(arguments);
    OutputDebugStringA(message);
    fputs(message, stderr);
}

  // Releases the object and reports it when something else still holds a reference to it.
template <class T> void releaseChecked(T *&object, char const *name)
{
    if (!object)
    {
        return;
    }
    ULONG const left = object->Release();
    object = NULL;
    if (left != 0)
    {
        report("[D3D leak] %s still has %lu references after its release\n", name, left);
    }
}

  // Records the device reference count at one point and compares it at the matching point,
  // for example after OnResetDevice and before the release of OnLostDevice.
class DeviceBalance
{
  public:
    explicit DeviceBalance(char const *name) : mName(name), mExpected(0), mArmed(false)
    {
    }

    void mark(IDirect3DDevice9 *device)
    {
        mExpected = refCount(device);
        mArmed = true;
    }

    void check(IDirect3DDevice9 *device)
    {
        if (!mArmed || !device)
        {
            return;
        }
        mArmed = false;
        ULONG const now = refCount(device);
        if (now != mExpected)
        {
            report("[D3D leak] %s: the device has %lu references, %lu expected (%+ld objects not released)\n",
                   mName,
                   now,
                   mExpected,
                   static_cast<long>(now) - static_cast<long>(mExpected));
        }
    }

  private:
    char const *mName;
    ULONG mExpected;
    bool mArmed;
};
} // namespace leakcheck

#define D3D_RELEASE_CHECKED(object) leakcheck::releaseChecked(object, #object)

#else

#define D3D_RELEASE_CHECKED(object)                                                                                                                            \
    do                                                                                                                                                         \
    {                                                                                                                                                          \
        if (object)                                                                                                                                            \
        {                                                                                                                                                      \
            (object)->Release();                                                                                                                               \
            (object) = NULL;                                                                                                                                   \
        }                                                                                                                                                      \
    } while (0)

#endif

#endif
