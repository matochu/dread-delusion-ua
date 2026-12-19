// Ukrainian for Dread Delusion: a native Unity plugin for Windows x64, also run
// by Proton on Steam Deck. No C runtime, no own thread, no change of game files.
//
// Unity loads the plugin. It checks the game build, finds the managed classes
// and starts a timer on Unity's main thread. The timer waits for the game's
// text, installs the font and the checkbox, and then follows the player's choice.
//
// The headers form one program, each builds on the previous one:
//   windows_api.h        Windows functions
//   game_build.h         the supported game build
//   events.h             names of steps and failures
//   il2cpp.h             access to managed objects
//   font_common.h        font lookups, characters, path
//   font_atlas.h         letters for TextMeshPro
//   font_ui.h            letters for Unity UI
//   translation_table.h  the translation file
//   interface_text.h     interface texts and the saved choice
//   selector.h           the checkbox in the options
//   world_text.h         dialogue, items, quests, books, labels
//   language_slot.h      language number 4

#include "game_build.h"
#include "language_slot.h"

struct IUnityInterfaces;

// One look at the game before the checkbox exists. Returns true when done,
// after success or a final failure, and false to look again.
static bool prepare() {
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
        !world::verifyRules() || !installStaticFont() || !installFamily() ||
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
    if (GetTickCount64() - began >= 30000) { cancelTimer(); record("timeout"); }
    else if (prepare()) {
        if (!selectorLive) cancelTimer();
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

// Finds an exported function or ends start() with an event.
#define BIND(target, library, name, error) \
    target = reinterpret_cast<decltype(target)>(GetProcAddress(library, name)); \
    if (!target) { record(error); return; }

static void start(void* module, Class* settings, Class* texts) {
    if (!settings || !texts || timer) return;
    void* user = GetModuleHandleW(L"user32.dll");
    if (!user) { record("no-user32"); return; }
    BIND(api.current, module, "il2cpp_thread_current", "missing-export")
    BIND(api.parent, module, "il2cpp_class_get_parent", "missing-export")
    BIND(api.field, module, "il2cpp_class_get_field_from_name", "missing-export")
    BIND(api.readStatic, module, "il2cpp_field_static_get_value", "missing-export")
    BIND(api.read, module, "il2cpp_field_get_value", "missing-export")
    BIND(api.type, module, "il2cpp_object_get_class", "missing-export")
    BIND(api.method, module, "il2cpp_class_get_method_from_name", "missing-export")
    BIND(api.invoke, module, "il2cpp_runtime_invoke", "missing-export")
    BIND(api.string, module, "il2cpp_string_new", "missing-export")
    BIND(api.length, module, "il2cpp_string_length", "missing-export")
    BIND(api.chars, module, "il2cpp_string_chars", "missing-export")
    BIND(api.start, user, "SetTimer", "missing-export")
    BIND(api.stop, user, "KillTimer", "missing-export")
    if (!fonts.resources || !fonts.object || !fonts.font || !fonts.tmp || !fonts.population) {
        record("missing-font-type"); return;
    }
    BIND(fonts.classType, module, "il2cpp_class_get_type", "missing-font-api")
    BIND(fonts.typeObject, module, "il2cpp_type_get_object", "missing-font-api")
    BIND(fonts.length, module, "il2cpp_array_length", "missing-font-api")
    BIND(fonts.unbox, module, "il2cpp_object_unbox", "missing-font-api")
    BIND(fonts.returnType, module, "il2cpp_method_get_return_type", "missing-font-api")
    BIND(fonts.classOf, module, "il2cpp_class_from_type", "missing-font-api")
    BIND(fonts.allocate, module, "il2cpp_object_new", "missing-font-api")
    BIND(utf16, module, "il2cpp_string_new_utf16", "missing-static-api")
    BIND(atlas.methods, module, "il2cpp_class_get_methods", "missing-static-api")
    BIND(atlas.name, module, "il2cpp_method_get_name", "missing-static-api")
    BIND(atlas.arity, module, "il2cpp_method_get_param_count", "missing-static-api")
    BIND(atlas.param, module, "il2cpp_method_get_param", "missing-static-api")
    BIND(atlas.className, module, "il2cpp_class_get_name", "missing-static-api")
    BIND(atlas.array, module, "il2cpp_array_new", "missing-static-api")
    BIND(atlas.assign, module, "il2cpp_field_set_value_object", "missing-static-api")
    BIND(setInteger, module, "il2cpp_field_set_value", "missing-static-api")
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
#undef BIND

// Finds the classes of Unity and the game, then starts the timer.
static void findClasses() {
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
        start(module, find(img, "", "DelusionSettings"), find(img, "", "DelusionTextFiles"));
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
    findClasses();
}

extern "C" __declspec(dllexport) void UnityPluginUnload() {
    cancelTimer();
    record("unload");
}
