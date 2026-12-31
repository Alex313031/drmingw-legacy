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

/*
 * Functions that Windows 2000, XP or Server 2003 lack.  Each is looked up at run
 * time, so that the binaries don't import it, and has a fallback for where
 * it's missing.
 */

#pragma once


#include <windows.h>


// GetTickCount64, or where it's missing GetTickCount, extended to 64 bits by
// counting its wraps.  The fallback must be called at least once every 49.7
// days to see each wrap.
EXTERN_C ULONGLONG
CompatGetTickCount64(void);

// GetFinalPathNameByHandleW, or where it's missing a failure with
// ERROR_CALL_NOT_IMPLEMENTED.
EXTERN_C DWORD
CompatGetFinalPathNameByHandleW(HANDLE hFile, LPWSTR lpszFilePath, DWORD cchFilePath,
                                DWORD dwFlags);

// GetProcessId, or where it's missing (Windows 2000, and XP before SP1) the
// process ID that NtQueryInformationProcess gives.  The fallback needs
// hProcess open with PROCESS_QUERY_INFORMATION.
EXTERN_C DWORD
CompatGetProcessId(HANDLE hProcess);

// CheckRemoteDebuggerPresent, or where it's missing (Windows 2000, and XP
// before SP1) whether NtQueryInformationProcess gives the process a debug
// port.
EXTERN_C BOOL
CompatCheckRemoteDebuggerPresent(HANDLE hProcess, PBOOL pbDebuggerPresent);

// The module of this process that has the given address, or NULL, without
// taking a reference to it: from GetModuleHandleExW, or where it's missing
// (Windows 2000) from the base of the address's image mapping.
EXTERN_C HMODULE
CompatGetModuleHandleFromAddress(LPCVOID lpAddress);

#ifdef _WIN64
// Wow64GetThreadContext, or where it's missing the 32-bit context taken from
// the thread's 64-bit one, or from where WOW64 saved it in the debuggee.  The
// fallback returns no more than the control, integer, segment, debug and
// extended registers, and needs the thread suspended, and hProcess open with
// PROCESS_VM_READ.
EXTERN_C BOOL
CompatWow64GetThreadContext(HANDLE hProcess, HANDLE hThread, PWOW64_CONTEXT pContext);
#endif
