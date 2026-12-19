// The few Windows functions the plugin needs. It links without the SDK and the
// C runtime, so they are declared here.
#pragma once

using U64 = unsigned long long;
using U32 = unsigned;

extern "C" {
extern char __ImageBase;
__declspec(dllimport) U32 GetModuleFileNameW(void*, wchar_t*, U32);
__declspec(dllimport) void* GetModuleHandleW(const wchar_t*);
__declspec(dllimport) void (*GetProcAddress(void*, const char*))();
__declspec(dllimport) U32 GetCurrentProcessId();
__declspec(dllimport) U32 GetCurrentThreadId();
__declspec(dllimport) U64 GetTickCount64();
__declspec(dllimport) void* CreateFileW(const wchar_t*, U32, U32, void*, U32, U32, void*);
__declspec(dllimport) int ReadFile(void*, void*, U32, U32*, void*);
__declspec(dllimport) int WriteFile(void*, const void*, U32, U32*, void*);
__declspec(dllimport) int CloseHandle(void*);
__declspec(dllimport) void OutputDebugStringW(const wchar_t*);
__declspec(dllimport) void* LoadLibraryExW(const wchar_t*, void*, U32);
__declspec(dllimport) int FreeLibrary(void*);
__declspec(dllimport) U64 VirtualQuery(const void*, void*, U64);
}
