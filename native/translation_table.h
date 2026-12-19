// Reads the translation table next to the plugin. Its four columns are the
// table, the key, a service field and the Ukrainian text. The row counts are
// fixed, so a damaged or foreign file is refused as a whole.
#pragma once

#include "font_ui.h"

struct MenuRow { char *key, *original, *target; };
constexpr unsigned rows = 949, cellLimit = 4096; // GEN, the interface text, comes first.
static char input[5 * 1024 * 1024];

enum Group { Dialogue, Item, Task, Book, Literal, Groups };
// `part` follows the bar in a key such as sword|2, `index` is its number.
struct Line { Group group; char *tag, *key, *part, *source, *target; int index; };
constexpr U32 totals[Groups] = {10285, 648, 390, 58, 23};
constexpr U32 extraRows = 12353 - rows;
static Line lines[extraRows];
static Line* literals[23];
static bool literalSeen[23];
static Class *itemType, *inventoryType, *questType, *sceneType, *tmpTextType, *shopTypes[3];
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
            } else if (g == Item || !same(line.key, line.part)) { // quest|quest is the quest's title.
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
