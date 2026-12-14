// Windows XP build only (ReleaseXP, DebugXP).
//
// The static C runtime of the current Windows SDK (the UCRT) imports a few functions that Windows XP does not
// have, and Windows does not start a program whose imports it cannot find. XpImports.asm takes the place of these
// imports (the linker then takes nothing of them from kernel32.lib) and points them to the functions here, which
// call the function of Windows where it has it (Vista and later) and otherwise do what the runtime needs on XP.

#include <windows.h>

namespace
{
template <typename Function> Function kernel32(char const *name)
{
    return reinterpret_cast<Function>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), name));
}

typedef DWORD(WINAPI *FlsAllocT)(PFLS_CALLBACK_FUNCTION);
typedef BOOL(WINAPI *FlsFreeT)(DWORD);
typedef PVOID(WINAPI *FlsGetValueT)(DWORD);
typedef BOOL(WINAPI *FlsSetValueT)(DWORD, PVOID);
typedef BOOL(WINAPI *InitializeCriticalSectionExT)(LPCRITICAL_SECTION, DWORD, DWORD);
typedef BOOL(WINAPI *IsThreadAFiberT)();

  // looked up on the first call: the runtime calls these while it starts, before any constructor runs
template <typename Function> Function cached(Function &slot, bool &looked, char const *name)
{
    if (!looked)
    {
        slot = kernel32<Function>(name);
        looked = true;
    }
    return slot;
}

FlsAllocT gFlsAlloc;
bool gFlsAllocLooked;
FlsFreeT gFlsFree;
bool gFlsFreeLooked;
FlsGetValueT gFlsGetValue;
bool gFlsGetValueLooked;
FlsSetValueT gFlsSetValue;
bool gFlsSetValueLooked;
InitializeCriticalSectionExT gInitializeCriticalSectionEx;
bool gInitializeCriticalSectionExLooked;
IsThreadAFiberT gIsThreadAFiber;
bool gIsThreadAFiberLooked;
} // namespace

extern "C"
{
  // Without fiber local storage, thread local storage: the same for a program without fibers, except that
  // the callback, with which the runtime frees its data of a thread that ends, is not called. That leaves a
  // little memory for each thread that ends before the program, which this demo does not do.
    DWORD WINAPI xpFlsAlloc(PFLS_CALLBACK_FUNCTION callback)
    {
        if (FlsAllocT const real = cached(gFlsAlloc, gFlsAllocLooked, "FlsAlloc"))
        {
            return real(callback);
        }
        return TlsAlloc();
    }

    BOOL WINAPI xpFlsFree(DWORD index)
    {
        if (FlsFreeT const real = cached(gFlsFree, gFlsFreeLooked, "FlsFree"))
        {
            return real(index);
        }
        return TlsFree(index);
    }

    PVOID WINAPI xpFlsGetValue(DWORD index)
    {
        if (FlsGetValueT const real = cached(gFlsGetValue, gFlsGetValueLooked, "FlsGetValue"))
        {
            return real(index);
        }
        return TlsGetValue(index);
    }

    BOOL WINAPI xpFlsSetValue(DWORD index, PVOID value)
    {
        if (FlsSetValueT const real = cached(gFlsSetValue, gFlsSetValueLooked, "FlsSetValue"))
        {
            return real(index, value);
        }
        return TlsSetValue(index, value);
    }

  // the flags only tune debugging information
    BOOL WINAPI xpInitializeCriticalSectionEx(LPCRITICAL_SECTION section, DWORD spinCount, DWORD flags)
    {
        if (InitializeCriticalSectionExT const real = cached(gInitializeCriticalSectionEx, gInitializeCriticalSectionExLooked, "InitializeCriticalSectionEx"))
        {
            return real(section, spinCount, flags);
        }
        return InitializeCriticalSectionAndSpinCount(section, spinCount);
    }

  // the demo makes no fibers
    BOOL WINAPI xpIsThreadAFiber()
    {
        if (IsThreadAFiberT const real = cached(gIsThreadAFiber, gIsThreadAFiberLooked, "IsThreadAFiber"))
        {
            return real();
        }
        return FALSE;
    }
}
