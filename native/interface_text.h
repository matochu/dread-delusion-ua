// Switches the 949 interface texts (GEN) between the original and Ukrainian,
// and keeps the player's choice in a one-byte file.
#pragma once

#include "translation_table.h"

// Whether the game's dictionary holds exactly this text under the key.
static bool matches(void* menu, const void* lookup, void* key, void* expected) {
    void *actual = nullptr, *exception = nullptr;
    void* args[] = {key, &actual};
    if (!api.invoke(lookup, menu, args, &exception) || exception || !actual) return false;
    int n = api.length(expected);
    int m = api.length(actual);
    if (n == 0) return m == 0;
    auto a = api.chars(actual), b = api.chars(expected);
    if (!a || !b || n <= 0 || m < 0) return false;
    int i = 0;
    while (i < n && i < m && a[i] == b[i]) ++i;
    return i == n && i == m;
}

struct Selection {
    MenuRow table[rows];
    // The original texts as plain characters: managed strings do not survive between callbacks.
    unsigned short saved[262144];
    U32 offsets[rows+1];
    void* (*makeString)(const unsigned short*, int);
    // `blocked` means a failed restore. Nothing is changed after it until a restart.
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
        // Put back every text that may have changed.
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

// Reads or saves the choice, "0" or "1". The installer creates the file; the
// plugin never creates or cuts one.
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
