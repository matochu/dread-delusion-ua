// Ukrainian letters for TextMeshPro labels: builds a static font asset from
// AlagardUA.ttf in memory and adds it to the fallback list of the game's font.
// No file of the game changes.
#pragma once

#include "font_common.h"

// An empty list of the type a getter of TMP_FontAsset returns.
static void* newTable(const char* getter) {
    auto m = api.method(fonts.tmp, getter, 0);
    auto t = m ? fonts.returnType(m) : nullptr;
    auto c = t ? fonts.classOf(t) : nullptr;
    auto list = c ? fonts.allocate(c) : nullptr;
    return list && execute(api.method(c, ".ctor", 0), list) ? list : nullptr;
}

static bool buildGlyphs(void* asset, void* tex, void* glyphs, void* chars, int padding, int mode) {
    auto freeRects = newTable("get_freeGlyphRects");
    auto used = newTable("get_usedGlyphRects");
    int region[] = {0, 0, 1023, 1023}, packing = -1;
    if (!freeRects || !used || !put(freeRects, "Add", region) ||
        !constant(atlas.packing, "BestShortSideFit", packing)) return fail("atlas-rects");
    auto index = api.method(atlas.engine, "GetGlyphIndex", 1);
    auto pack = api.method(atlas.engine, "TryAddGlyphToTexture", 8);
    auto ctor = api.method(atlas.character, ".ctor", 3);
    if (!index || !pack || !ctor) return fail("atlas-glyph-api");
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

// The new asset uses a copy of the original material with its own texture.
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

// Redraws the labels that use the font.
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

// Puts the asset first in a new fallback list and restores the old list on failure.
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
