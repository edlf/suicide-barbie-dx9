; Windows XP build only (ReleaseXP, DebugXP): see XpCompat.cpp.
; The import pointers of the functions that XP lacks, under the names the runtime refers to them by (which
; C++ cannot spell), pointing to the functions of XpCompat.cpp instead of to kernel32.dll.

.686
.model flat

EXTERN _xpFlsAlloc@4:PROC
EXTERN _xpFlsFree@4:PROC
EXTERN _xpFlsGetValue@4:PROC
EXTERN _xpFlsSetValue@8:PROC
EXTERN _xpInitializeCriticalSectionEx@12:PROC
EXTERN _xpIsThreadAFiber@0:PROC

PUBLIC __imp__FlsAlloc@4
PUBLIC __imp__FlsFree@4
PUBLIC __imp__FlsGetValue@4
PUBLIC __imp__FlsSetValue@8
PUBLIC __imp__InitializeCriticalSectionEx@12
PUBLIC __imp__IsThreadAFiber@0

.const
__imp__FlsAlloc@4                  DD _xpFlsAlloc@4
__imp__FlsFree@4                   DD _xpFlsFree@4
__imp__FlsGetValue@4               DD _xpFlsGetValue@4
__imp__FlsSetValue@8               DD _xpFlsSetValue@8
__imp__InitializeCriticalSectionEx@12 DD _xpInitializeCriticalSectionEx@12
__imp__IsThreadAFiber@0            DD _xpIsThreadAFiber@0

END
