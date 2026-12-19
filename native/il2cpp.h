// Access to the managed objects of the game through the functions GameAssembly
// exports. Every call runs on Unity's main thread. Managed pointers are valid
// only inside one timer callback and are never kept between callbacks.
#pragma once

#include "events.h"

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

// Fields of DelusionSettings and DelusionTextFiles.
static void *settingsField, *textField, *menuField, *readyField, *bookField, *taskField;
static U64 timer, began;
static U32 owner, seen, previous;
static bool busy;

// The number of entries of a Dictionary, -1 for null, -2 for an unknown layout.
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
