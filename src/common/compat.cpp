/*
 * Copyright 2026 Jose Fonseca
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 */

#include "compat.h"

#include <string.h>


static FARPROC
getKernel32Proc(const char *szName)
{
    return GetProcAddress(GetModuleHandleW(L"kernel32"), szName);
}


ULONGLONG
CompatGetTickCount64(void)
{
    typedef ULONGLONG(WINAPI * PFN_GETTICKCOUNT64)(void);
    static const PFN_GETTICKCOUNT64 pfnGetTickCount64 =
        (PFN_GETTICKCOUNT64)getKernel32Proc("GetTickCount64");
    if (pfnGetTickCount64) {
        return pfnGetTickCount64();
    }

    // A spin lock, as it's held for a few instructions only, and needs no
    // initialization
    static volatile LONG lLock = 0;
    static DWORD dwLast = 0;
    static DWORD dwWraps = 0;

    while (InterlockedExchange(&lLock, 1)) {
        Sleep(0);
    }
    DWORD dwNow = GetTickCount();
    if (dwNow < dwLast) {
        ++dwWraps;
    }
    dwLast = dwNow;
    ULONGLONG ullNow = ((ULONGLONG)dwWraps << 32) | dwNow;
    InterlockedExchange(&lLock, 0);

    return ullNow;
}


DWORD
CompatGetFinalPathNameByHandleW(HANDLE hFile, LPWSTR lpszFilePath, DWORD cchFilePath,
                                DWORD dwFlags)
{
    typedef DWORD(WINAPI * PFN_GETFINALPATHNAMEBYHANDLEW)(HANDLE, LPWSTR, DWORD, DWORD);
    static const PFN_GETFINALPATHNAMEBYHANDLEW pfnGetFinalPathNameByHandleW =
        (PFN_GETFINALPATHNAMEBYHANDLEW)getKernel32Proc("GetFinalPathNameByHandleW");
    if (!pfnGetFinalPathNameByHandleW) {
        SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
        return 0;
    }
    return pfnGetFinalPathNameByHandleW(hFile, lpszFilePath, cchFilePath, dwFlags);
}


// NtQueryInformationProcess, for a fixed-size class
static BOOL
queryInformationProcess(HANDLE hProcess, int iClass, PVOID pInformation, ULONG cbInformation)
{
    typedef LONG(WINAPI * PFN_NTQUERYINFORMATIONPROCESS)(HANDLE, int, PVOID, ULONG, PULONG);
    static const PFN_NTQUERYINFORMATIONPROCESS pfnNtQueryInformationProcess =
        (PFN_NTQUERYINFORMATIONPROCESS)GetProcAddress(GetModuleHandleW(L"ntdll"),
                                                       "NtQueryInformationProcess");
    if (!pfnNtQueryInformationProcess ||
        pfnNtQueryInformationProcess(hProcess, iClass, pInformation, cbInformation, NULL) < 0) {
        SetLastError(ERROR_NOT_SUPPORTED);
        return FALSE;
    }
    return TRUE;
}


DWORD
CompatGetProcessId(HANDLE hProcess)
{
    typedef DWORD(WINAPI * PFN_GETPROCESSID)(HANDLE);
    static const PFN_GETPROCESSID pfnGetProcessId =
        (PFN_GETPROCESSID)getKernel32Proc("GetProcessId");
    if (pfnGetProcessId) {
        return pfnGetProcessId(hProcess);
    }

    if (hProcess == GetCurrentProcess()) {
        return GetCurrentProcessId();
    }

    struct ProcessBasicInformation {
        LONG ExitStatus;
        PVOID PebBaseAddress;
        ULONG_PTR AffinityMask;
        LONG BasePriority;
        ULONG_PTR UniqueProcessId;
        ULONG_PTR InheritedFromUniqueProcessId;
    };
    ProcessBasicInformation Information = {};
    if (!queryInformationProcess(hProcess, 0 /* ProcessBasicInformation */, &Information,
                                 sizeof Information)) {
        return 0;
    }
    return (DWORD)Information.UniqueProcessId;
}


