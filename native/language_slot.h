// Creates language number 4, switches the whole game to it and back, and
// proves that the four original languages stay as they were.
#pragma once

#include "world_text.h"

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
           world::contains(dict, key, present) && !present;
}

// Adds the item tables of language 4 and tries the language with one line of
// dialogue inside a single callback. The game's language setting is put back
// before the callback ends, so the game cannot save number 4. After a failure
// everything added here is removed.
static bool addLanguage(void* texts) {
    using namespace world;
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
        return fail("fifth-context-error");
    api.read(data, language, &original);
    if (original < 0 || original >= 4 || get(names, &original) != activeNames ||
        get(descs, &original) != activeDescs) return fail("fifth-baseline-error");
    Items temp{};
    temp.db = db;
    temp.englishNames = get(names, &en);
    temp.englishDescs = get(descs, &en);
    temp.names = newDictionary(activeNames);
    temp.descs = newDictionary(activeDescs);
    if (!temp.names || !temp.descs) return fail("fifth-create-error");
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
            !insertKey(temp.descs, key, property(b, "Clone"))) return fail("fifth-clone-error");
    }
    for (const auto& line : lines) if (line.group == Item) {
        if (!temp.cell(line, true)) return fail("fifth-cell-error");
        ++cells;
    }
    measure("fifth-item-cells", cells);
    if (!sample) return fail("no-free-dialogue-tag");
    if (cells != totals[Item]) return false;
    auto key = dialogueKey(*sample, "4");
    auto value = convert(texts, sample->target);
    if (!value || !key || !contains(store, key, used)) return false;
    auto old = used ? get(store, key) : nullptr;
    if (used && (!old || api.length(old))) return fail("fifth-tag-occupied");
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
        return fail("fifth-restore-error");
    }
    return fail("fifth-lookup-error");
}

namespace world {

static int baseLanguage; // The language the player had before Ukrainian.
static U64 baseline[5];

static void mix(U64& hash, void* str) {
    int n = str ? api.length(str) : -1;
    hash = (hash ^ U32(n)) * 1099511628211ULL;
    auto chars = str ? api.chars(str) : nullptr;
    for (int j = 0; j < n; ++j) hash = (hash ^ chars[j]) * 1099511628211ULL;
}

// Remembers a hash of every original language, or compares with it. Number 4
// is compared only while Ukrainian is off.
static bool checkOriginals(void* texts, bool capture) {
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

} // namespace world

// While the options are open the game sees its own language, so it never shows
// or saves number 4.
static bool setWorldIndex(bool visible) {
    using namespace world;
    void* settings = nullptr;
    api.readStatic(settingsField, &settings);
    auto data = read(settings, "settings");
    auto field = data ? api.field(api.type(data), "currentLanguage") : nullptr;
    int index = -1, desired = visible ? baseLanguage : targetIndex;
    if (!field || !setInteger) return false;
    api.read(data, field, &index);
    if (index != baseLanguage && index != targetIndex) return fail("unexpected-language");
    if (index != desired) {
        setInteger(data, field, &desired);
        api.read(data, field, &index);
        if (index != desired) return false;
        measure("world-index", index);
    }
    return true;
}

static bool restoreBaseIndex() { return setWorldIndex(true); }

// Runs on every timer tick while Ukrainian is on.
static bool worldTick(void* texts, bool visible) {
    using namespace world;
    if (!setWorldIndex(visible || !texts) || !texts) return false;
    if (visible) return true;
    int desired = targetIndex;
    auto db = singleton(itemType);
    if (!db) return false;
    auto a = get(read(db, "itemNameLocalizations"), &desired);
    auto b = get(read(db, "itemDescriptionLocalizations"), &desired);
    if (!a || !b) return fail("world-items-missing");
    if (read(db, "itemNameDict") != a || read(db, "itemDescriptionDict") != b) {
        if (!execute(api.method(api.type(db), "UpdateItemText", 0), db) ||
            read(db, "itemNameDict") != a || read(db, "itemDescriptionDict") != b)
            return fail("world-items-error");
        record("world-items-active");
    }
    return follow();
}

template<class Activate, class Validate, class Restore>
static bool activateWorld(Activate activate, Validate validate, Restore restore) {
    if (activate() && validate()) return true;
    if (!restore()) selection.blocked = true;
    return false;
}

// Turns Ukrainian on or off for the whole game.
static bool selectWorld(void* texts, bool uk) {
    using namespace world;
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
        if (baseLanguage < 0 || baseLanguage >= 4 || !checkOriginals(texts, true))
            return fail("stock-sample-error");
        if (!execute(parse, texts) || !checkOriginals(texts, false)) return fail("world-parse-error");
        if (!addLanguage(texts)) return fail("world-choice-error");
        if (!activateWorld([&] { return selection.select(texts, true); },
                           [&] { return tables(texts, items, true) && checkOriginals(texts, false) && scene(lastScene); },
                           [&] { return selectWorld(texts, false); }))
            return fail("world-table-error");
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
    if (!names || !descs || !parsed || selection.blocked || !checkOriginals(texts, false)) {
        selection.blocked = true;
        return fail("stock-restore-error");
    }
    items.names = read(db, "itemNameDict");
    items.descs = read(db, "itemDescriptionDict");
    auto menu = read(texts, "menuTextData");
    restoring = true;
    bool ok = items.names && items.descs && menu &&
              selection.verify(texts, menu, api.method(api.type(menu), "TryGetValue", 2), false) &&
              updateCopies(items, texts, false);
    restoring = false;
    captionCount = 0;
    if (!ok) selection.blocked = true;
    return ok ? record("stock-restored") : fail("stock-copy-error");
}
