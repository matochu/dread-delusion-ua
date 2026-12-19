// Recognizes the supported game build by the SHA-256 of its files. The plugin
// uses addresses and names of this build only and stays off in any other.
#pragma once

#include "windows_api.h"

static bool moduleMatches(void* provider, void* module, const char* expected) {
    using Byte = unsigned char;
    auto open = reinterpret_cast<int(*)(void**, const wchar_t*, const wchar_t*, U32)>(
        GetProcAddress(provider, "BCryptOpenAlgorithmProvider"));
    auto create = reinterpret_cast<int(*)(void*, void**, Byte*, U32, Byte*, U32, U32)>(
        GetProcAddress(provider, "BCryptCreateHash"));
    auto update = reinterpret_cast<int(*)(void*, Byte*, U32, U32)>(GetProcAddress(provider, "BCryptHashData"));
    auto finish = reinterpret_cast<int(*)(void*, Byte*, U32, U32)>(GetProcAddress(provider, "BCryptFinishHash"));
    auto destroy = reinterpret_cast<int(*)(void*)>(GetProcAddress(provider, "BCryptDestroyHash"));
    auto close = reinterpret_cast<int(*)(void*, U32)>(GetProcAddress(provider, "BCryptCloseAlgorithmProvider"));
    if (!open || !create || !update || !finish || !destroy || !close) return false;
    wchar_t path[1024];
    auto n = GetModuleFileNameW(module, path, 1024);
    if (!n || n >= 1024) return false;
    // GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING.
    void* file = CreateFileW(path, 0x80000000u, 1, nullptr, 3, 0, nullptr);
    if (file == reinterpret_cast<void*>(-1)) return false;
    void *alg = nullptr, *hash = nullptr;
    bool ok = open(&alg, L"SHA256", nullptr, 0) >= 0 &&
              create(alg, &hash, nullptr, 0, nullptr, 0, 0) >= 0;
    static Byte buffer[65536];
    Byte result[32];
    while (ok) {
        U32 count = 0;
        ok = ReadFile(file, buffer, sizeof(buffer), &count, nullptr) != 0;
        if (!ok || !count) break;
        ok = update(hash, buffer, count, 0) >= 0;
    }
    if (ok) ok = finish(hash, result, sizeof(result), 0) >= 0;
    if (hash) destroy(hash);
    if (alg) close(alg, 0);
    CloseHandle(file);
    constexpr char hex[] = "0123456789abcdef";
    for (U32 i = 0; ok && i < sizeof(result); ++i)
        ok = expected[2*i] == hex[result[i] >> 4] && expected[2*i+1] == hex[result[i] & 15];
    return ok;
}

static bool supportedPlayer() {
    auto player = GetModuleHandleW(L"UnityPlayer.dll");
    auto assembly = GetModuleHandleW(L"GameAssembly.dll");
    if (!player || !assembly) return false;
    // LOAD_LIBRARY_SEARCH_SYSTEM32.
    void* provider = LoadLibraryExW(L"bcrypt.dll", nullptr, 0x800);
    if (!provider) return false;
    // The main program, then the two libraries.
    bool ok = moduleMatches(provider, nullptr, "0125ac741a7a31eeba0f0c17cb38076f71ec25be72c8f8dca904b04acc304356") &&
              moduleMatches(provider, player, "c444a4581d17e56dcc70a69aeac06c0b8335c02386c65877b0d9a59b183b4011") &&
              moduleMatches(provider, assembly, "0d8fa5d4e25d58f47799679ca99ca84f588db9d98bc3d5cbcacf9d9305faf0d1");
    FreeLibrary(provider);
    return ok;
}
