// What both font steps share: lookups of loaded assets, the characters the
// translation needs and the path of the bundled font.
#pragma once

#include "il2cpp.h"

struct FontApi {
    Class *resources, *object, *font, *tmp, *population;
    const void* (*classType)(Class*);
    void* (*typeObject)(const void*);
    U32 (*length)(void*);
    void* (*unbox)(void*);
    const void* (*returnType)(const void*);
    Class* (*classOf)(const void*);
    void* (*allocate)(Class*);
};
static FontApi fonts;
extern "C" int _fltused = 0; // Required by the compiler for floating point without the C runtime.
static void* (*utf16)(const unsigned short*, int);
static Class* uiText;

// Calls a managed method. Returns null after an exception.
static void* fontCall(const void* method, void* receiver, void** args = nullptr) {
    if (!method) return nullptr;
    void* error = nullptr;
    void* value = api.invoke(method, receiver, args, &error);
    return error ? nullptr : value;
}

// The only loaded object of a type with this name, or null.
static void* namedFont(Class* type, const char* name) {
    auto classType = fonts.classType(type);
    if (!classType) return nullptr;
    void* args[] = {fonts.typeObject(classType)};
    if (!args[0]) return nullptr;
    void* all = fontCall(api.method(fonts.resources, "FindObjectsOfTypeAll", 1), nullptr, args);
    if (!all) return nullptr;
    U32 count = fonts.length(all);
    if (!count || count > 4096) return nullptr;
    auto at = api.method(api.type(all), "GetValueImpl", 1);
    auto getName = api.method(fonts.object, "get_name", 0);
    void* result = nullptr;
    for (U32 i = 0; i < count; ++i) {
        void* index[] = {&i};
        void* item = fontCall(at, all, index);
        if (!item) continue;
        void* label = fontCall(getName, item);
        if (!label) continue;
        auto chars = api.chars(label);
        int n = api.length(label), j = 0;
        if (!chars) continue;
        while (j < n && name[j] && chars[j] == name[j]) ++j;
        if (j != n || name[j]) continue;
        if (result) return nullptr;
        result = item;
    }
    return result;
}

// The characters the original font of the game lacks.
static constexpr char16_t bridgeChars[] = u"АБВГҐДЕЄЖЗИІЇЙКЛМНОПРСТУФХЦЧШЩЬЮЯабвгґдеєжзиіїйклмнопрстуфхцчшщьюя’ʼ«»„“”—–…№";
static_assert(sizeof(bridgeChars) / sizeof(*bridgeChars) == 78);

static bool coversUkrainian(void* asset, const void* has, bool search, bool add) {
    for (auto c : bridgeChars) {
        if (!c) break;
        // HasCharacter takes one character, or its code in some overloads. Both read the same bytes.
        void* args[] = {&c, &search, &add};
        auto box = fontCall(has, asset, args);
        auto ok = box ? static_cast<unsigned char*>(fonts.unbox(box)) : nullptr;
        if (!ok || !*ok) { measure("font-missing", c); return false; }
    }
    return true;
}

// The path of AlagardUA.ttf next to the plugin, as a managed string.
static void* fontPath() {
    wchar_t path[1024];
    U32 i = GetModuleFileNameW(&__ImageBase, path, 1024);
    if (!i || i >= 1024) return failNull("ttf-module-path");
    if (!utf16) return failNull("ttf-binding-missing");
    while (i && path[i-1] != L'\\' && path[i-1] != L'/') --i;
    constexpr wchar_t name[] = L"AlagardUA.ttf";
    if (!i || i + sizeof(name)/sizeof(*name) > 1024) return failNull("ttf-path-size");
    for (auto c : name) path[i++] = c;
    // FILE_FLAG_OPEN_REPARSE_POINT: do not follow a link.
    auto file = CreateFileW(path, 0x80000000u, 1, nullptr, 3, 0x00200000, nullptr);
    if (file == reinterpret_cast<void*>(-1)) return failNull("ttf-open-error");
    U32 signature = 0, bytes = 0;
    bool read = ReadFile(file, &signature, sizeof(signature), &bytes, nullptr);
    if (!CloseHandle(file)) return failNull("ttf-close-error");
    if (!read || bytes != sizeof(signature)) return failNull("ttf-read-error");
    if (signature != 0x100) return failNull("ttf-header-error");
    record("ttf-file-ok");
    static unsigned short units[1024];
    for (U32 j = 0; j < i; ++j) units[j] = path[j] == L'\\' ? '/' : path[j];
    auto value = utf16(units, i-1);
    if (!value) return failNull("ttf-utf16-null");
    measure("ttf-path-units", i-1);
    return value;
}

struct StaticAtlas {
    Class *engine, *texture, *format, *material, *script, *character, *packing, *render, *label;
    const void* (*methods)(Class*, void**);
    const char* (*name)(const void*);
    U32 (*arity)(const void*);
    const void* (*param)(const void*, U32);
    const char* (*className)(Class*);
    void* (*array)(Class*, U64);
    void (*assign)(void*, void*, void*);
};
static StaticAtlas atlas;

// Some methods have several overloads with the same number of parameters.
// This picks the one whose parameter types match and fails if two do.
static const void* overload(Class* type, const char* name, U32 count, U32 slot, const char* expected,
                            const char* second = nullptr, const char* third = nullptr) {
    void* it = nullptr;
    const void* match = nullptr;
    while (auto method = atlas.methods(type, &it)) {
        if (!same(atlas.name(method), name) || atlas.arity(method) != count) continue;
        auto accepts = [&](U32 index, const char* wanted) {
            if (!wanted) return true;
            auto t = index < count ? atlas.param(method, index) : nullptr;
            auto c = t ? fonts.classOf(t) : nullptr;
            return c && same(atlas.className(c), wanted);
        };
        if (!accepts(slot, expected) || !accepts(1, second) || !accepts(2, third)) continue;
        if (match) return nullptr;
        match = method;
    }
    return match;
}

// Like fontCall, for a method whose result does not matter.
static bool execute(const void* method, void* target, void** args = nullptr) {
    if (!method) return false;
    void* exception = nullptr;
    api.invoke(method, target, args, &exception);
    return !exception;
}

static bool put(void* obj, const char* method, void* value) {
    void* args[] = {value};
    return obj && value && execute(api.method(api.type(obj), method, 1), obj, args);
}

static bool constant(Class* type, const char* name, int& out) {
    auto field = api.field(type, name);
    if (!field) return false;
    api.readStatic(field, &out);
    return true;
}
