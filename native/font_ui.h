// Ukrainian letters for the older Unity UI labels: registers AlagardUA.ttf with
// Unity and adds it as a fallback family of the game's font. Then builds the
// TextMeshPro asset of font_atlas.h.
#pragma once

#include "font_atlas.h"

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

// Loads a face and reads its glyph number for every needed character.
static bool faceIndices(void* source, const char* type, U32* ids) {
    auto load = overload(atlas.engine, "LoadFontFace", 3, 0, type, "Int32", "Int32");
    auto index = api.method(atlas.engine, "GetGlyphIndex", 1);
    if (!source || !load || !index) return false;
    int point = 72, zero = 0;
    void* args[] = {source, &point, &zero};
    auto result = fontCall(load, nullptr, args);
    // After a failed load the engine keeps the previous face.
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

// The size settings of a label. They must stay the same after the font change.
static bool readFit(void* label, void* font, int* values) {
    if (!label || fontCall(api.method(family.text, "get_font", 0), label) != font) return false;
    values[0] = uiNumber(font, "get_dynamic", true);
    values[1] = uiNumber(label, "get_resizeTextForBestFit", true);
    values[2] = uiNumber(label, "get_resizeTextMinSize");
    values[3] = uiNumber(label, "get_resizeTextMaxSize");
    values[4] = uiNumber(label, "get_fontSize");
    return values[0] == 1 && values[1] >= 0 && values[2] >= 0 && values[3] >= 0 && values[4] > 0;
}

// Unity's native string, as the font scan of this player build reads it.
struct FontPathView {
    const char* data;
    U64 reserved, length, capacity;
    U32 storage, label;
};
static_assert(sizeof(FontPathView) == 40);

// Build 25907859 only. Unity has no public call to add one font file, so this
// calls the function its own scan of the font folders uses for each file. The
// address, the memory page and the first bytes are checked before the call.
static bool indexFile(void* path) {
    auto player = static_cast<unsigned char*>(GetModuleHandleW(L"UnityPlayer.dll"));
    if (!player || reinterpret_cast<unsigned char*>(GetProcAddress(player, "UnityMain")) != player + 0x80a3c0)
        return false;
    constexpr unsigned char entry[] = {0x48,0x8b,0xc4,0x55,0x48,0x8d,0xa8,0x18,0xff,0xff,0xff,
                                       0x48,0x81,0xec,0xe0,0x01,0,0,0x48,0x89,0x58,0x08};
    auto visit = player + 0xcc8420;
    struct Region { // MEMORY_BASIC_INFORMATION
        void *base, *allocation;
        U32 initial, partition;
        U64 size;
        U32 state, protection, type, padding;
    } region;
    static_assert(sizeof(Region) == 48);
    // Committed, executable memory of the player image, not a guard page.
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
        return fail("ui-bindings");
    auto font = namedFont(fonts.font, "alagard_by_pix3m-d6awiwp");
    auto label = namedFont(family.text, "Text_Start");
    int before[5], after[5];
    if (!font || !readFit(label, font, before)) return fail("ui-baseline");
    measure("ui-best-fit", before[1]);
    measure("ui-min", before[2]);
    measure("ui-max", before[3]);
    measure("ui-nominal", before[4]);
    auto path = fontPath();
    if (!path) return false;
    constexpr int count = sizeof(bridgeChars)/sizeof(*bridgeChars) - 1;
    U32 ref[count], ids[count];
    if (!faceIndices(path, "String", ref) || !sameFace(ref, ref, count))
        return fail("ui-reference");
    measure("ui-reference-count", count);
    if (!faceIndices(font, "Font", ids)) return fail("ui-control");
    measure("ui-stock-match", sameFace(ids, ref, count));
    if (sameFace(ids, ref, count)) return fail("ui-stock-unexpected");
    auto original = family.get(font);
    auto old = family.installed();
    if (!original || fonts.length(original) != 1 || !old || !fonts.length(old) ||
        fonts.length(old) > 4096 || lookupFamily(old)) return fail("ui-index-baseline");
    measure("ui-index-before", fonts.length(old));
    if (!indexFile(path)) return fail("ui-index-player");
    auto now = family.installed();
    if (!now) return fail("ui-index-missing");
    measure("ui-index-after", fonts.length(now));
    if (fonts.length(now) != fonts.length(old)+1) return fail("ui-index-count");
    auto name = lookupFamily(now);
    if (!name) return fail("ui-index-name");
    record("ui-index-match");
    auto names = atlas.array(api.type(name), 2);
    if (!names) return fail("ui-array");
    for (U32 i = 0; i < 2; ++i) {
        void* slot[] = {i ? name : uiAt(original, 0), &i};
        if (!slot[0] || !execute(api.method(api.type(names), "SetValueImpl", 2), names, slot))
            return fail("ui-array-item");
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
        return fail("ui-fit-changed");
    }
    return record("ui-settings-preserved");
}

static bool installStaticFont() {
    if (!atlas.engine || !atlas.texture || !atlas.format || !atlas.material || !atlas.script ||
        !atlas.character || !atlas.packing || !atlas.render || !atlas.label) return fail("atlas-types");
    auto base = namedFont(fonts.tmp, "Alagard_TMP");
    if (!base) return fail("atlas-original");
    auto path = fontPath();
    if (!path) return false;
    auto engine = atlas.engine;
    auto init = fontCall(api.method(engine, "InitializeFontEngine", 0), nullptr);
    auto status = init ? static_cast<int*>(fonts.unbox(init)) : nullptr;
    if (!status || *status) return fail("atlas-init");
    int point = 72, zero = 0, width = 1024, padding = 5, mode = -1, alpha = -1, population = -1;
    void* load[] = {path, &point, &zero};
    // The path and the family name overloads both begin with String.
    auto method = overload(engine, "LoadFontFace", 3, 0, "String", "Int32", "Int32");
    if (!method) return fail("atlas-face-signature");
    void* exception = nullptr;
    auto result = api.invoke(method, nullptr, load, &exception);
    if (exception) return fail("atlas-face-exception");
    status = result ? static_cast<int*>(fonts.unbox(result)) : nullptr;
    if (!status) return fail("atlas-face-call");
    measure("atlas-face-status", *status);
    if (*status) return false;
    auto face = fontCall(api.method(engine, "GetFaceInfo", 0), nullptr);
    if (!face || !constant(atlas.render, "SDFAA", mode) ||
        !constant(atlas.format, "Alpha8", alpha) ||
        !constant(fonts.population, "Static", population) || population != 0)
        return fail("atlas-settings");
    void* tex = fonts.allocate(atlas.texture);
    bool off = false;
    void* setup[] = {&width, &width, &alpha, &off};
    void* reset[] = {tex};
    if (!tex || !execute(overload(atlas.texture, ".ctor", 4, 3, "Boolean"), tex, setup) ||
        !execute(api.method(engine, "ResetAtlasTexture", 1), nullptr, reset)) return fail("atlas-texture");
    auto type = fonts.classType(fonts.tmp);
    void* args[] = {type ? fonts.typeObject(type) : nullptr};
    if (!args[0]) return fail("atlas-asset-type");
    auto asset = fontCall(api.method(atlas.script, "CreateInstance", 1), nullptr, args);
    auto glyphs = newTable("get_glyphTable");
    auto chars = newTable("get_characterTable");
    if (!asset || api.type(asset) != fonts.tmp || !glyphs || !chars ||
        !put(asset, "set_name", api.string("AlagardUA_TMP"))) return fail("atlas-asset");
    if (!buildGlyphs(asset, tex, glyphs, chars, padding, mode)) return false;
    void* apply[] = {&off, &off};
    auto textures = atlas.array(atlas.texture, 1);
    void* slot[] = {tex, &zero};
    if (!execute(api.method(atlas.texture, "Apply", 2), tex, apply) || !textures ||
        !execute(api.method(api.type(textures), "SetValueImpl", 2), textures, slot))
        return fail("atlas-upload");
    if (!put(asset, "set_version", api.string("1.1.0")) || !put(asset, "set_faceInfo", fonts.unbox(face)) ||
        !put(asset, "set_atlasWidth", &width) || !put(asset, "set_atlasHeight", &width) ||
        !put(asset, "set_atlasPadding", &padding) || !put(asset, "set_atlasRenderMode", &mode) ||
        !put(asset, "set_atlasPopulationMode", &population) || !put(asset, "set_atlasTextures", textures) ||
        !put(asset, "set_glyphTable", glyphs) || !put(asset, "set_characterTable", chars))
        return fail("atlas-properties");
    if (!copyMaterial(base, asset, tex)) return fail("atlas-material");
    if (!execute(api.method(fonts.tmp, "ReadFontAssetDefinition", 0), asset))
        return fail("atlas-definition");
    auto has = api.method(fonts.tmp, "HasCharacter", 3);
    if (!has || !coversUkrainian(asset, has, false, false)) return fail("atlas-direct");
    if (!linkAtlas(base, asset, has)) return fail("atlas-fallback");
    return record("atlas-verified");
}
