// Runtime pieces that the modern Visual C++ compiler expects and the 2003 C runtime of the XDK lacks.
//
// C++ exceptions: the compiler points every function's exception data at __CxxFrameHandler3, with the
// FuncInfo magic number 0x19930522. The XDK's runtime only has __CxxFrameHandler, which reads the same
// layout but refuses magic numbers newer than its own. __CxxFrameHandler3 below hands it a copy of the
// FuncInfo with the oldest magic number, 0x19930520: the fields that number covers come first and are
// unchanged; the later ones (the exception specification list and the /EHs flag) are dropped.
//
// The array construction helpers ("eh vector constructor iterator" and the like) take a size_t count
// today and took an int in 2003: the same on 32-bit x86, so the linker is pointed at the XDK's own.
// Likewise _ftol2_sse, the float to integer conversion of /arch:SSE code, is the XDK's _ftol2 with a
// faster path on SSE processors: the same result.
//
// The other gaps are closed by compiler switches in ScenePlayer_Xbox.vcxproj:
// /Zc:threadSafeInit- (no __Init_thread_*) and /Zc:sizedDealloc- (no sized operator delete).

#include <xtl.h>
#include <eh.h>

#pragma comment(linker, "/alternatename:??_L@YGXPAXIIP6EX0@Z1@Z=??_L@YGXPAXIHP6EX0@Z1@Z")
#pragma comment(linker, "/alternatename:??_M@YGXPAXIIP6EX0@Z@Z=??_M@YGXPAXIHP6EX0@Z@Z")
#pragma comment(linker, "/alternatename:??_N@YGXPAXIIP6EX0@Z1@Z=??_N@YGXPAXIHP6EX0@Z1@Z")
#pragma comment(linker, "/alternatename:__ftol2_sse=__ftol2")

// called where an exception would leave a noexcept function
extern "C" void __cdecl __std_terminate()
{
    terminate();
}

namespace
{
struct FuncInfo
{
    unsigned int magicNumber : 29;
    unsigned int bbtFlags : 3;
    int maxState;
    void const *unwindMap;
    unsigned int tryBlockCount;
    void const *tryBlockMap;
    unsigned int ipMapEntryCount;
    void const *ipToStateMap;
};

unsigned int const OldestMagicNumber = 0x19930520;
unsigned int const MagicNumber3 = 0x19930522;

  // Copies are made on first use and kept, so the old handler always sees the same FuncInfo for a function.
struct Copy
{
    FuncInfo const *original;
    FuncInfo converted;
};
unsigned int const MaxCopies = 512;
Copy gCopies[MaxCopies];
LONG volatile gCopyCount = 0;
LONG volatile gLock = 0;

FuncInfo const *findCopy(FuncInfo const *funcInfo, LONG count)
{
    for (LONG q = 0; q < count; ++q)
    {
        if (gCopies[q].original == funcInfo)
        {
            return &gCopies[q].converted;
        }
    }
    return 0;
}
} // namespace

extern "C" FuncInfo const *__stdcall rxdkFuncInfoForOldHandler(FuncInfo const *funcInfo)
{
    if (funcInfo->magicNumber != MagicNumber3)
    {
        return funcInfo;
    }

    if (FuncInfo const *found = findCopy(funcInfo, gCopyCount))
    {
        return found;
    }

    while (InterlockedExchange(const_cast<LONG *>(&gLock), 1) != 0)
    {
        Sleep(0);
    }

    FuncInfo const *result = findCopy(funcInfo, gCopyCount);
    if (!result)
    {
        if (gCopyCount < (LONG)MaxCopies)
        {
            Copy &copy = gCopies[gCopyCount];
            copy.original = funcInfo;
            copy.converted = *funcInfo;
            copy.converted.magicNumber = OldestMagicNumber;
            result = &copy.converted;
            InterlockedIncrement(const_cast<LONG *>(&gCopyCount));
        }
        else
        {
      // Warning: out of copies, the old handler will refuse this function and terminate.
            OutputDebugStringA("XboxRuntime: no room left to convert exception data\n");
            result = funcInfo;
        }
    }

    InterlockedExchange(const_cast<LONG *>(&gLock), 0);
    return result;
}

// The XDK handler, which like __CxxFrameHandler3 takes the FuncInfo in eax.
extern "C" void __cdecl __CxxFrameHandler();

extern "C" __declspec(naked) void __cdecl __CxxFrameHandler3()
{
    __asm
    {
    push eax
    call rxdkFuncInfoForOldHandler
    jmp __CxxFrameHandler
    }
}
