#pragma once
#include <Windows.h>
#include <TlHelp32.h>
#include "obfuscate.h"

// Runtime API resolution via GetProcAddress on XOR'd names.
// Purpose: keep sensitive API names OUT of the IAT (Import Address Table).
// A signature scanner that greps .rdata for "OpenProcess" or reads the IAT
// will not find these — they're resolved at startup from string literals
// that only exist transiently on the stack.

namespace api {

using fn_OpenProcess       = HANDLE(WINAPI*)(DWORD, BOOL, DWORD);
using fn_ReadProcessMemory = BOOL(WINAPI*)(HANDLE, LPCVOID, LPVOID, SIZE_T, SIZE_T*);
using fn_Module32FirstW    = BOOL(WINAPI*)(HANDLE, LPMODULEENTRY32W);
using fn_Module32NextW     = BOOL(WINAPI*)(HANDLE, LPMODULEENTRY32W);
using fn_CreateToolhelp32Snapshot = HANDLE(WINAPI*)(DWORD, DWORD);
using fn_SendInput         = UINT(WINAPI*)(UINT, LPINPUT, int);

inline fn_OpenProcess              OpenProcess              = nullptr;
inline fn_ReadProcessMemory        ReadProcessMemory        = nullptr;
inline fn_Module32FirstW           Module32FirstW           = nullptr;
inline fn_Module32NextW            Module32NextW            = nullptr;
inline fn_CreateToolhelp32Snapshot CreateToolhelp32Snapshot = nullptr;
inline fn_SendInput                SendInput                = nullptr;

inline void init() {
    HMODULE k32 = GetModuleHandleW(XSW(L"kernel32.dll").c_str());
    HMODULE u32 = GetModuleHandleW(XSW(L"user32.dll").c_str());

    if (k32) {
        OpenProcess       = (fn_OpenProcess)      GetProcAddress(k32, XS("OpenProcess").c_str());
        ReadProcessMemory = (fn_ReadProcessMemory)GetProcAddress(k32, XS("ReadProcessMemory").c_str());
        Module32FirstW    = (fn_Module32FirstW)   GetProcAddress(k32, XS("Module32FirstW").c_str());
        Module32NextW     = (fn_Module32NextW)    GetProcAddress(k32, XS("Module32NextW").c_str());
        CreateToolhelp32Snapshot = (fn_CreateToolhelp32Snapshot)GetProcAddress(k32, XS("CreateToolhelp32Snapshot").c_str());
    }
    if (u32) {
        SendInput = (fn_SendInput)GetProcAddress(u32, XS("SendInput").c_str());
    }
}

} // namespace api
