struct IUnityInterfaces;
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
__declspec(dllimport) __declspec(noreturn) void ExitProcess(U32);
}
extern "C" {
__declspec(dllimport) void* LoadLibraryExW(const wchar_t*, void*, U32);
__declspec(dllimport) int FreeLibrary(void*);
__declspec(dllimport) U64 VirtualQuery(const void*, void*, U64);
}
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
    void* provider = LoadLibraryExW(L"bcrypt.dll", nullptr, 0x800);
    if (!provider) return false;
    bool ok = moduleMatches(provider, nullptr, "0125ac741a7a31eeba0f0c17cb38076f71ec25be72c8f8dca904b04acc304356") &&
              moduleMatches(provider, player, "c444a4581d17e56dcc70a69aeac06c0b8335c02386c65877b0d9a59b183b4011") &&
              moduleMatches(provider, assembly, "0d8fa5d4e25d58f47799679ca99ca84f588db9d98bc3d5cbcacf9d9305faf0d1");
    FreeLibrary(provider);
    return ok;
}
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
struct Domain;
struct Thread;
struct Assembly;
struct Image;
struct Class;
static bool same(const char* a, const char* b) {
    if (!a) return false;
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}
using TimerProc = void(*)(void*, U32, U64, U32);
struct Reader {
    Thread* (*current)();
    Class* (*parent)(Class*);
    void* (*field)(Class*, const char*);
    void (*readStatic)(void*, void*);
    void (*read)(void*, void*, void*);
    Class* (*type)(void*);
    const void* (*method)(Class*, const char*, int);
    void* (*invoke)(const void*, void*, void**, void**);
    void* (*string)(const char*);
    int (*length)(void*);
    const unsigned short* (*chars)(void*);
    U64 (*start)(void*, U64, U32, TimerProc);
    int (*stop)(void*, U64);
};
static Reader api;
static void *settingsField, *textField, *menuField, *readyField, *bookField, *taskField;
static U64 timer, began;
static U32 owner, seen, previous;
static bool busy;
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
static int entries(void* dict) {
    if (!dict) return -1;
    Class* cls = api.type(dict);
    if (!cls) return -2;
    void* used = api.field(cls, "_count");
    void* freeSlots = api.field(cls, "_freeCount");
    if (!used || !freeSlots) return -2;
    int count = 0, removed = 0;
    api.read(dict, used, &count);
    api.read(dict, freeSlots, &removed);
    return count >= removed && removed >= 0 ? count - removed : -2;
}
static bool startLabel(void* value) {
    constexpr char expected[] = "Start Game";
    if (!value || api.length(value) != 10) return false;
    const auto* text = api.chars(value);
    if (!text) return false;
    for (int i = 0; i < 10; ++i) if (text[i] != expected[i]) return false;
    return true;
}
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
extern "C" int _fltused = 0;
static void* (*utf16)(const unsigned short*, int);
static Class* uiText;
static void* fontCall(const void* method, void* receiver, void** args = nullptr) {
    if (!method) return nullptr;
    void* error = nullptr;
    void* value = api.invoke(method, receiver, args, &error);
    return error ? nullptr : value;
}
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
static constexpr char16_t bridgeChars[] = u"АБВГҐДЕЄЖЗИІЇЙКЛМНОПРСТУФХЦЧШЩЬЮЯабвгґдеєжзиіїйклмнопрстуфхцчшщьюя’ʼ«»„“”—–…№";
static_assert(sizeof(bridgeChars) / sizeof(*bridgeChars) == 78);
static bool coversUkrainian(void* asset, const void* has, bool search, bool add) {
    for (auto c : bridgeChars) {
        if (!c) break;
        void* args[] = {&c, &search, &add};
        auto box = fontCall(has, asset, args);
        auto ok = box ? static_cast<unsigned char*>(fonts.unbox(box)) : nullptr;
        if (!ok || !*ok) { measure("font-missing", c); return false; }
    }
    return true;
}
static bool prependFont(void* base, void* extra, const void* has) {
    auto getter = api.method(fonts.tmp, "get_fallbackFontAssetTable", 0);
    auto setter = api.method(fonts.tmp, "set_fallbackFontAssetTable", 1);
    if (!getter || !setter) return false;
    void* error = nullptr;
    void* list = api.invoke(getter, base, nullptr, &error);
    if (error) return false;
    bool fresh = !list;
    if (fresh) {
        auto type = fonts.returnType(getter);
        auto cls = type ? fonts.classOf(type) : nullptr;
        auto ctor = cls ? api.method(cls, ".ctor", 0) : nullptr;
        if (!ctor || !(list = fonts.allocate(cls))) return false;
        api.invoke(ctor, list, nullptr, &error);
        if (error) return false;
    }
    auto insert = api.method(api.type(list), "Insert", 2);
    auto at = api.method(api.type(list), "get_Item", 1);
    if (!insert || !at) return false;
    int first = 0;
    void* args[] = {&first, extra};
    api.invoke(insert, list, args, &error);
    if (error || fontCall(at, list, args) != extra) return false;
    if (fresh) {
        void* assign[] = {list};
        api.invoke(setter, base, assign, &error);
        if (error) return false;
    }
    return fontCall(getter, base) == list && coversUkrainian(base, has, true, false);
}
template<unsigned N>
static void* fontFailure(const char (&event)[N]) {
    record(event);
    return nullptr;
}
static void* fontPath() {
    wchar_t path[1024];
    U32 i = GetModuleFileNameW(&__ImageBase, path, 1024);
    if (!i || i >= 1024) return fontFailure("ttf-module-path");
    if (!utf16) return fontFailure("ttf-binding-missing");
    while (i && path[i-1] != L'\\' && path[i-1] != L'/') --i;
    constexpr wchar_t name[] = L"AlagardUA.ttf";
    if (!i || i + sizeof(name)/sizeof(*name) > 1024) return fontFailure("ttf-path-size");
    for (auto c : name) path[i++] = c;
    auto file = CreateFileW(path, 0x80000000u, 1, nullptr, 3, 0x00200000, nullptr);
    if (file == reinterpret_cast<void*>(-1)) return fontFailure("ttf-open-error");
    U32 signature = 0, bytes = 0;
    bool read = ReadFile(file, &signature, sizeof(signature), &bytes, nullptr);
    if (!CloseHandle(file)) return fontFailure("ttf-close-error");
    if (!read || bytes != sizeof(signature)) return fontFailure("ttf-read-error");
    if (signature != 0x100) return fontFailure("ttf-header-error");
    record("ttf-file-ok");
    static unsigned short units[1024];
    for (U32 j = 0; j < i; ++j) units[j] = path[j] == L'\\' ? '/' : path[j];
    auto value = utf16(units, i-1);
    if (!value) return fontFailure("ttf-utf16-null");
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
static void* newTable(const char* getter) {
    auto m = api.method(fonts.tmp, getter, 0);
    auto t = m ? fonts.returnType(m) : nullptr;
    auto c = t ? fonts.classOf(t) : nullptr;
    auto list = c ? fonts.allocate(c) : nullptr;
    return list && execute(api.method(c, ".ctor", 0), list) ? list : nullptr;
}
static bool constant(Class* type, const char* name, int& out) {
    auto field = api.field(type, name);
    if (!field) return false;
    api.readStatic(field, &out);
    return true;
}
template<unsigned N>
static bool atlasError(const char (&event)[N]) {
    record(event);
    return false;
}
static bool buildGlyphs(void* asset, void* tex, void* glyphs, void* chars, int padding, int mode) {
    auto freeRects = newTable("get_freeGlyphRects");
    auto used = newTable("get_usedGlyphRects");
    int region[] = {0, 0, 1023, 1023}, packing = -1;
    if (!freeRects || !used || !put(freeRects, "Add", region) ||
        !constant(atlas.packing, "BestShortSideFit", packing)) return atlasError("atlas-rects");
    auto index = api.method(atlas.engine, "GetGlyphIndex", 1);
    auto pack = api.method(atlas.engine, "TryAddGlyphToTexture", 8);
    auto ctor = api.method(atlas.character, ".ctor", 3);
    if (!index || !pack || !ctor) return atlasError("atlas-glyph-api");
    int zero = 0;
    U32 count = 0;
    for (char16_t ch : bridgeChars) {
        if (!ch) break;
        U32 code = ch;
        void* query[] = {&code};
        auto box = fontCall(index, nullptr, query);
        auto value = box ? static_cast<U32*>(fonts.unbox(box)) : nullptr;
        if (!value || !*value) { measure("atlas-no-index", code); return false; }
        U32 id = *value;
        void* glyph = nullptr;
        void* args[] = {&id, &padding, &packing, freeRects, used, &mode, tex, &glyph};
        box = fontCall(pack, nullptr, args);
        auto ok = box ? static_cast<unsigned char*>(fonts.unbox(box)) : nullptr;
        if (!ok || !*ok || !glyph) { measure("atlas-pack-error", code); return false; }
        auto character = fonts.allocate(atlas.character);
        void* init[] = {&code, asset, glyph};
        if (!character || !put(glyph, "set_atlasIndex", &zero) || !put(glyphs, "Add", glyph) ||
            !execute(ctor, character, init) || !put(chars, "Add", character)) {
            measure("atlas-table-error", code);
            return false;
        }
        ++count;
    }
    measure("atlas-glyphs", count);
    return count == 77;
}
static bool copyMaterial(void* base, void* asset, void* tex) {
    auto parent = api.parent(fonts.tmp);
    auto field = parent ? api.field(parent, "material") : nullptr;
    if (!field) return false;
    void* original = nullptr;
    api.read(base, field, &original);
    if (!original) return false;
    void* mat = fonts.allocate(atlas.material);
    void* source[] = {original};
    if (!mat || !execute(overload(atlas.material, ".ctor", 1, 0, "Material"), mat, source)) return false;
    void* texture[] = {api.string("_MainTex"), tex};
    if (!texture[0] || !execute(overload(atlas.material, "SetTexture", 2, 0, "String"), mat, texture))
        return false;
    auto set = overload(atlas.material, "SetFloat", 2, 0, "String");
    const char* keys[] = {"_TextureWidth", "_TextureHeight", "_GradientScale"};
    for (int i = 0; i < 3; ++i) {
        float value = i == 2 ? 6.f : 1024.f;
        void* args[] = {api.string(keys[i]), &value};
        if (!args[0] || !execute(set, mat, args)) return false;
    }
    atlas.assign(asset, field, mat);
    void* check = nullptr;
    api.read(asset, field, &check);
    return check == mat;
}
static bool refreshLabels(void* base) {
    auto type = fonts.classType(atlas.label);
    void* args[] = {type ? fonts.typeObject(type) : nullptr};
    if (!args[0]) return false;
    auto all = fontCall(api.method(fonts.resources, "FindObjectsOfTypeAll", 1), nullptr, args);
    if (!all || fonts.length(all) > 8192) return false;
    auto at = api.method(api.type(all), "GetValueImpl", 1);
    auto get = api.method(atlas.label, "get_font", 0);
    auto dirty = api.method(atlas.label, "SetAllDirty", 0);
    if (!at || !get || !dirty) return false;
    U32 updated = 0;
    for (U32 i = 0; i < fonts.length(all); ++i) {
        void* pos[] = {&i};
        auto label = fontCall(at, all, pos);
        if (!label) return false;
        void* err = nullptr;
        auto font = api.invoke(get, label, nullptr, &err);
        if (err) return false;
        if (font != base) continue;
        if (!execute(dirty, label)) return false;
        ++updated;
    }
    measure("atlas-labels", updated);
    return true;
}
static bool linkAtlas(void* base, void* asset, const void* has) {
    auto getter = api.method(fonts.tmp, "get_fallbackFontAssetTable", 0);
    auto setter = api.method(fonts.tmp, "set_fallbackFontAssetTable", 1);
    if (!getter || !setter) return false;
    void* error = nullptr;
    auto old = api.invoke(getter, base, nullptr, &error);
    if (error) return false;
    auto fresh = newTable("get_fallbackFontAssetTable");
    if (!fresh || !put(fresh, "Add", asset)) return false;
    if (old) {
        auto cls = api.type(old);
        auto box = fontCall(api.method(cls, "get_Count", 0), old);
        auto n = box ? static_cast<int*>(fonts.unbox(box)) : nullptr;
        if (!n || *n < 0 || *n > 4096) return false;
        int count = *n;
        auto at = api.method(cls, "get_Item", 1);
        auto name = api.method(fonts.object, "get_name", 0);
        for (int i = 0; i < count; ++i) {
            void* args[] = {&i};
            auto item = fontCall(at, old, args);
            if (!item) return false;
            auto label = fontCall(name, item);
            if (!label || !api.chars(label)) return false;
            auto matches = [&](const char* s) {
                int j = 0, len = api.length(label);
                while (j < len && s[j] && s[j] == api.chars(label)[j]) ++j;
                return j == len && !s[j];
            };
            if (matches("AlagardUA_TMP") || matches("LiberationSans SDF - Fallback")) continue;
            if (!put(fresh, "Add", item)) return false;
        }
    }
    void* args[] = {fresh};
    if (execute(setter, base, args) && fontCall(getter, base) == fresh &&
        coversUkrainian(base, has, true, false) && refreshLabels(base)) return true;
    args[0] = old;
    if (!execute(setter, base, args) || fontCall(getter, base) != old) record("atlas-restore-error");
    else record("atlas-restored");
    return false;
}
struct UiFamily {
    Class *text, *tracker;
    void* (*installed)();
    void* (*get)(void*);
    void (*set)(void*, void*);
};
static UiFamily family;
static bool sameFace(const U32* ids, const U32* reference, U32 count) {
    if (!count) return false;
    for (U32 i = 0; i < count; ++i)
        if (!ids[i] || ids[i] != reference[i]) return false;
    return true;
}
static bool faceIndices(void* source, const char* type, U32* ids) {
    auto load = overload(atlas.engine, "LoadFontFace", 3, 0, type, "Int32", "Int32");
    auto index = api.method(atlas.engine, "GetGlyphIndex", 1);
    if (!source || !load || !index) return false;
    int point = 72, zero = 0;
    void* args[] = {source, &point, &zero};
    auto result = fontCall(load, nullptr, args);
    if (!result || *static_cast<int*>(fonts.unbox(result))) return false;
    for (char16_t ch : bridgeChars) {
        if (!ch) break;
        U32 code = ch;
        void* query[] = {&code};
        auto box = fontCall(index, nullptr, query);
        if (!box) return false;
        *ids++ = *static_cast<U32*>(fonts.unbox(box));
    }
    return true;
}
static int uiNumber(void* obj, const char* method, bool flag = false) {
    auto box = fontCall(api.method(api.type(obj), method, 0), obj);
    auto p = box ? fonts.unbox(box) : nullptr;
    if (!p) return -1;
    return flag ? int(*static_cast<unsigned char*>(p)) : *static_cast<int*>(p);
}
static bool readFit(void* label, void* font, int* values) {
    if (!label || fontCall(api.method(family.text, "get_font", 0), label) != font) return false;
    values[0] = uiNumber(font, "get_dynamic", true);
    values[1] = uiNumber(label, "get_resizeTextForBestFit", true);
    values[2] = uiNumber(label, "get_resizeTextMinSize");
    values[3] = uiNumber(label, "get_resizeTextMaxSize");
    values[4] = uiNumber(label, "get_fontSize");
    return values[0] == 1 && values[1] >= 0 && values[2] >= 0 && values[3] >= 0 && values[4] > 0;
}
struct FontPathView {
    const char* data;
    U64 reserved, length, capacity;
    U32 storage, label;
};
static_assert(sizeof(FontPathView) == 40);
static bool indexFile(void* path) {
    auto player = static_cast<unsigned char*>(GetModuleHandleW(L"UnityPlayer.dll"));
    if (!player || reinterpret_cast<unsigned char*>(GetProcAddress(player, "UnityMain")) != player + 0x80a3c0)
        return false;
    constexpr unsigned char entry[] = {0x48,0x8b,0xc4,0x55,0x48,0x8d,0xa8,0x18,0xff,0xff,0xff,
                                       0x48,0x81,0xec,0xe0,0x01,0,0,0x48,0x89,0x58,0x08};
    auto visit = player + 0xcc8420;
    struct Region {
        void *base, *allocation;
        U32 initial, partition;
        U64 size;
        U32 state, protection, type, padding;
    } region;
    static_assert(sizeof(Region) == 48);
    if (VirtualQuery(visit, &region, sizeof(region)) != sizeof(region) || region.allocation != player ||
        region.state != 0x1000 || region.type != 0x1000000 || (region.protection & 0x100) ||
        !(region.protection & 0xe0) || region.size < sizeof(entry) ||
        U64(visit) - U64(region.base) > region.size - sizeof(entry)) return false;
    for (U32 i = 0; i < sizeof(entry); ++i) if (visit[i] != entry[i]) return false;
    static char file[1024];
    int n = api.length(path);
    if (n <= 24 || n >= 1024) return false;
    for (int i = 0; i < n; ++i) {
        auto ch = api.chars(path)[i];
        if (!ch || ch > 127) return false;
        file[i] = static_cast<char>(ch);
    }
    file[n] = 0;
    const FontPathView view{file, 0, U64(n), U64(n)+1, 0, 0x4b};
    reinterpret_cast<void(*)(const FontPathView*)>(visit)(&view);
    return true;
}
static void* uiAt(void* list, U32 i) {
    void* args[] = {&i};
    return fontCall(api.method(api.type(list), "GetValueImpl", 1), list, args);
}
static bool isAlagard(const unsigned short* data, int length) {
    constexpr char key[] = "alagard ua";
    if (!data || length != 10) return false;
    for (int i = 0; i < length; ++i) {
        auto c = data[i];
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c != key[i]) return false;
    }
    return true;
}
static void* lookupFamily(void* list) {
    for (U32 i = 0; i < fonts.length(list); ++i) {
        auto item = uiAt(list, i);
        if (item && isAlagard(api.chars(item), api.length(item))) return item;
    }
    return nullptr;
}
static bool installFamily() {
    if (!family.text || !family.tracker || !family.installed || !family.get || !family.set)
        return atlasError("ui-bindings");
    auto font = namedFont(fonts.font, "alagard_by_pix3m-d6awiwp");
    auto label = namedFont(family.text, "Text_Start");
    int before[5], after[5];
    if (!font || !readFit(label, font, before)) return atlasError("ui-baseline");
    measure("ui-best-fit", before[1]);
    measure("ui-min", before[2]);
    measure("ui-max", before[3]);
    measure("ui-nominal", before[4]);
    auto path = fontPath();
    if (!path) return false;
    constexpr int count = sizeof(bridgeChars)/sizeof(*bridgeChars) - 1;
    U32 ref[count], ids[count];
    if (!faceIndices(path, "String", ref) || !sameFace(ref, ref, count))
        return atlasError("ui-reference");
    measure("ui-reference-count", count);
    if (!faceIndices(font, "Font", ids)) return atlasError("ui-control");
    measure("ui-stock-match", sameFace(ids, ref, count));
    if (sameFace(ids, ref, count)) return atlasError("ui-stock-unexpected");
    auto original = family.get(font);
    auto old = family.installed();
    if (!original || fonts.length(original) != 1 || !old || !fonts.length(old) ||
        fonts.length(old) > 4096 || lookupFamily(old)) return atlasError("ui-index-baseline");
    measure("ui-index-before", fonts.length(old));
    if (!indexFile(path)) return atlasError("ui-index-player");
    auto now = family.installed();
    if (!now) return atlasError("ui-index-missing");
    measure("ui-index-after", fonts.length(now));
    if (fonts.length(now) != fonts.length(old)+1) return atlasError("ui-index-count");
    auto name = lookupFamily(now);
    if (!name) return atlasError("ui-index-name");
    record("ui-index-match");
    auto names = atlas.array(api.type(name), 2);
    if (!names) return atlasError("ui-array");
    for (U32 i = 0; i < 2; ++i) {
        void* slot[] = {i ? name : uiAt(original, 0), &i};
        if (!slot[0] || !execute(api.method(api.type(names), "SetValueImpl", 2), names, slot))
            return atlasError("ui-array-item");
    }
    void* arg[] = {font};
    family.set(font, names);
    auto check = family.get(font);
    bool valid = check && fonts.length(check) == 2 && lookupFamily(check) &&
                 execute(api.method(family.tracker, "RebuildForFont", 1), nullptr, arg) &&
                 readFit(label, font, after);
    for (int i = 0; valid && i < 5; ++i) valid = before[i] == after[i];
    if (!valid) {
        family.set(font, original);
        return atlasError("ui-fit-changed");
    }
    return record("ui-settings-preserved");
}
static bool installStaticFont() {
    if (!atlas.engine || !atlas.texture || !atlas.format || !atlas.material || !atlas.script ||
        !atlas.character || !atlas.packing || !atlas.render || !atlas.label) return atlasError("atlas-types");
    auto base = namedFont(fonts.tmp, "Alagard_TMP");
    if (!base) return atlasError("atlas-original");
    auto path = fontPath();
    if (!path) return false;
    auto engine = atlas.engine;
    auto init = fontCall(api.method(engine, "InitializeFontEngine", 0), nullptr);
    auto status = init ? static_cast<int*>(fonts.unbox(init)) : nullptr;
    if (!status || *status) return atlasError("atlas-init");
    int point = 72, zero = 0, width = 1024, padding = 5, mode = -1, alpha = -1, population = -1;
    void* load[] = {path, &point, &zero};
    auto method = overload(engine, "LoadFontFace", 3, 0, "String", "Int32", "Int32");
    if (!method) return atlasError("atlas-face-signature");
    void* exception = nullptr;
    auto result = api.invoke(method, nullptr, load, &exception);
    if (exception) return atlasError("atlas-face-exception");
    status = result ? static_cast<int*>(fonts.unbox(result)) : nullptr;
    if (!status) return atlasError("atlas-face-call");
    measure("atlas-face-status", *status);
    if (*status) return false;
    auto face = fontCall(api.method(engine, "GetFaceInfo", 0), nullptr);
    if (!face || !constant(atlas.render, "SDFAA", mode) ||
        !constant(atlas.format, "Alpha8", alpha) ||
        !constant(fonts.population, "Static", population) || population != 0)
        return atlasError("atlas-settings");
    void* tex = fonts.allocate(atlas.texture);
    bool off = false;
    void* setup[] = {&width, &width, &alpha, &off};
    void* reset[] = {tex};
    if (!tex || !execute(overload(atlas.texture, ".ctor", 4, 3, "Boolean"), tex, setup) ||
        !execute(api.method(engine, "ResetAtlasTexture", 1), nullptr, reset)) return atlasError("atlas-texture");
    auto type = fonts.classType(fonts.tmp);
    void* args[] = {type ? fonts.typeObject(type) : nullptr};
    if (!args[0]) return atlasError("atlas-asset-type");
    auto asset = fontCall(api.method(atlas.script, "CreateInstance", 1), nullptr, args);
    auto glyphs = newTable("get_glyphTable");
    auto chars = newTable("get_characterTable");
    if (!asset || api.type(asset) != fonts.tmp || !glyphs || !chars ||
        !put(asset, "set_name", api.string("AlagardUA_TMP"))) return atlasError("atlas-asset");
    if (!buildGlyphs(asset, tex, glyphs, chars, padding, mode)) return false;
    void* apply[] = {&off, &off};
    auto textures = atlas.array(atlas.texture, 1);
    void* slot[] = {tex, &zero};
    if (!execute(api.method(atlas.texture, "Apply", 2), tex, apply) || !textures ||
        !execute(api.method(api.type(textures), "SetValueImpl", 2), textures, slot))
        return atlasError("atlas-upload");
    if (!put(asset, "set_version", api.string("1.1.0")) || !put(asset, "set_faceInfo", fonts.unbox(face)) ||
        !put(asset, "set_atlasWidth", &width) || !put(asset, "set_atlasHeight", &width) ||
        !put(asset, "set_atlasPadding", &padding) || !put(asset, "set_atlasRenderMode", &mode) ||
        !put(asset, "set_atlasPopulationMode", &population) || !put(asset, "set_atlasTextures", textures) ||
        !put(asset, "set_glyphTable", glyphs) || !put(asset, "set_characterTable", chars))
        return atlasError("atlas-properties");
    if (!copyMaterial(base, asset, tex)) return atlasError("atlas-material");
    if (!execute(api.method(fonts.tmp, "ReadFontAssetDefinition", 0), asset))
        return atlasError("atlas-definition");
    auto has = api.method(fonts.tmp, "HasCharacter", 3);
    if (!has || !coversUkrainian(asset, has, false, false)) return atlasError("atlas-direct");
    if (!linkAtlas(base, asset, has)) return atlasError("atlas-fallback");
    return record("atlas-verified");
}
static bool installFont() {
    void* source = namedFont(fonts.font, "alagard_by_pix3m-d6awiwp");
    void* base = namedFont(fonts.tmp, "Alagard_TMP");
    if (!source || !base) { record("font-not-loaded"); return false; }
    auto mode = fontCall(api.method(fonts.tmp, "get_atlasRenderMode", 0), base);
    auto render = mode ? static_cast<int*>(fonts.unbox(mode)) : nullptr;
    auto dynamic = api.field(fonts.population, "Dynamic");
    auto has = api.method(fonts.tmp, "HasCharacter", 3);
    if (!render || !dynamic || !has) return false;
    int point = 72, padding = 5, size = 1024, population = -1, rendering = *render;
    api.readStatic(dynamic, &population);
    if (population != 1) return false;
    bool multi = false;
    void* args[] = {source, &point, &padding, &rendering, &size, &size, &population, &multi};
    void* extra = fontCall(api.method(fonts.tmp, "CreateFontAsset", 8), nullptr, args);
    if (!extra) { record("font-create-error"); return false; }
    if (!coversUkrainian(extra, has, false, true) || !coversUkrainian(extra, has, false, false))
        return false;
    if (!prependFont(base, extra, has)) return false;
    return record("font-verified");
}
struct MenuRow { char *key, *original, *target; };
constexpr unsigned rows = 949, cellLimit = 4096;
static char input[5 * 1024 * 1024];
enum Group { Dialogue, Item, Task, Book, Literal, Groups };
struct Line { Group group; char *tag, *key, *part, *source, *target; int index; };
constexpr U32 totals[Groups] = {10285, 648, 390, 58, 23};
constexpr U32 extraRows = 12353 - rows;
static Line lines[extraRows];
static Line* literals[23];
static bool literalSeen[23];
static Class *itemType, *inventoryType, *questType, *sceneType, *tmpTextType, *shopTypes[3];
static bool followText;
static U64 nextCheck;
static int lastScene;
static bool parseExtra(char* data, U32 size, U32 pos) {
    U32 counts[Groups] = {};
    for (auto& line : lines) {
        char* p[4];
        for (int j = 0; j < 4; ++j) {
            U32 start = pos;
            while (pos < size && static_cast<unsigned char>(data[pos]) >= 32) ++pos;
            if (start == pos || pos == size || pos-start > (j < 2 ? 110u : 65535u) ||
                data[pos] != (j == 3 ? '\n' : '\t')) return false;
            p[j] = data + start;
            data[pos++] = 0;
        }
        Group g = same(p[0], "TASK") ? Task : same(p[0], "ITEM") ? Item :
                  same(p[0], "BOOK") ? Book : same(p[0], "UILIT") ? Literal : Dialogue;
        if (same(p[0], "GEN") || ++counts[g] > totals[g]) return false;
        line = {g, p[0], p[1], nullptr, p[2], p[3], -1};
        if (g == Literal) {
            if (!same(line.key, "*")) return false;
            literals[counts[g]-1] = &line;
        } else if (g != Dialogue) {
            char* bar = line.key;
            while (*bar && *bar != '|') ++bar;
            if (bar == line.key || !*bar || !bar[1]) return false;
            *bar = 0;
            line.part = bar+1;
            if (g == Book) {
                if (!same(line.part, "title") && !same(line.part, "text")) return false;
            } else if (g == Item || !same(line.key, line.part)) {
                int n = 0;
                for (auto c = line.part; *c; ++c) {
                    if (*c < '0' || *c > '9' || n > 10000000) return false;
                    n = 10*n + (*c-'0');
                }
                if (g == Item && (n < 1 || n > 14)) return false;
                line.index = n;
            }
        }
    }
    for (int i = 0; i < Groups; ++i) if (counts[i] != totals[i]) return false;
    return pos == size;
}
static bool parseMenu(char* data, U32 size, MenuRow* table) {
    if (!size || size >= sizeof(input) || data[size-1] != '\n') return false;
    U32 pos = 0;
    for (unsigned i = 0; i < rows; ++i) {
        char* cells[4];
        for (unsigned col = 0; col < 4; ++col) {
            U32 start = pos;
            while (pos < size && static_cast<unsigned char>(data[pos]) >= 32) ++pos;
            if (start == pos && col != 2) return false;
            if (pos - start > cellLimit || pos == size || data[pos] != (col == 3 ? '\n' : '\t'))
                return false;
            cells[col] = data + start;
            data[pos++] = 0;
        }
        if (!same(cells[0], "GEN")) return false;
        for (unsigned j = 0; j < i; ++j) if (same(cells[1], table[j].key)) return false;
        table[i] = {cells[1], cells[2], cells[3]};
    }
    return parseExtra(data, size, pos);
}
static bool readMenu(MenuRow* table) {
    wchar_t path[1024];
    U32 n = GetModuleFileNameW(&__ImageBase, path, 1024);
    if (!n || n >= 1024) return false;
    while (n && path[n-1] != L'\\' && path[n-1] != L'/') --n;
    constexpr wchar_t name[] = L"DelusionMenu.tsv";
    if (!n || n + sizeof(name)/sizeof(*name) > 1024) return false;
    for (auto c : name) path[n++] = c;
    void* file = CreateFileW(path, 0x80000000u, 1, nullptr, 3, 0x00200000, nullptr);
    if (file == reinterpret_cast<void*>(-1)) return false;
    U32 size = 0;
    bool ok = ReadFile(file, input, sizeof(input), &size, nullptr);
    return CloseHandle(file) && ok && parseMenu(input, size, table);
}
static bool matches(void* menu, const void* lookup, void* key, void* expected, bool detail = false) {
    void *actual = nullptr, *exception = nullptr;
    void* args[] = {key, &actual};
    if (!api.invoke(lookup, menu, args, &exception) || exception || !actual) {
        if (detail) measure("lookup-failure", exception ? 2 : actual ? 1 : 0);
        return false;
    }
    int n = api.length(expected);
    int m = api.length(actual);
    if (n == 0) return m == 0;
    auto a = api.chars(actual), b = api.chars(expected);
    if (!a || !b || n <= 0 || m < 0) return false;
    int i = 0;
    while (i < n && i < m && a[i] == b[i]) ++i;
    if (i == n && i == m) return true;
    if (detail) {
        measure("expected-length", n);
        measure("actual-length", m);
        measure("difference-at", i);
        if (i < m) measure("actual-unit", a[i]);
        if (i < n) measure("expected-unit", b[i]);
    }
    return false;
}
struct Selection {
    MenuRow table[rows];
    unsigned short saved[262144];
    U32 offsets[rows+1];
    void* (*makeString)(const unsigned short*, int);
    bool enabled, blocked;
    void* original(U32 i) {
        return makeString(saved + offsets[i], offsets[i+1] - offsets[i]);
    }
    bool capture(void* menu, const void* lookup) {
        offsets[0] = 0;
        for (U32 i = 0; i < rows; ++i) {
            void *value = nullptr, *error = nullptr;
            void* args[] = {api.string(table[i].key), &value};
            if (!args[0] || !api.invoke(lookup, menu, args, &error) || error || !value) return false;
            int n = api.length(value);
            if (n < 0 || U32(n) > cellLimit || offsets[i] + n > sizeof(saved)/sizeof(*saved))
                return false;
            auto units = api.chars(value);
            if (n && !units) return false;
            for (int j = 0; j < n; ++j) saved[offsets[i]+j] = units[j];
            offsets[i+1] = offsets[i] + n;
        }
        return true;
    }
    bool verify(void* texts, void* menu, const void* lookup, bool uk) {
        void* current = nullptr;
        api.read(texts, menuField, &current);
        if (current != menu || entries(menu) != int(rows)) return false;
        for (U32 i = 0; i < rows; ++i) {
            auto key = api.string(table[i].key);
            auto value = uk ? api.string(table[i].target) : original(i);
            if (!key || !value || !matches(menu, lookup, key, value)) return false;
        }
        return true;
    }
    bool apply(void* texts, void* menu, const void* lookup, const void* set, const void* refresh,
               bool uk, U32 count, U32& attempted) {
        void* error = nullptr;
        for (U32 i = 0; i < count; ++i) {
            void* args[] = {api.string(table[i].key), uk ? api.string(table[i].target) : original(i)};
            if (!args[0] || !args[1]) return false;
            attempted = i + 1;
            api.invoke(set, menu, args, &error);
            if (error) return false;
        }
        api.invoke(refresh, texts, nullptr, &error);
        return !error && verify(texts, menu, lookup, uk);
    }
    bool select(void* texts, bool uk) {
        if (blocked || !texts || !makeString) return false;
        if (uk == enabled) return true;
        void* menu = nullptr;
        api.read(texts, menuField, &menu);
        if (entries(menu) != int(rows)) return false;
        auto lookup = api.method(api.type(menu), "TryGetValue", 2);
        auto set = api.method(api.type(menu), "set_Item", 2);
        auto refresh = api.method(api.type(texts), "RefreshText", 0);
        if (!lookup || !set || !refresh) return false;
        if (uk && (!readMenu(table) || !capture(menu, lookup))) return false;
        if (!verify(texts, menu, lookup, enabled)) return false;
        U32 attempted = 0;
        if (apply(texts, menu, lookup, set, refresh, uk, rows, attempted)) {
            enabled = uk;
            return true;
        }
        void* current = nullptr;
        api.read(texts, menuField, &current);
        U32 restored = 0;
        if (current != menu || entries(menu) != int(rows) ||
            !apply(texts, menu, lookup, set, refresh, enabled, attempted, restored)) {
            blocked = true;
            record("selector-restore-error");
        }
        return false;
    }
};
static bool preference(bool& enabled, bool save) {
    wchar_t path[1024];
    U32 i = GetModuleFileNameW(&__ImageBase, path, 1024);
    if (!i || i >= 1024) return false;
    while (i && path[i-1] != L'\\' && path[i-1] != L'/') --i;
    constexpr wchar_t name[] = L"DelusionUA.choice";
    if (!i || i + sizeof(name)/sizeof(*name) > 1024) return false;
    for (auto c : name) path[i++] = c;
    auto file = CreateFileW(path, save ? 0x40000000u : 0x80000000u, 1, nullptr, 3, 0x00200000, nullptr);
    if (file == reinterpret_cast<void*>(-1)) return false;
    char bytes[2] = {enabled ? '1' : '0', 0};
    U32 n = 0;
    bool ok = save ? WriteFile(file, bytes, 1, &n, nullptr) : ReadFile(file, bytes, 2, &n, nullptr);
    if (!CloseHandle(file) || !ok || n != 1 || (bytes[0] != '0' && bytes[0] != '1')) return false;
    if (!save) enabled = bytes[0] == '1';
    return true;
}
static bool selectorLive;
static bool testFifth(void* texts);
static bool selectWorld(void*, bool);
static bool worldTick(void*, bool);
static bool restoreBaseIndex();
static Selection selection;
static void (*assignObject)(void*, void*, void*);
static Class* toggleType;
static void* componentField(void* instance, const char* name) {
    auto field = instance ? api.field(api.type(instance), name) : nullptr;
    void* result = nullptr;
    if (field) api.read(instance, field, &result);
    return result;
}
static void* property(void* instance, const char* name) {
    return instance ? fontCall(api.method(api.type(instance), name, 0), instance) : nullptr;
}
static bool writeProperty(void* instance, const char* name, void* value) {
    auto set = instance ? api.method(api.type(instance), name, 1) : nullptr;
    if (!set || !value) return false;
    void* args[] = {value};
    void* error = nullptr;
    api.invoke(set, instance, args, &error);
    return !error;
}
static void* child(void* transform, const char* name) {
    if (!transform) return nullptr;
    void* args[] = {api.string(name)};
    return args[0] ? fontCall(api.method(api.type(transform), "Find", 1), transform, args) : nullptr;
}
static void* component(void* transform, Class* cls) {
    if (!transform || !cls) return nullptr;
    auto type = fonts.classType(cls);
    bool inactive = true;
    void* args[] = {type ? fonts.typeObject(type) : nullptr, &inactive};
    return args[0] ? fontCall(api.method(api.type(transform), "GetComponentInChildren", 2),
                              transform, args) : nullptr;
}
static bool readFlag(void* instance, const char* name, bool& value) {
    auto box = property(instance, name);
    auto bit = box ? static_cast<unsigned char*>(fonts.unbox(box)) : nullptr;
    if (!bit) return false;
    value = *bit != 0;
    return true;
}
static bool setupSelector(void* settings, bool initial = false) {
    auto row = componentField(settings, "languageParent");
    auto parent = property(row, "get_transform");
    auto grid = property(parent, "get_parent");
    parent = child(grid, "CameraMotion");
    auto source = child(child(grid, "Brightness"), "Vsynch");
    auto model = componentField(settings, "vSynchToggle");
    bool shown = true, off = false;
    if (!parent) return atlasError("no-motion-row");
    if (!source || !model || component(source, toggleType) != model)
        return atlasError("no-vsync-container");
    if (!readFlag(property(parent, "get_gameObject"), "get_activeInHierarchy", shown) ||
        shown || child(parent, "DelusionUA")) return atlasError("motion-row-busy");
    auto click = api.field(toggleType, "onValueChanged");
    auto old = componentField(model, "onValueChanged");
    if (!old || !click) return false;
    auto type = api.type(old);
    auto ctor = api.method(type, ".ctor", 0);
    auto fresh = fonts.allocate(type);
    if (!ctor || !fresh) return false;
    void* error = nullptr;
    api.invoke(ctor, fresh, nullptr, &error);
    if (error) return false;
    auto destroy = api.method(fonts.object, "Destroy", 1);
    if (!destroy) return atlasError("no-clone-cleanup");
    void* args[] = {source, parent, &off};
    auto slot = fontCall(api.method(fonts.object, "Internal_CloneSingleWithParent", 3), nullptr, args);
    if (!slot || slot == source) return atlasError("slot-clone-error");
    struct PendingSlot {
        void* slot;
        const void* destroy;
        ~PendingSlot() {
            if (!slot) return;
            auto object = property(slot, "get_gameObject");
            bool inactive = false;
            writeProperty(object, "SetActive", &inactive);
            void* args[] = {object};
            if (!execute(destroy, nullptr, args))
                OutputDebugStringW(L"DelusionUA: selector cleanup failed.");
        }
    } pending{slot, destroy};
    if (property(slot, "get_parent") != parent ||
        !writeProperty(slot, "set_name", api.string("DelusionUA")) ||
        child(parent, "DelusionUA") != slot) return atlasError("slot-clone-error");
    auto copy = component(slot, toggleType);
    if (!copy || copy == model || api.type(copy) != toggleType) return false;
    auto group = api.method(toggleType, "get_group", 0);
    if (!group || api.invoke(group, copy, nullptr, &error) || error) return false;
    assignObject(copy, click, fresh);
    if (componentField(copy, "onValueChanged") != fresh ||
        componentField(model, "onValueChanged") != old ||
        !writeProperty(copy, "SetIsOnWithoutNotify", &initial) ||
        component(child(parent, "DelusionUA"), toggleType) != copy) return false;
    auto label = component(child(slot, "Text-Res"), uiText);
    if (!label || !writeProperty(label, "set_text", api.string(u8"Українська")))
        return atlasError("slot-label-error");
    if (property(slot, "get_parent") != parent || componentField(model, "onValueChanged") != old)
        return atlasError("slot-binding-error");
    pending.slot = nullptr;
    selection.makeString = utf16;
    return record("selector-ready");
}
static bool failed;
template<class Restore, class Save, class Notify>
static bool recoverSelector(Restore restore, Save save, Notify notify) {
    failed = true;
    bool restored = !selection.enabled || restore();
    bool saved = restored && !selection.enabled && save();
    bool shown = notify();
    OutputDebugStringW(L"DelusionUA: selector error. Verify package and restart.");
    if (!saved || !shown || selection.blocked) {
        selection.blocked = true;
        return false;
    }
    return true;
}
static bool recoveryPending;
static bool recoverActiveChoice() {
    void *settings = nullptr, *texts = nullptr;
    api.readStatic(settingsField, &settings);
    api.readStatic(textField, &texts);
    if (selection.enabled && (!restoreBaseIndex() || !texts)) {
        if (!recoveryPending) OutputDebugStringW(L"DelusionUA: waiting for language context.");
        recoveryPending = true;
        return true;
    }
    recoveryPending = false;
    return recoverSelector([&] { return texts && selectWorld(texts, false); }, [] {
        bool off = false, saved = true;
        return preference(off, true) && preference(saved, false) && !saved;
    }, [&] {
        auto row = componentField(settings, "languageParent");
        auto grid = property(property(row, "get_transform"), "get_parent");
        auto slot = child(child(grid, "CameraMotion"), "DelusionUA");
        auto copy = component(slot, toggleType);
        auto label = component(child(slot, "Text-Res"), uiText);
        bool reset = writeProperty(copy, "SetIsOnWithoutNotify", &selection.enabled);
        return writeProperty(label, "set_text", api.string(u8"Помилка UA")) && reset;
    });
}
static bool pollSelector() {
    void *settings = nullptr, *texts = nullptr;
    api.readStatic(settingsField, &settings);
    api.readStatic(textField, &texts);
    auto row = componentField(settings, "languageParent");
    auto parent = property(row, "get_transform");
    bool visible = false;
    auto container = property(property(parent, "get_parent"), "get_gameObject");
    if (!readFlag(container, "get_activeInHierarchy", visible)) return false;
    if (selection.enabled && !worldTick(texts, visible)) return false;
    static bool wasVisible;
    bool shown = wasVisible;
    wasVisible = visible;
    if (!visible) return true;
    auto slot = child(child(property(parent, "get_parent"), "CameraMotion"), "DelusionUA");
    auto copy = component(slot, toggleType);
    auto label = component(child(slot, "Text-Res"), uiText);
    bool desired = false;
    if (!copy || !label || !readFlag(copy, "get_isOn", desired)) return false;
    if (!shown && desired != selection.enabled) {
        if (!writeProperty(copy, "SetIsOnWithoutNotify", &selection.enabled) ||
            !readFlag(copy, "get_isOn", desired) || desired != selection.enabled) return false;
    }
    if (!shown) measure("choice-opened", desired);
    if (desired != selection.enabled) {
        bool previous = selection.enabled;
        if (!selectWorld(texts, desired)) {
            failed = true;
            bool reset = writeProperty(copy, "SetIsOnWithoutNotify", &selection.enabled);
            writeProperty(label, "set_text", api.string(u8"Помилка UA"));
            return reset && !selection.blocked;
        }
        bool saved = false;
        if (!preference(desired, true) || !preference(saved, false) || saved != desired) {
            bool reverted = preference(previous, true);
            failed = true;
            bool restored = selectWorld(texts, previous);
            bool reset = writeProperty(copy, "SetIsOnWithoutNotify", &selection.enabled);
            writeProperty(label, "set_text", api.string(u8"Помилка UA"));
            record("choice-write-error");
            return reverted && restored && reset && !selection.blocked;
        }
        failed = false;
        if (desired) record("uk-enabled");
        else record("uk-disabled");
        shown = false;
    }
    if (failed) return true;
    auto currentLabel = property(label, "get_text");
    constexpr char16_t title[] = u"Українська";
    bool correct = currentLabel && api.length(currentLabel) == int(sizeof(title)/sizeof(*title))-1;
    for (int i = 0; correct && i < api.length(currentLabel); ++i)
        correct = api.chars(currentLabel)[i] == title[i];
    if (!correct && !writeProperty(label, "set_text", api.string(u8"Українська"))) return false;
    return true;
}
namespace full {
static auto& menuRows = selection.table;
static constexpr int targetIndex = 4;
static constexpr auto targetTag = "4";
static bool stockCheck(void*, bool);
static void* read(void* obj, const char* field) {
    auto member = obj ? api.field(api.type(obj), field) : nullptr;
    void* out = nullptr;
    if (member) api.read(obj, member, &out);
    return out;
}
static void* singleton(Class* cls) {
    auto base = cls ? api.parent(cls) : nullptr;
    auto field = base ? api.field(base, "instance") : nullptr;
    void* out = nullptr;
    if (field) api.readStatic(field, &out);
    return out;
}
static bool french() {
    void* settings = nullptr;
    api.readStatic(settingsField, &settings);
    auto data = read(settings, "settings");
    auto f = data ? api.field(api.type(data), "currentLanguage") : nullptr;
    int language = -1;
    if (f) api.read(data, f, &language);
    return language == targetIndex;
}
static void* get(void* collection, void* key) {
    if (!collection || !key) return nullptr;
    void* args[] = {key};
    return fontCall(api.method(api.type(collection), "get_Item", 1), collection, args);
}
static bool equal(void* a, void* b) {
    if (!a || !b || api.length(a) != api.length(b)) return false;
    auto x = api.chars(a), y = api.chars(b);
    for (int i = 0, n = api.length(a); i < n; ++i) if (x[i] != y[i]) return false;
    return true;
}
static bool fieldText(void* obj, const char* key, void* value, bool write) {
    auto f = obj ? api.field(api.type(obj), key) : nullptr;
    if (!value || !f) return false;
    if (write && !equal(read(obj, key), value)) atlas.assign(obj, f, value);
    return equal(read(obj, key), value);
}
static void* convert(void* texts, const char* raw) {
    void* args[] = {api.string(raw)};
    return fontCall(api.method(api.type(texts), "GenerateTMPTags", 1), texts, args);
}
static void* dialogueKey(const Line& line, const char* language) {
    char key[256];
    char* out = key;
    const char* parts[] = {line.tag, line.key, language};
    for (auto part : parts) {
        *out++ = '<';
        while (*part) *out++ = *part++;
        *out++ = '>';
    }
    *out = 0;
    return api.string(key);
}
static bool dialogue(void* store, void* texts, const Line& line, bool write) {
    if (!store || !get(store, dialogueKey(line, "English"))) return false;
    auto key = dialogueKey(line, targetTag);
    auto value = convert(texts, line.target);
    if (!key || !value) return false;
    void* args[] = {key, value};
    if (write && !execute(api.method(api.type(store), "set_Item", 2), store, args)) return false;
    if (!write) {
        auto tag = dialogueKey(line, "");
        int n = tag ? api.length(tag) : 0;
        void* input[] = {n > 2 ? utf16(api.chars(tag), n-2) : nullptr};
        if (!input[0] || !equal(fontCall(api.method(api.type(texts), "GetTextByTags", 1),
                                        texts, input), value)) return false;
    }
    return equal(get(store, key), value);
}
static void* bookText(const Line& line) {
    if (same(line.part, "title")) return api.string(line.target);
    static char buf[65536 * 4];
    auto out = buf;
    for (auto p = line.target; *p; ++p) {
        if (*p == '#') {
            *out++ = '<'; *out++ = 'b'; *out++ = 'r'; *out++ = '>';
        } else *out++ = *p;
    }
    *out = 0;
    return api.string(buf);
}
static int stageId(void* stage) {
    int id = -1;
    auto f = stage ? api.field(api.type(stage), "stageID") : nullptr;
    if (f) api.read(stage, f, &id);
    return id;
}
static int count(void* list) {
    if (!list) return 0;
    int n = uiNumber(list, "get_Count");
    return n >= 0 && n <= 8192 ? n : -1;
}
static bool task(void* obj, const Line& line, void* value, bool write, bool master) {
    if (!obj || !value) return false;
    if (line.index < 0) return fieldText(obj, "taskTitle", value, write);
    auto stages = read(obj, "stages");
    int n = count(stages);
    if (n < 0) return false;
    bool found = false;
    for (int j = 0; j < n; ++j) {
        auto stage = get(stages, &j);
        if (stageId(stage) != line.index) continue;
        if (!fieldText(stage, "stageDescription", value, write)) return false;
        found = true;
    }
    auto active = read(obj, "activeStage");
    if (stageId(active) == line.index && !fieldText(active, "stageDescription", value, write)) return false;
    return found || !master;
}
static bool contains(void* dict, void* key, bool& found) {
    void* args[] = {key};
    auto box = fontCall(api.method(api.type(dict), "ContainsKey", 1), dict, args);
    auto bit = box ? static_cast<unsigned char*>(fonts.unbox(box)) : nullptr;
    if (!bit) return false;
    found = *bit != 0;
    return true;
}
static bool contains(void* dict, void* key) {
    bool found;
    return contains(dict, key, found) && found;
}
struct Items {
    void *db, *names, *descs, *englishNames, *englishDescs, *database;
    bool init() {
        db = singleton(itemType);
        int en = 0, fr = targetIndex;
        auto nameLoc = read(db, "itemNameLocalizations");
        auto descLoc = read(db, "itemDescriptionLocalizations");
        names = get(nameLoc, &fr);
        descs = get(descLoc, &fr);
        englishNames = get(nameLoc, &en);
        englishDescs = get(descLoc, &en);
        database = read(read(db, "database"), "itemDatabaseDictionary");
        return names && descs && englishNames && englishDescs && names != englishNames &&
               descs != englishDescs && database;
    }
    bool cell(const Line& line, bool write) {
        bool title = line.index % 2;
        U32 slot = (line.index-1)/2;
        auto key = api.string(line.key);
        auto en = get(title ? englishNames : englishDescs, key);
        auto fr = get(title ? names : descs, key);
        if (!fr || !en || fr == en || fonts.length(fr) <= slot || fonts.length(en) <= slot) return false;
        auto val = api.string(line.target);
        if (!title) {
            void* args[] = {val};
            val = fontCall(api.method(api.type(db), "BuildItemDescription", 1), db, args);
        }
        if (!val) return false;
        void* args[] = {val, &slot};
        if (write && !execute(api.method(api.type(fr), "SetValueImpl", 2), fr, args)) return false;
        return equal(uiAt(fr, slot), val);
    }
    bool bind(void* item) {
        auto key = read(item, "itemID");
        if (!key) return false;
        auto a = get(names, key), b = get(descs, key);
        if (!a || !b) return false;
        auto cls = api.type(item);
        auto fa = api.field(cls, "itemNames"), fb = api.field(cls, "itemDescriptions");
        if (!fa || !fb) return false;
        if (read(item, "itemNames") != a) atlas.assign(item, fa, a);
        if (read(item, "itemDescriptions") != b) atlas.assign(item, fb, b);
        return read(item, "itemNames") == a && read(item, "itemDescriptions") == b;
    }
};
static void* allOf(Class* cls) {
    auto type = cls ? fonts.classType(cls) : nullptr;
    void* args[] = {type ? fonts.typeObject(type) : nullptr};
    if (!args[0]) return nullptr;
    auto all = fontCall(api.method(fonts.resources, "FindObjectsOfTypeAll", 1), nullptr, args);
    return all && fonts.length(all) <= 32768 ? all : nullptr;
}
static int rule(void* current) {
    if (!current) return -1;
    auto text = api.chars(current);
    int start = 0, end = api.length(current);
    while (start < end && text[start] <= 32) ++start;
    while (end > start && text[end-1] <= 32) --end;
    U64 id = 14695981039346656037ULL;
    for (int j = start; j < end; ++j) {
        if (text[j] > 127) return -1;
        id = (id ^ text[j]) * 1099511628211ULL;
    }
    char key[17] = {};
    for (int j = 15; j >= 0; --j, id >>= 4) key[j] = "0123456789abcdef"[id & 15];
    for (U32 j = 0; j < totals[Literal]; ++j)
        if (same(key, literals[j]->source)) return int(j);
    return -1;
}
static bool verifyRules() {
    for (U32 i = 0; i < totals[Literal]; ++i) {
        auto key = literals[i]->source;
        for (int k = 0; k < 16; ++k)
            if (!(key[k] >= '0' && key[k] <= '9') && !(key[k] >= 'a' && key[k] <= 'f')) return false;
        if (key[16]) return false;
        for (U32 j = 0; j < i; ++j) if (same(key, literals[j]->source)) return false;
        auto value = api.string(literals[i]->target);
        if (!value || api.length(value) <= 0 || rule(value) >= 0) return false;
    }
    measure("literal-rules-verified", totals[Literal]);
    return true;
}
struct Caption {
    int id, rule, size;
    unsigned short original[96];
};
static Caption captions[2048];
static U32 captionCount;
static bool restoring;
static bool scanUI(bool report) {
    U32 changed = 0;
    Class* types[] = {family.text, tmpTextType};
    for (auto type : types) {
        auto all = allOf(type);
        if (!all) return false;
        auto getter = api.method(type, "get_text", 0);
        auto setter = api.method(type, "set_text", 1);
        if (!getter || !setter) return false;
        for (U32 j = 0; j < fonts.length(all); ++j) {
            auto obj = uiAt(all, j);
            if (!obj) continue;
            auto current = fontCall(getter, obj);
            if (!current || api.length(current) > 96) continue;
            if (restoring) {
                int id = uiNumber(obj, "GetInstanceID");
                for (U32 k = 0; k < captionCount; ++k) {
                    auto& c = captions[k];
                    if (c.id != id || !equal(current, api.string(literals[c.rule]->target))) continue;
                    void* args[] = {utf16(c.original, c.size)};
                    if (!args[0] || !execute(setter, obj, args) ||
                        !equal(fontCall(getter, obj), args[0])) return false;
                    break;
                }
                continue;
            }
            int i = rule(current);
            if (i >= 0) {
                int id = uiNumber(obj, "GetInstanceID");
                U32 k = 0;
                while (k < captionCount && captions[k].id != id) ++k;
                if (!id || k >= 2048) return false;
                if (k == captionCount) ++captionCount;
                auto& c = captions[k];
                c.id = id;
                c.rule = i;
                c.size = api.length(current);
                for (int j = 0; j < c.size; ++j) c.original[j] = api.chars(current)[j];
                void* args[] = {api.string(literals[i]->target)};
                if (!execute(setter, obj, args) || !equal(fontCall(getter, obj), args[0])) return false;
                literalSeen[i] = true;
                ++changed;
            }
        }
    }
    if (changed || report) {
        U32 seenCount = 0;
        for (bool hit : literalSeen) seenCount += hit;
        measure("literal-components", changed);
        measure("literal-distinct", seenCount);
        for (U32 i = 0; i < totals[Literal]; ++i)
            if (!literalSeen[i]) measure("literal-pending", i+1);
    }
    return true;
}
static bool instances(Items& items, void* list, bool array, U32& linked, U32& skipped,
                      [[maybe_unused]] U32 source = 0) {
    if (!list) return true;
    int n = array ? int(fonts.length(list)) : count(list);
    if (n < 0 || n > 8192) return false;
    for (int j = 0; j < n; ++j) {
        auto inst = array ? uiAt(list, j) : get(list, &j);
        auto item = read(inst, "item");
        auto key = read(item, "itemID");
        if (!key) continue;
        bool found = false;
        if (!contains(items.names, key, found)) return atlasError("item-lookup-error");
        if (!found) {
            ++skipped;
            continue;
        }
        if (!items.bind(item)) return atlasError("item-bind-error");
        ++linked;
    }
    return true;
}
static bool copies(Items& items, void* texts, bool report) {
    auto inv = singleton(inventoryType);
    U32 held = 0, others = 0, tasks = 0, skipped = 0;
    if (!instances(items, read(read(inv, "inventoryData"), "inventoryDataList"), false, held, skipped))
        return atlasError("held-error");
    const char* fields[] = {"shopInventory", "shopRestock", "expensiveGoods", "cheapGoods"};
    for (int t = 0; t < 3; ++t) {
        auto all = allOf(shopTypes[t]);
        if (!all) return false;
        for (U32 j = 0; j < fonts.length(all); ++j) {
            auto obj = uiAt(all, j);
            if (t == 2) {
                if (!instances(items, read(obj, "randomItemInstances"), true, others, skipped, 7))
                    return atlasError("chest-error");
            } else for (int f = 0; f < (t ? 2 : 4); ++f)
                if (!instances(items, read(obj, fields[f]), false, others, skipped, 1 + 4*t + f))
                    return atlasError("shop-error");
        }
    }
    auto masters = read(texts, "taskTextData");
    auto quests = allOf(questType);
    if (!masters || !quests) return atlasError("quest-context-error");
    void* lists[] = {read(inv, "currentTaskList"), read(inv, "currentlyShownQuestsList"),
                     read(read(fonts.length(quests) ? uiAt(quests, 0) : nullptr, "playerTasks"), "taskDataList")};
    for (auto list : lists) {
        int n = count(list);
        if (n < 0) return false;
        for (int j = 0; j < n; ++j) {
            auto obj = get(list, &j);
            auto key = read(obj, "taskID");
            if (!key || !contains(masters, key)) continue;
            auto src = get(masters, key);
            if (!fieldText(obj, "taskTitle", read(src, "taskTitle"), true))
                return atlasError("task-title-error");
            ++tasks;
            if (obj == src) continue;
            auto stages = read(src, "stages");
            int size = count(stages);
            if (size < 0) return atlasError("task-list-error");
            for (int k = 0; k < size; ++k) {
                auto stage = get(stages, &k);
                Line line{};
                line.index = stageId(stage);
                auto value = read(stage, "stageDescription");
                if (line.index >= 0 && value && !task(obj, line, value, true, false))
                    return atlasError("task-stage-error");
            }
        }
    }
    if (report) {
        measure("inventory-linked", held);
        measure("item-unmapped", skipped);
        measure("shop-chest-linked", others);
        measure("quest-copies", tasks);
    }
    return scanUI(report) || atlasError("literal-error");
}
static bool tables(void* texts, Items& items, bool write) {
    auto parsed = api.field(api.type(texts), "ParsedTagToText");
    void* store = nullptr;
    if (parsed) api.readStatic(parsed, &store);
    auto books = read(texts, "bookTextData"), tasks = read(texts, "taskTextData");
    if (!store || !books || !tasks || !items.init()) return atlasError("tables-not-ready");
    U32 ok[Groups] = {}, failures = 0;
    for (U32 i = 0; i < extraRows; ++i) {
        auto& line = lines[i];
        bool good = false;
        switch (line.group) {
        case Dialogue:
            good = dialogue(store, texts, line, write);
            break;
        case Book:
            good = fieldText(get(books, api.string(line.key)), same(line.part, "title") ?
                             "bookTitle" : "bookText", bookText(line), write);
            break;
        case Task:
            good = task(get(tasks, api.string(line.key)), line, line.index < 0 ?
                        api.string(line.target) : convert(texts, line.target), write, true);
            break;
        case Item:
            good = items.cell(line, write);
            break;
        case Literal:
            continue;
        default: return false;
        }
        if (good) ++ok[line.group];
        else if (++failures <= 8) measure("text-failed-row", rows + i + 1);
    }
    measure("dialogue-verified", ok[Dialogue]);
    measure("items-verified", ok[Item]);
    measure("tasks-verified", ok[Task]);
    measure("books-verified", ok[Book]);
    for (int g = 0; g < Literal; ++g) if (ok[g] != totals[g]) return false;
    return true;
}
static bool scene(int& handle) {
    if (!sceneType) return false;
    auto box = fontCall(api.method(sceneType, "GetActiveScene", 0), nullptr);
    auto value = box ? static_cast<int*>(fonts.unbox(box)) : nullptr;
    if (!value) return false;
    handle = *value;
    return true;
}
static U64 verifyAt;
static int heldCount;
static bool poll() {
    auto now = GetTickCount64();
    if (now < nextCheck) return true;
    nextCheck = now + 2000;
    void* texts = nullptr;
    api.readStatic(textField, &texts);
    if (!texts || !french()) return atlasError("text-context-lost");
    int current;
    if (!scene(current)) return atlasError("no-active-scene");
    int held = count(read(read(singleton(inventoryType), "inventoryData"), "inventoryDataList"));
    if (current != lastScene || heldCount != held) {
        heldCount = held;
        lastScene = current;
        verifyAt = now + 3000;
        measure("text-scene", current);
    }
    if (verifyAt && now < verifyAt) return true;
    bool verify = verifyAt != 0;
    Items items;
    if (verify) {
        verifyAt = 0;
        auto menu = read(texts, "menuTextData");
        if (!menu || entries(menu) != int(rows)) return atlasError("text-menu-lost");
        auto lookup = api.method(api.type(menu), "TryGetValue", 2);
        if (!lookup) return false;
        for (U32 j = 0; j < rows; ++j)
            if (!matches(menu, lookup, api.string(menuRows[j].key), api.string(menuRows[j].target)))
                return atlasError("text-menu-reset");
        if (!tables(texts, items, false)) return atlasError("text-reset");
        if (!stockCheck(texts, false)) return atlasError("stock-changed");
        measure("scene-verified", 12330);
    } else if (!items.init()) return false;
    if (!copies(items, texts, verify)) return atlasError("copies-error");
    return true;
}
}
static void (*setInteger)(void*, void*, void*);
static void* newDictionary(void* model) {
    auto cls = api.type(model);
    auto dict = fonts.allocate(cls);
    return dict && execute(api.method(cls, ".ctor", 0), dict) ? dict : nullptr;
}
static bool insertKey(void* dict, void* key, void* value) {
    void* args[] = {key, value};
    return key && value && execute(api.method(api.type(dict), "Add", 2), dict, args);
}
static bool removeKey(void* dict, void* key) {
    bool present = true;
    void* args[] = {key};
    return execute(api.method(api.type(dict), "Remove", 1), dict, args) &&
           full::contains(dict, key, present) && !present;
}
static bool testFifth(void* texts) {
    using namespace full;
    if (!texts || !setInteger) return false;
    auto db = singleton(itemType);
    auto names = read(db, "itemNameLocalizations"), descs = read(db, "itemDescriptionLocalizations");
    auto activeNames = read(db, "itemNameDict"), activeDescs = read(db, "itemDescriptionDict");
    auto field = api.field(api.type(texts), "ParsedTagToText");
    void* store = nullptr;
    if (field) api.readStatic(field, &store);
    void* settings = nullptr;
    api.readStatic(settingsField, &settings);
    auto data = read(settings, "settings");
    auto language = data ? api.field(api.type(data), "currentLanguage") : nullptr;
    auto select = db ? api.method(api.type(db), "SetActiveItemLocalizations", 0) : nullptr;
    auto lookup = api.method(api.type(texts), "GetTextByTags", 1);
    int original = -1, uk = 4, en = 0;
    bool used = false;
    if (!language || !select || !lookup || !names || !descs || !store || !activeNames || !activeDescs ||
        !contains(names, &uk, used) || used || !contains(descs, &uk, used) || used)
        return atlasError("fifth-context-error");
    api.read(data, language, &original);
    if (original < 0 || original >= 4 || get(names, &original) != activeNames ||
        get(descs, &original) != activeDescs) return atlasError("fifth-baseline-error");
    Items temp{};
    temp.db = db;
    temp.englishNames = get(names, &en);
    temp.englishDescs = get(descs, &en);
    temp.names = newDictionary(activeNames);
    temp.descs = newDictionary(activeDescs);
    if (!temp.names || !temp.descs) return atlasError("fifth-create-error");
    const Line* sample = nullptr;
    U32 cells = 0;
    for (const auto& line : lines) {
        if (!sample && line.group == Dialogue) {
            auto candidate = dialogueKey(line, "4");
            if (!candidate || !contains(store, candidate, used)) return false;
            auto prior = used ? get(store, candidate) : nullptr;
            if (!used || (prior && !api.length(prior))) sample = &line;
        }
        if (line.group != Item || line.index != 1) continue;
        auto key = api.string(line.key);
        auto a = get(temp.englishNames, key), b = get(temp.englishDescs, key);
        if (!a || !b || !insertKey(temp.names, key, property(a, "Clone")) ||
            !insertKey(temp.descs, key, property(b, "Clone"))) return atlasError("fifth-clone-error");
    }
    for (const auto& line : lines) if (line.group == Item) {
        if (!temp.cell(line, true)) return atlasError("fifth-cell-error");
        ++cells;
    }
    measure("fifth-item-cells", cells);
    if (!sample) return atlasError("no-free-dialogue-tag");
    if (cells != totals[Item]) return false;
    auto key = dialogueKey(*sample, "4");
    auto value = convert(texts, sample->target);
    if (!value || !key || !contains(store, key, used)) return false;
    auto old = used ? get(store, key) : nullptr;
    if (used && (!old || api.length(old))) return atlasError("fifth-tag-occupied");
    auto set = api.method(api.type(store), "set_Item", 2);
    void* args[] = {key, value};
    bool written = execute(set, store, args);
    bool a = written && insertKey(names, &uk, temp.names);
    bool b = a && insertKey(descs, &uk, temp.descs);
    bool ok = false;
    if (b && get(names, &uk) == temp.names && get(descs, &uk) == temp.descs) {
        setInteger(data, language, &uk);
        auto tag = dialogueKey(*sample, "");
        int n = tag ? api.length(tag) : 0;
        void* inputTag[] = {n > 2 ? utf16(api.chars(tag), n-2) : nullptr};
        ok = execute(select, db) && read(db, "itemNameDict") == temp.names &&
             read(db, "itemDescriptionDict") == temp.descs && inputTag[0] &&
             equal(fontCall(lookup, texts, inputTag), value);
        setInteger(data, language, &original);
        if (!execute(select, db)) ok = false;
        if (ok && read(db, "itemNameDict") == activeNames &&
            read(db, "itemDescriptionDict") == activeDescs) {
            measure("fifth-original", original);
            return record("fifth-lookup-ok");
        }
    }
    bool clean = true;
    bool inserted = false;
    if (!contains(descs, &uk, inserted) ||
        (inserted && (get(descs, &uk) != temp.descs || !removeKey(descs, &uk)))) clean = false;
    if (!contains(names, &uk, inserted) ||
        (inserted && (get(names, &uk) != temp.names || !removeKey(names, &uk)))) clean = false;
    args[1] = old;
    bool present = false;
    if (!contains(store, key, present) ||
        (used ? !execute(set, store, args) : present && !removeKey(store, key))) clean = false;
    int after = -1;
    api.read(data, language, &after);
    if (!clean || after != original || read(db, "itemNameDict") != activeNames ||
        read(db, "itemDescriptionDict") != activeDescs || (used && !equal(get(store, key), old)) ||
        !contains(names, &uk, present) || present || !contains(descs, &uk, present) || present) {
        selection.blocked = true;
        return atlasError("fifth-restore-error");
    }
    return atlasError("fifth-lookup-error");
}
namespace full {
static int baseLanguage;
static U64 baseline[5];
static void mix(U64& hash, void* str) {
    int n = str ? api.length(str) : -1;
    hash = (hash ^ U32(n)) * 1099511628211ULL;
    auto chars = str ? api.chars(str) : nullptr;
    for (int j = 0; j < n; ++j) hash = (hash ^ chars[j]) * 1099511628211ULL;
}
static bool stockCheck(void* texts, bool capture) {
    auto parsed = api.field(api.type(texts), "ParsedTagToText");
    void* store = nullptr;
    if (parsed) api.readStatic(parsed, &store);
    auto db = singleton(itemType);
    if (!store || !db) return false;
    const char* tags[] = {"English", "French", "German", "Spanish", "4"};
    for (int i = 0; i < (selection.enabled ? 4 : 5); ++i) {
        auto names = i < 4 ? get(read(db, "itemNameLocalizations"), &i) : nullptr;
        auto descs = i < 4 ? get(read(db, "itemDescriptionLocalizations"), &i) : nullptr;
        if (i < 4 && (!names || !descs)) return false;
        U64 hash = 14695981039346656037ULL;
        for (auto& line : lines) {
            if (line.group == Dialogue) {
                auto key = dialogueKey(line, tags[i]);
                bool present;
                if (!key || !contains(store, key, present)) return false;
                mix(hash, present ? get(store, key) : nullptr);
            } else if (line.group == Item && i < 4) {
                auto a = get(line.index % 2 ? names : descs, api.string(line.key));
                U32 slot = (line.index-1)/2;
                mix(hash, a && slot < fonts.length(a) ? uiAt(a, slot) : nullptr);
            }
        }
        if (capture) baseline[i] = hash;
        else if (baseline[i] != hash) { measure("stock-mismatch", i); return false; }
    }
    if (capture) return record("stock-sampled");
    return selection.enabled ? record("stock-four-ok") : record("stock-all-ok");
}
}
static bool setWorldIndex(bool visible) {
    using namespace full;
    void* settings = nullptr;
    api.readStatic(settingsField, &settings);
    auto data = read(settings, "settings");
    auto field = data ? api.field(api.type(data), "currentLanguage") : nullptr;
    int index = -1, desired = visible ? baseLanguage : targetIndex;
    if (!field || !setInteger) return false;
    api.read(data, field, &index);
    if (index != baseLanguage && index != targetIndex) return atlasError("unexpected-language");
    if (index != desired) {
        setInteger(data, field, &desired);
        api.read(data, field, &index);
        if (index != desired) return false;
        measure("world-index", index);
    }
    return true;
}
static bool restoreBaseIndex() { return setWorldIndex(true); }
static bool worldTick(void* texts, bool visible) {
    using namespace full;
    if (!setWorldIndex(visible || !texts) || !texts) return false;
    if (visible) return true;
    int desired = targetIndex;
    auto db = singleton(itemType);
    if (!db) return false;
    auto a = get(read(db, "itemNameLocalizations"), &desired);
    auto b = get(read(db, "itemDescriptionLocalizations"), &desired);
    if (!a || !b) return atlasError("world-items-missing");
    if (read(db, "itemNameDict") != a || read(db, "itemDescriptionDict") != b) {
        if (!execute(api.method(api.type(db), "UpdateItemText", 0), db) ||
            read(db, "itemNameDict") != a || read(db, "itemDescriptionDict") != b)
            return atlasError("world-items-error");
        record("world-items-active");
    }
    return poll();
}
template<class Activate, class Validate, class Restore>
static bool activateWorld(Activate activate, Validate validate, Restore restore) {
    if (activate() && validate()) return true;
    if (!restore()) selection.blocked = true;
    return false;
}
static bool selectWorld(void* texts, bool uk) {
    using namespace full;
    if (!texts || !setInteger) return false;
    auto parse = api.method(api.type(texts), "ParseAllData", 0);
    Items items{};
    if (uk) {
        void* settings = nullptr;
        api.readStatic(settingsField, &settings);
        auto data = read(settings, "settings");
        auto field = data ? api.field(api.type(data), "currentLanguage") : nullptr;
        if (!field) return false;
        api.read(data, field, &baseLanguage);
        if (baseLanguage < 0 || baseLanguage >= 4 || !stockCheck(texts, true))
            return atlasError("stock-sample-error");
        if (!execute(parse, texts) || !stockCheck(texts, false)) return atlasError("world-parse-error");
        if (!testFifth(texts)) return atlasError("world-choice-error");
        if (!activateWorld([&] { return selection.select(texts, true); },
                           [&] { return tables(texts, items, true) && stockCheck(texts, false) && scene(lastScene); },
                           [&] { return selectWorld(texts, false); }))
            return atlasError("world-table-error");
        nextCheck = verifyAt = GetTickCount64() + 1500;
        return record("world-ready");
    }
    if (!worldTick(texts, true)) { selection.blocked = true; return false; }
    if (selection.enabled && !selection.select(texts, false) && !selection.blocked) return false;
    auto db = singleton(itemType);
    int index = targetIndex;
    bool active = db && execute(api.method(api.type(db), "UpdateItemText", 0), db);
    bool names = active && removeKey(read(db, "itemNameLocalizations"), &index);
    bool descs = active && removeKey(read(db, "itemDescriptionLocalizations"), &index);
    bool parsed = execute(parse, texts);
    if (!names || !descs || !parsed || selection.blocked || !stockCheck(texts, false)) {
        selection.blocked = true;
        return atlasError("stock-restore-error");
    }
    items.names = read(db, "itemNameDict");
    items.descs = read(db, "itemDescriptionDict");
    auto menu = read(texts, "menuTextData");
    restoring = true;
    bool ok = items.names && items.descs && menu &&
              selection.verify(texts, menu, api.method(api.type(menu), "TryGetValue", 2), false) &&
              copies(items, texts, false);
    restoring = false;
    captionCount = 0;
    if (!ok) selection.blocked = true;
    return ok ? record("stock-restored") : atlasError("stock-copy-error");
}
[[maybe_unused]] static void replaceMenu(void* texts, void* menu, const void* lookup, int before) {
    if (before != int(rows)) { record("wrong-table-size"); return; }
    auto table = full::menuRows;
    if (!full::french()) { record("wrong-language"); return; }
    if (!readMenu(table)) { record("bad-menu-file"); return; }
    measure("export-rows", rows + extraRows);
    measure("literal-rules", totals[Literal]);
    if (!full::verifyRules()) { record("literal-rule-error"); return; }
    auto setter = api.method(api.type(menu), "set_Item", 2);
    auto refresh = api.method(api.type(texts), "RefreshText", 0);
    if (!setter || !refresh) { record("missing-menu-method"); return; }
    unsigned changes = 0, mismatches = 0;
    for (unsigned i = 0; i < rows; ++i) {
        void* key = api.string(table[i].key);
        void* original = api.string(table[i].original);
        if (!key || !original) { measure("allocation-error", i); return; }
        if (!matches(menu, lookup, key, original, mismatches < 8)) {
            if (mismatches < 32) measure("original-mismatch", i);
            ++mismatches;
        }
    }
    measure("mismatch-count", mismatches);
    if (mismatches) return;
    if (!record("menu-preflight-ok")) return;
    (void)installFont;
    if (!installStaticFont()) { record("static-font-failed"); return; }
    if (!installFamily()) { record("ui-family-failed"); return; }
    void* exception = nullptr;
    for (unsigned i = 0; i < rows; ++i) {
        if (same(table[i].original, table[i].target)) continue;
        void* args[] = {api.string(table[i].key), api.string(table[i].target)};
        if (!args[0] || !args[1]) { measure("allocation-error", i); return; }
        ++changes;
        api.invoke(setter, menu, args, &exception);
        if (exception) { measure("menu-set-error", i); return; }
    }
    full::Items items;
    if (!full::tables(texts, items, true)) { record("text-write-error"); return; }
    api.invoke(refresh, texts, nullptr, &exception);
    if (exception) { record("menu-refresh-error"); return; }
    void* current = nullptr;
    api.read(texts, menuField, &current);
    if (current != menu || entries(current) != before) { record("dictionary-changed"); return; }
    for (unsigned i = 0; i < rows; ++i) {
        void* key = api.string(table[i].key);
        void* target = api.string(table[i].target);
        if (!key || !target || !matches(current, lookup, key, target)) { measure("menu-read-error", i); return; }
    }
    measure("menu-changed", changes);
    measure("menu-verified", rows);
    if (!full::copies(items, texts, true)) { record("initial-copies-error"); return; }
    if (!full::scene(lastScene)) { record("scene-error"); return; }
    measure("text-scene", lastScene);
    nextCheck = full::verifyAt = GetTickCount64() + 2000;
    followText = true;
    record("text-ready");
}
static bool sample() {
    if (GetCurrentThreadId() != owner || !api.current()) { record("wrong-thread"); return true; }
    void *settings = nullptr, *texts = nullptr;
    api.readStatic(settingsField, &settings);
    api.readStatic(textField, &texts);
    void *menu = nullptr, *books = nullptr, *tasks = nullptr;
    unsigned char ready = 0;
    if (texts) {
        api.read(texts, menuField, &menu);
        api.read(texts, bookField, &books);
        api.read(texts, taskField, &tasks);
        api.read(texts, readyField, &ready);
    }
    int count = entries(menu);
    U32 state = (settings ? 1u : 0u) | (texts ? 2u : 0u) | (menu ? 4u : 0u)
              | (ready ? 8u : 0u) | (count > 0 ? 16u : 0u);
    if (state != seen) {
        if (seen != ~0u) measure("prior-sample-ms", previous);
        seen = state;
        measure("state", state);
    }
    previous = static_cast<U32>(GetTickCount64() - began);
    if (count == -2) { record("bad-count"); return true; }
    if (!settings || count <= 0) return false;
    if (!ready) return false;
    measure("menu-count", count);
    int b = entries(books), t = entries(tasks);
    if (b >= 0) measure("book-count", b);
    else if (!books) record("books-null");
    else record("books-unknown");
    if (t >= 0) measure("task-count", t);
    else if (!tasks) record("tasks-null");
    else record("tasks-unknown");
    bool uk = false;
    if (count != int(rows) || !preference(uk, false) || !readMenu(selection.table) ||
        !full::verifyRules() || !installStaticFont() || !installFamily() ||
        !setupSelector(settings, false)) {
        record("selector-init-error");
        return true;
    }
    if (uk && (!selectWorld(texts, true) || !worldTick(texts, false))) {
        if (!recoverActiveChoice()) selection.blocked = true;
        record("selector-init-error");
        OutputDebugStringW(L"DelusionUA: saved choice failed. Check installation.");
        if (selection.blocked) return true;
        uk = false;
    }
    selectorLive = true;
    measure("choice-loaded", uk);
    return true;
    auto lookup = api.method(api.type(menu), "TryGetValue", 2);
    void* key = api.string("START_GAME");
    if (!lookup || !key) { record("no-lookup"); return true; }
    void *value = nullptr, *exception = nullptr;
    void* args[] = {key, &value};
    void* result = api.invoke(lookup, menu, args, &exception);
    if (exception || !result) record("lookup-error");
    else if (!value) record("key-absent");
    else if (startLabel(value)) {
        if (!record("match-Start-Game")) return true;
        replaceMenu(texts, menu, lookup, count);
    }
    else record("different-label");
    return true;
}
static void cancelTimer() {
    U64 id = timer;
    timer = 0;
    if (id && !api.stop(nullptr, id)) record("cancel-failed");
}
static void tick(void*, U32, U64 id, U32) {
    if (!timer || timer != id || busy) return;
    busy = true;
    if (selectorLive) {
        bool attached = GetCurrentThreadId() == owner && api.current();
        if (!attached) {
            if (selection.enabled) recoveryPending = true;
            busy = false;
            return;
        }
        bool ok = recoveryPending ? recoverActiveChoice() : pollSelector();
        if (!ok && selection.enabled && !selection.blocked) ok = recoverActiveChoice();
        if (!ok) {
            cancelTimer();
            record("selector-error");
        }
        busy = false;
        return;
    }
    if (followText) {
        if (GetCurrentThreadId() != owner || !api.current() || !full::poll()) {
            cancelTimer();
            record("text-watch-error");
        }
        busy = false;
        return;
    }
    if (GetTickCount64() - began >= 30000) { cancelTimer(); record("timeout"); }
    else if (sample()) {
        if (!selectorLive)
        if (!followText)
            cancelTimer();
        record("finished");
    }
    busy = false;
}
static void startSelector(decltype(&tick) callback) {
    timer = api.start(nullptr, 0, 100, callback);
    if (!timer) { record("no-timer"); return; }
    record("timer-start");
    callback(nullptr, 0, timer, 0);
}
static void observeLive(void* module, Class* settings, Class* texts) {
    if (!settings || !texts || timer) return;
    void* user = GetModuleHandleW(L"user32.dll");
    if (!user) { record("no-user32"); return; }
    api.current = reinterpret_cast<decltype(api.current)>(GetProcAddress(module, "il2cpp_thread_current")); if (!api.current) { record("missing-export"); return; }
    api.parent = reinterpret_cast<decltype(api.parent)>(GetProcAddress(module, "il2cpp_class_get_parent")); if (!api.parent) { record("missing-export"); return; }
    api.field = reinterpret_cast<decltype(api.field)>(GetProcAddress(module, "il2cpp_class_get_field_from_name")); if (!api.field) { record("missing-export"); return; }
    api.readStatic = reinterpret_cast<decltype(api.readStatic)>(GetProcAddress(module, "il2cpp_field_static_get_value")); if (!api.readStatic) { record("missing-export"); return; }
    api.read = reinterpret_cast<decltype(api.read)>(GetProcAddress(module, "il2cpp_field_get_value")); if (!api.read) { record("missing-export"); return; }
    api.type = reinterpret_cast<decltype(api.type)>(GetProcAddress(module, "il2cpp_object_get_class")); if (!api.type) { record("missing-export"); return; }
    api.method = reinterpret_cast<decltype(api.method)>(GetProcAddress(module, "il2cpp_class_get_method_from_name")); if (!api.method) { record("missing-export"); return; }
    api.invoke = reinterpret_cast<decltype(api.invoke)>(GetProcAddress(module, "il2cpp_runtime_invoke")); if (!api.invoke) { record("missing-export"); return; }
    api.string = reinterpret_cast<decltype(api.string)>(GetProcAddress(module, "il2cpp_string_new")); if (!api.string) { record("missing-export"); return; }
    api.length = reinterpret_cast<decltype(api.length)>(GetProcAddress(module, "il2cpp_string_length")); if (!api.length) { record("missing-export"); return; }
    api.chars = reinterpret_cast<decltype(api.chars)>(GetProcAddress(module, "il2cpp_string_chars")); if (!api.chars) { record("missing-export"); return; }
    api.start = reinterpret_cast<decltype(api.start)>(GetProcAddress(user, "SetTimer")); if (!api.start) { record("missing-export"); return; }
    api.stop = reinterpret_cast<decltype(api.stop)>(GetProcAddress(user, "KillTimer")); if (!api.stop) { record("missing-export"); return; }
    if (!fonts.resources || !fonts.object || !fonts.font || !fonts.tmp || !fonts.population) {
        record("missing-font-type"); return;
    }
    fonts.classType = reinterpret_cast<decltype(fonts.classType)>(GetProcAddress(module, "il2cpp_class_get_type")); if (!fonts.classType) { record("missing-font-api"); return; }
    fonts.typeObject = reinterpret_cast<decltype(fonts.typeObject)>(GetProcAddress(module, "il2cpp_type_get_object")); if (!fonts.typeObject) { record("missing-font-api"); return; }
    fonts.length = reinterpret_cast<decltype(fonts.length)>(GetProcAddress(module, "il2cpp_array_length")); if (!fonts.length) { record("missing-font-api"); return; }
    fonts.unbox = reinterpret_cast<decltype(fonts.unbox)>(GetProcAddress(module, "il2cpp_object_unbox")); if (!fonts.unbox) { record("missing-font-api"); return; }
    fonts.returnType = reinterpret_cast<decltype(fonts.returnType)>(GetProcAddress(module, "il2cpp_method_get_return_type")); if (!fonts.returnType) { record("missing-font-api"); return; }
    fonts.classOf = reinterpret_cast<decltype(fonts.classOf)>(GetProcAddress(module, "il2cpp_class_from_type")); if (!fonts.classOf) { record("missing-font-api"); return; }
    fonts.allocate = reinterpret_cast<decltype(fonts.allocate)>(GetProcAddress(module, "il2cpp_object_new")); if (!fonts.allocate) { record("missing-font-api"); return; }
    utf16 = reinterpret_cast<decltype(utf16)>(GetProcAddress(module, "il2cpp_" "string_new_utf16")); if (!utf16) { record("missing-static-api"); return; }
    atlas.methods = reinterpret_cast<decltype(atlas.methods)>(GetProcAddress(module, "il2cpp_" "class_get_methods")); if (!atlas.methods) { record("missing-static-api"); return; }
    atlas.name = reinterpret_cast<decltype(atlas.name)>(GetProcAddress(module, "il2cpp_" "method_get_name")); if (!atlas.name) { record("missing-static-api"); return; }
    atlas.arity = reinterpret_cast<decltype(atlas.arity)>(GetProcAddress(module, "il2cpp_" "method_get_param_count")); if (!atlas.arity) { record("missing-static-api"); return; }
    atlas.param = reinterpret_cast<decltype(atlas.param)>(GetProcAddress(module, "il2cpp_" "method_get_param")); if (!atlas.param) { record("missing-static-api"); return; }
    atlas.className = reinterpret_cast<decltype(atlas.className)>(GetProcAddress(module, "il2cpp_" "class_get_name")); if (!atlas.className) { record("missing-static-api"); return; }
    atlas.array = reinterpret_cast<decltype(atlas.array)>(GetProcAddress(module, "il2cpp_" "array_new")); if (!atlas.array) { record("missing-static-api"); return; }
    atlas.assign = reinterpret_cast<decltype(atlas.assign)>(GetProcAddress(module, "il2cpp_" "field_set_value_object")); if (!atlas.assign) { record("missing-static-api"); return; }
    setInteger = reinterpret_cast<decltype(setInteger)>(GetProcAddress(module, "il2cpp_" "field_set_value")); if (!setInteger) { record("missing-static-api"); return; }
    assignObject = atlas.assign;
    uiText = family.text;
    if (!uiText || !toggleType) { record("missing-selector-api"); return; }
    auto resolve = reinterpret_cast<void*(*)(const char*)>(GetProcAddress(module, "il2cpp_resolve_icall"));
    if (!resolve) { record("ui-resolve"); return; }
    family.installed = reinterpret_cast<decltype(family.installed)>(resolve("UnityEngine.Font::GetOSInstalledFontNames"));
    family.get = reinterpret_cast<decltype(family.get)>(resolve("UnityEngine.Font::get_fontNames"));
    family.set = reinterpret_cast<decltype(family.set)>(resolve("UnityEngine.Font::set_fontNames"));
    Class *sp = api.parent(settings), *tp = api.parent(texts);
    settingsField = sp ? api.field(sp, "instance") : nullptr;
    textField = tp ? api.field(tp, "instance") : nullptr;
    menuField = api.field(texts, "menuTextData");
    bookField = api.field(texts, "bookTextData");
    taskField = api.field(texts, "taskTextData");
    readyField = api.field(texts, "isReady");
    if (!settingsField || !textField || !menuField || !bookField || !taskField || !readyField) {
        record("missing-field"); return;
    }
    owner = GetCurrentThreadId();
    began = GetTickCount64();
    seen = ~0u;
    startSelector(tick);
}
static void inspectClasses() {
    void* module = GetModuleHandleW(L"GameAssembly.dll");
    if (!module) { record("no-module"); return; }
    auto domain = reinterpret_cast<Domain*(*)()>(GetProcAddress(module, "il2cpp_domain_get"));
    auto current = reinterpret_cast<Thread*(*)()>(GetProcAddress(module, "il2cpp_thread_current"));
    auto assemblies = reinterpret_cast<const Assembly**(*)(const Domain*, U64*)>(
        GetProcAddress(module, "il2cpp_domain_get_assemblies"));
    auto image = reinterpret_cast<const Image*(*)(const Assembly*)>(
        GetProcAddress(module, "il2cpp_assembly_get_image"));
    auto name = reinterpret_cast<const char*(*)(const Image*)>(GetProcAddress(module, "il2cpp_image_get_name"));
    auto find = reinterpret_cast<Class*(*)(const Image*, const char*, const char*)>(
        GetProcAddress(module, "il2cpp_class_from_name"));
    if (!domain || !current || !assemblies || !image || !name || !find) { record("no-export"); return; }
    const Domain* d = domain();
    if (!d) { record("no-domain"); return; }
    if (!current()) { record("no-thread"); return; }
    U64 count = 0;
    auto list = assemblies(d, &count);
    if (!list || !count || count > 4096) { record("bad-assemblies"); return; }
    for (U64 i = 0; i < count; ++i) {
        auto img = list[i] ? image(list[i]) : nullptr;
        if (!img) continue;
        if (same(name(img), "UnityEngine.CoreModule.dll")) {
            fonts.resources = find(img, "UnityEngine", "Resources");
            fonts.object = find(img, "UnityEngine", "Object");
            atlas.texture = find(img, "UnityEngine", "Texture2D");
            atlas.format = find(img, "UnityEngine", "TextureFormat");
            atlas.material = find(img, "UnityEngine", "Material");
            atlas.script = find(img, "UnityEngine", "ScriptableObject");
            sceneType = find(img, "UnityEngine.SceneManagement", "SceneManager");
        } else if (same(name(img), "UnityEngine.TextCoreFontEngineModule.dll")) {
            atlas.engine = find(img, "UnityEngine.TextCore.LowLevel", "FontEngine");
            atlas.render = find(img, "UnityEngine.TextCore.LowLevel", "GlyphRenderMode");
            atlas.packing = find(img, "UnityEngine.TextCore.LowLevel", "GlyphPackingMode");
        } else if (same(name(img), "UnityEngine.TextRenderingModule.dll")) {
            fonts.font = find(img, "UnityEngine", "Font");
        } else if (same(name(img), "UnityEngine.UI.dll")) {
            family.text = find(img, "UnityEngine.UI", "Text");
            toggleType = find(img, "UnityEngine.UI", "Toggle");
            family.tracker = find(img, "UnityEngine.UI", "FontUpdateTracker");
        } else if (same(name(img), "Unity.TextMeshPro.dll")) {
            fonts.tmp = find(img, "TMPro", "TMP_FontAsset");
            atlas.character = find(img, "TMPro", "TMP_Character");
            atlas.label = find(img, "TMPro", "TextMeshProUGUI");
            tmpTextType = find(img, "TMPro", "TMP_Text");
            fonts.population = find(img, "TMPro", "AtlasPopulationMode");
        }
    }
    for (U64 i = 0; i < count; ++i) {
        const Image* img = list[i] ? image(list[i]) : nullptr;
        if (!img || !same(name(img), "Assembly-CSharp.dll")) continue;
        if (!record("Assembly-CSharp")) return;
        if (find(img, "", "DelusionLanguage")) record("DelusionLanguage");
        else record("missing-language");
        if (find(img, "", "DelusionSettings")) record("DelusionSettings");
        else record("missing-settings");
        if (find(img, "", "DelusionTextFiles")) record("DelusionTextFiles");
        else record("missing-text");
        itemType = find(img, "", "DelusionItemDatabase");
        inventoryType = find(img, "", "DelusionInventory");
        questType = find(img, "", "DelusionTasks");
        shopTypes[0] = find(img, "", "ShopSpeaker");
        shopTypes[1] = find(img, "", "ShopUse");
        shopTypes[2] = find(img, "", "ItemChest");
        observeLive(module, find(img, "", "DelusionSettings"), find(img, "", "DelusionTextFiles"));
        return;
    }
    record("no-game-image");
}
extern "C" __declspec(dllexport) void UnityPluginLoad(IUnityInterfaces* interfaces) {
    if (!interfaces) { record("null-interface"); return; }
    if (!supportedPlayer()) {
        OutputDebugStringW(L"DelusionUA: unsupported or unreadable game build. Plugin disabled.");
        return;
    }
    if (!record("load")) return;
    inspectClasses();
}
extern "C" __declspec(dllexport) void UnityPluginUnload() {
    cancelTimer();
    record("unload");
}
