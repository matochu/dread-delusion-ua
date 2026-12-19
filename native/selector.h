// The «Українська» checkbox in the game's options: a copy of the VSync
// checkbox, placed in the bottom right.
#pragma once

#include "interface_text.h"

static bool selectorLive;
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
    // The game's own language row stays hidden. CameraMotion is the last row of the options.
    auto row = componentField(settings, "languageParent");
    auto parent = property(row, "get_transform");
    auto grid = property(parent, "get_parent");
    parent = child(grid, "CameraMotion");
    auto source = child(child(grid, "Brightness"), "Vsynch");
    auto model = componentField(settings, "vSynchToggle");
    bool shown = true, off = false;
    if (!parent) return fail("no-motion-row");
    if (!source || !model || component(source, toggleType) != model)
        return fail("no-vsync-container");
    // Copy only while the options are closed. The copy must get its own click
    // event before it can receive input, or it would switch VSync.
    if (!readFlag(property(parent, "get_gameObject"), "get_activeInHierarchy", shown) ||
        shown || child(parent, "DelusionUA")) return fail("motion-row-busy");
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
    if (!destroy) return fail("no-clone-cleanup");
    void* args[] = {source, parent, &off};
    auto slot = fontCall(api.method(fonts.object, "Internal_CloneSingleWithParent", 3), nullptr, args);
    if (!slot || slot == source) return fail("slot-clone-error");
    struct PendingSlot { // Removes the copy if a later step fails.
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
        child(parent, "DelusionUA") != slot) return fail("slot-clone-error");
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
        return fail("slot-label-error");
    if (property(slot, "get_parent") != parent || componentField(model, "onValueChanged") != old)
        return fail("slot-binding-error");
    pending.slot = nullptr;
    selection.makeString = utf16;
    return record("selector-ready");
}

static bool failed;

// Returns to the original language after an error, saves that choice and tells
// the player. If any part fails, the selector stops until a restart.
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

// Runs on every timer tick: keeps the text current and reacts to the checkbox.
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
    // A hidden checkbox cannot have been clicked. When the options open, show the
    // plugin's state first and only then compare it with the player's input.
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
