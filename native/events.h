// Names the steps and failures of the plugin. The release build writes them
// nowhere: append() is the single place where a log can be connected.
#pragma once

#include "windows_api.h"

static bool append(const char* line, U32 length) {
    (void)line;
    (void)length;
    return true;
}

static char* number(char* out, U64 value) {
    char digits[20];
    unsigned n = 0;
    do {
        digits[n++] = '0' + value % 10;
        value /= 10;
    } while (value);
    *out++ = '\t';
    while (n) *out++ = digits[--n];
    return out;
}

// An event. Returns true, so a successful step can end with it.
template<unsigned N>
static bool record(const char (&event)[N]) {
    static_assert(N <= 24);
    char line[128];
    char* out = line;
    for (unsigned i = 0; i + 1 < N; ++i) *out++ = event[i];
    out = number(out, GetCurrentProcessId());
    out = number(out, GetCurrentThreadId());
    out = number(out, GetTickCount64());
    out = number(out, GetModuleHandleW(L"GameAssembly.dll") != nullptr);
    *out++ = '\n';
    if (append(line, static_cast<U32>(out-line))) return true;
    OutputDebugStringW(L"DelusionLanguageProbe: log write failed\n");
    return false;
}

// An event with a number.
template<unsigned N>
static void measure(const char (&label)[N], U32 value) {
    static_assert(N < 32);
    char line[128];
    char* out = line;
    for (unsigned i = 0; i + 1 < N; ++i) *out++ = label[i];
    out = number(out, GetCurrentProcessId());
    out = number(out, GetCurrentThreadId());
    out = number(out, GetTickCount64());
    out = number(out, value);
    *out++ = '\n';
    append(line, static_cast<U32>(out-line));
}

// A failure. Returns false, so a failed step can end with it.
template<unsigned N>
static bool fail(const char (&event)[N]) {
    record(event);
    return false;
}

template<unsigned N>
static void* failNull(const char (&event)[N]) {
    record(event);
    return nullptr;
}
