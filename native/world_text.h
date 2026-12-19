// Dialogue, items, quests, books and the labels typed into the interface.
// Ukrainian lives in language number 4, which the game does not use itself.
#pragma once

#include "selector.h"

namespace world {

static auto& menuRows = selection.table;
static constexpr int targetIndex = 4;
static constexpr auto targetTag = "4";
static bool checkOriginals(void*, bool);

static void* read(void* obj, const char* field) {
    auto member = obj ? api.field(api.type(obj), field) : nullptr;
    void* out = nullptr;
    if (member) api.read(obj, member, &out);
    return out;
}

// The instance of a MonoSingleton class, without creating one.
static void* singleton(Class* cls) {
    auto base = cls ? api.parent(cls) : nullptr;
    auto field = base ? api.field(base, "instance") : nullptr;
    void* out = nullptr;
    if (field) api.readStatic(field, &out);
    return out;
}

static bool ukrainianActive() {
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

// In the functions below `write` changes the text, otherwise it is only checked.
static bool fieldText(void* obj, const char* key, void* value, bool write) {
    auto f = obj ? api.field(api.type(obj), key) : nullptr;
    if (!value || !f) return false;
    if (write && !equal(read(obj, key), value)) atlas.assign(obj, f, value);
    return equal(read(obj, key), value);
}

// Lets the game turn its markup into TextMeshPro tags.
static void* convert(void* texts, const char* raw) {
    void* args[] = {api.string(raw)};
    return fontCall(api.method(api.type(texts), "GenerateTMPTags", 1), texts, args);
}

// <table><key><language>, the form of the game's dialogue keys.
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
    if (!write) { // Also ask the game for the line, as a conversation does.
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

// A quest title or stage. `master` is the game's quest table, where the stage must exist.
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
        int en = 0, uk = targetIndex;
        auto nameLoc = read(db, "itemNameLocalizations");
        auto descLoc = read(db, "itemDescriptionLocalizations");
        names = get(nameLoc, &uk);
        descs = get(descLoc, &uk);
        englishNames = get(nameLoc, &en);
        englishDescs = get(descLoc, &en);
        database = read(read(db, "database"), "itemDatabaseDictionary");
        return names && descs && englishNames && englishDescs && names != englishNames &&
               descs != englishDescs && database;
    }

    // An item has seven qualities, each with a name (odd index) and a description (even index).
    bool cell(const Line& line, bool write) {
        bool title = line.index % 2;
        U32 slot = (line.index-1)/2;
        auto key = api.string(line.key);
        auto en = get(title ? englishNames : englishDescs, key);
        auto uk = get(title ? names : descs, key);
        if (!uk || !en || uk == en || fonts.length(uk) <= slot || fonts.length(en) <= slot) return false;
        auto val = api.string(line.target);
        if (!title) {
            void* args[] = {val};
            val = fontCall(api.method(api.type(db), "BuildItemDescription", 1), db, args);
        }
        if (!val) return false;
        void* args[] = {val, &slot};
        if (write && !execute(api.method(api.type(uk), "SetValueImpl", 2), uk, args)) return false;
        return equal(uiAt(uk, slot), val);
    }

    // Points an existing item at the active names and descriptions.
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

// The 23 labels typed into the interface have no key in the game. The package
// holds only a hash of the English label, so no original text is distributed.
static int rule(void* current) {
    if (!current) return -1;
    auto text = api.chars(current);
    int start = 0, end = api.length(current);
    while (start < end && text[start] <= 32) ++start;
    while (end > start && text[end-1] <= 32) --end;
    U64 id = 14695981039346656037ULL; // FNV-1a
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

// Original texts of the labels changed by scanUI, to put them back later.
struct Caption {
    int id, rule, size;
    bool alive;
    unsigned short original[96];
};
static constexpr U32 captionLimit = 2048;
static Caption captions[captionLimit];
static U32 captionCount;
static bool restoring;

// Frees the places of labels that Unity has destroyed, for example with an old
// scene. Called only when the list is full. A free place has the id 0. Entries
// are not moved: the plugin has no C runtime and therefore no memcpy.
static bool freeLostCaptions() {
    for (U32 k = 0; k < captionCount; ++k) captions[k].alive = false;
    Class* types[] = {family.text, tmpTextType};
    for (auto type : types) {
        auto all = allOf(type);
        if (!all) return false;
        for (U32 j = 0; j < fonts.length(all); ++j) {
            auto obj = uiAt(all, j);
            int id = obj ? uiNumber(obj, "GetInstanceID") : 0;
            for (U32 k = 0; id && k < captionCount; ++k)
                if (captions[k].id == id) { captions[k].alive = true; break; }
        }
    }
    U32 freed = 0;
    for (U32 k = 0; k < captionCount; ++k)
        if (!captions[k].alive) { captions[k].id = 0; ++freed; }
    measure("literal-freed", freed);
    return true;
}

// The place of a known label, else a free one, else captionLimit.
static U32 captionPlace(int id) {
    U32 empty = captionCount;
    for (U32 k = 0; k < captionCount; ++k) {
        if (captions[k].id == id) return k;
        if (!captions[k].id && empty == captionCount) empty = k;
    }
    return empty;
}

static bool scanUI(bool report) {
    U32 changed = 0;
    bool swept = false;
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
                if (!id) return false;
                U32 k = captionPlace(id);
                if (k == captionLimit) {
                    if (!swept && !freeLostCaptions()) return false;
                    swept = true;
                    k = captionPlace(id);
                    // Too many live labels: this one keeps its original text,
                    // because it could not be restored later.
                    if (k == captionLimit) continue;
                }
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

static bool instances(Items& items, void* list, bool array, U32& linked, U32& skipped) {
    if (!list) return true;
    int n = array ? int(fonts.length(list)) : count(list);
    if (n < 0 || n > 8192) return false;
    for (int j = 0; j < n; ++j) {
        auto inst = array ? uiAt(list, j) : get(list, &j);
        auto item = read(inst, "item");
        auto key = read(item, "itemID");
        if (!key) continue;
        bool found = false;
        if (!contains(items.names, key, found)) return fail("item-lookup-error");
        if (!found) {
            ++skipped;
            continue;
        }
        if (!items.bind(item)) return fail("item-bind-error");
        ++linked;
    }
    return true;
}

// The game copies texts into the inventory, shops, chests and the player's
// quests when it loads them. This updates those copies.
static bool updateCopies(Items& items, void* texts, bool report) {
    auto inv = singleton(inventoryType);
    U32 held = 0, others = 0, tasks = 0, skipped = 0;
    if (!instances(items, read(read(inv, "inventoryData"), "inventoryDataList"), false, held, skipped))
        return fail("held-error");
    const char* fields[] = {"shopInventory", "shopRestock", "expensiveGoods", "cheapGoods"};
    for (int t = 0; t < 3; ++t) {
        auto all = allOf(shopTypes[t]);
        if (!all) return false;
        for (U32 j = 0; j < fonts.length(all); ++j) {
            auto obj = uiAt(all, j);
            if (t == 2) {
                if (!instances(items, read(obj, "randomItemInstances"), true, others, skipped))
                    return fail("chest-error");
            } else for (int f = 0; f < (t ? 2 : 4); ++f)
                if (!instances(items, read(obj, fields[f]), false, others, skipped))
                    return fail("shop-error");
        }
    }
    auto masters = read(texts, "taskTextData");
    auto quests = allOf(questType);
    if (!masters || !quests) return fail("quest-context-error");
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
                return fail("task-title-error");
            ++tasks;
            if (obj == src) continue;
            auto stages = read(src, "stages");
            int size = count(stages);
            if (size < 0) return fail("task-list-error");
            for (int k = 0; k < size; ++k) {
                auto stage = get(stages, &k);
                Line line{};
                line.index = stageId(stage);
                auto value = read(stage, "stageDescription");
                if (line.index >= 0 && value && !task(obj, line, value, true, false))
                    return fail("task-stage-error");
            }
        }
    }
    if (report) {
        measure("inventory-linked", held);
        measure("item-unmapped", skipped);
        measure("shop-chest-linked", others);
        measure("quest-copies", tasks);
    }
    return scanUI(report) || fail("literal-error");
}

// Writes or checks every translated row except the interface text.
static bool tables(void* texts, Items& items, bool write) {
    auto parsed = api.field(api.type(texts), "ParsedTagToText");
    void* store = nullptr;
    if (parsed) api.readStatic(parsed, &store);
    auto books = read(texts, "bookTextData"), tasks = read(texts, "taskTextData");
    if (!store || !books || !tasks || !items.init()) return fail("tables-not-ready");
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

// Every two seconds updates the copies. Three seconds after a new scene or a
// change of the inventory it also checks every text.
static bool follow() {
    auto now = GetTickCount64();
    if (now < nextCheck) return true;
    nextCheck = now + 2000;
    void* texts = nullptr;
    api.readStatic(textField, &texts);
    if (!texts || !ukrainianActive()) return fail("text-context-lost");
    int current;
    if (!scene(current)) return fail("no-active-scene");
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
        if (!menu || entries(menu) != int(rows)) return fail("text-menu-lost");
        auto lookup = api.method(api.type(menu), "TryGetValue", 2);
        if (!lookup) return false;
        for (U32 j = 0; j < rows; ++j)
            if (!matches(menu, lookup, api.string(menuRows[j].key), api.string(menuRows[j].target)))
                return fail("text-menu-reset");
        if (!tables(texts, items, false)) return fail("text-reset");
        if (!checkOriginals(texts, false)) return fail("stock-changed");
        measure("scene-verified", 12330);
    } else if (!items.init()) return false;
    if (!updateCopies(items, texts, verify)) return fail("copies-error");
    return true;
}

} // namespace world