BOOL
CompatCheckRemoteDebuggerPresent(HANDLE hProcess, PBOOL pbDebuggerPresent)
{
    typedef BOOL(WINAPI * PFN_CHECKREMOTEDEBUGGERPRESENT)(HANDLE, PBOOL);
    static const PFN_CHECKREMOTEDEBUGGERPRESENT pfnCheckRemoteDebuggerPresent =
        (PFN_CHECKREMOTEDEBUGGERPRESENT)getKernel32Proc("CheckRemoteDebuggerPresent");
    if (pfnCheckRemoteDebuggerPresent) {
        return pfnCheckRemoteDebuggerPresent(hProcess, pbDebuggerPresent);
    }

    ULONG_PTR DebugPort = 0;
    if (!queryInformationProcess(hProcess, 7 /* ProcessDebugPort */, &DebugPort,
                                 sizeof DebugPort)) {
        return FALSE;
    }
    *pbDebuggerPresent = DebugPort != 0;
    return TRUE;
}


HMODULE
CompatGetModuleHandleFromAddress(LPCVOID lpAddress)
{
    // GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | _UNCHANGED_REFCOUNT, which the
    // headers don't define for Windows 2000
    const DWORD dwFlags = 0x00000004 | 0x00000002;

    typedef BOOL(WINAPI * PFN_GETMODULEHANDLEEXW)(DWORD, LPCWSTR, HMODULE *);
    static const PFN_GETMODULEHANDLEEXW pfnGetModuleHandleExW =
        (PFN_GETMODULEHANDLEEXW)getKernel32Proc("GetModuleHandleExW");
    if (pfnGetModuleHandleExW) {
        HMODULE hModule = NULL;
        if (!pfnGetModuleHandleExW(dwFlags, (LPCWSTR)lpAddress, &hModule)) {
            return NULL;
        }
        return hModule;
    }

    // A module's handle is the base address of its image
    MEMORY_BASIC_INFORMATION Information;
    if (VirtualQuery(lpAddress, &Information, sizeof Information) != sizeof Information ||
        Information.Type != MEM_IMAGE) {
        return NULL;
    }
    return (HMODULE)Information.AllocationBase;
}


#ifdef _WIN64

#ifdef __x86_64__

// The selector of WOW64's 32-bit code segment
#define WOW64_CS32 0x23

// Offset of TlsSlots[1] (WOW64_TLS_CPURESERVED) in the 64-bit TEB.  WOW64
// keeps there a pointer to its per-thread data, which has the 32-bit context
// after a 4-byte header.
#define TEB64_TLS_CPURESERVED 0x1488
#define CPURESERVED_CONTEXT 4

// The 32-bit context of a thread that was running 32-bit code, which its
// 64-bit context holds as it is
static void
contextFromNative(const CONTEXT *pNative, PWOW64_CONTEXT pContext)
{
    ZeroMemory(pContext, sizeof *pContext);
    pContext->ContextFlags = WOW64_CONTEXT_CONTROL | WOW64_CONTEXT_INTEGER |
                             WOW64_CONTEXT_SEGMENTS | WOW64_CONTEXT_DEBUG_REGISTERS |
                             WOW64_CONTEXT_EXTENDED_REGISTERS;

    pContext->Dr0 = (DWORD)pNative->Dr0;
    pContext->Dr1 = (DWORD)pNative->Dr1;
    pContext->Dr2 = (DWORD)pNative->Dr2;
    pContext->Dr3 = (DWORD)pNative->Dr3;
    pContext->Dr6 = (DWORD)pNative->Dr6;
    pContext->Dr7 = (DWORD)pNative->Dr7;

    pContext->SegGs = pNative->SegGs;
    pContext->SegFs = pNative->SegFs;
    pContext->SegEs = pNative->SegEs;
    pContext->SegDs = pNative->SegDs;

    pContext->Edi = (DWORD)pNative->Rdi;
    pContext->Esi = (DWORD)pNative->Rsi;
    pContext->Ebx = (DWORD)pNative->Rbx;
    pContext->Edx = (DWORD)pNative->Rdx;
    pContext->Ecx = (DWORD)pNative->Rcx;
    pContext->Eax = (DWORD)pNative->Rax;

    pContext->Ebp = (DWORD)pNative->Rbp;
    pContext->Eip = (DWORD)pNative->Rip;
    pContext->SegCs = pNative->SegCs;
    pContext->EFlags = pNative->EFlags;
    pContext->Esp = (DWORD)pNative->Rsp;
    pContext->SegSs = pNative->SegSs;

    // Both are FXSAVE areas
    static_assert(sizeof pContext->ExtendedRegisters == sizeof pNative->FltSave,
                  "ExtendedRegisters should be an FXSAVE area");
    memcpy(pContext->ExtendedRegisters, &pNative->FltSave, sizeof pContext->ExtendedRegisters);
}


// The 32-bit context of a thread that is running WOW64's 64-bit code (i.e.,
// inside a system call), which WOW64 saved on the way in
static BOOL
contextFromWow64(HANDLE hProcess, HANDLE hThread, PWOW64_CONTEXT pContext)
{
    struct ThreadBasicInformation {
        LONG ExitStatus;
        PVOID TebBaseAddress;
        PVOID ClientId[2];
        ULONG_PTR AffinityMask;
        LONG Priority;
        LONG BasePriority;
    };
    typedef LONG(WINAPI * PFN_NTQUERYINFORMATIONTHREAD)(HANDLE, int, PVOID, ULONG, PULONG);
    static const PFN_NTQUERYINFORMATIONTHREAD pfnNtQueryInformationThread =
        (PFN_NTQUERYINFORMATIONTHREAD)GetProcAddress(GetModuleHandleW(L"ntdll"),
                                                      "NtQueryInformationThread");
    ThreadBasicInformation Information = {};
    if (!pfnNtQueryInformationThread ||
        pfnNtQueryInformationThread(hThread, 0 /* ThreadBasicInformation */, &Information,
                                    sizeof Information, NULL) < 0 ||
        !Information.TebBaseAddress) {
        SetLastError(ERROR_NOT_SUPPORTED);
        return FALSE;
    }

    DWORD64 CpuReserved = 0;
    SIZE_T NumberOfBytesRead = 0;
    if (!ReadProcessMemory(hProcess,
                           (const BYTE *)Information.TebBaseAddress + TEB64_TLS_CPURESERVED,
                           &CpuReserved, sizeof CpuReserved, &NumberOfBytesRead) ||
        NumberOfBytesRead != sizeof CpuReserved || !CpuReserved) {
        SetLastError(ERROR_NOT_SUPPORTED);
        return FALSE;
    }

    WOW64_CONTEXT Context;
    if (!ReadProcessMemory(hProcess, (LPCVOID)(UINT_PTR)(CpuReserved + CPURESERVED_CONTEXT),
                           &Context, sizeof Context, &NumberOfBytesRead) ||
        NumberOfBytesRead != sizeof Context ||
        // Make sure that it is a context, as this layout is undocumented
        (Context.ContextFlags & WOW64_CONTEXT_FULL) != WOW64_CONTEXT_FULL ||
        Context.SegCs != WOW64_CS32) {
        SetLastError(ERROR_NOT_SUPPORTED);
        return FALSE;
    }

    *pContext = Context;
    return TRUE;
}

#endif // __x86_64__


BOOL
CompatWow64GetThreadContext(HANDLE hProcess, HANDLE hThread, PWOW64_CONTEXT pContext)
{
    typedef BOOL(WINAPI * PFN_WOW64GETTHREADCONTEXT)(HANDLE, PWOW64_CONTEXT);
    static const PFN_WOW64GETTHREADCONTEXT pfnWow64GetThreadContext =
        (PFN_WOW64GETTHREADCONTEXT)getKernel32Proc("Wow64GetThreadContext");
    if (pfnWow64GetThreadContext) {
        return pfnWow64GetThreadContext(hThread, pContext);
    }

#ifdef __x86_64__
    CONTEXT Native;
    ZeroMemory(&Native, sizeof Native);
    Native.ContextFlags = CONTEXT_ALL;
    if (!GetThreadContext(hThread, &Native)) {
        return FALSE;
    }
    if (Native.SegCs == WOW64_CS32) {
        contextFromNative(&Native, pContext);
        return TRUE;
    }
    return contextFromWow64(hProcess, hThread, pContext);
#else
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
#endif
}

#endif // _WIN64
