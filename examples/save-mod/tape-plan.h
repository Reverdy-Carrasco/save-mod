// The texts of save mod's slots (version 5 and later): what the pack reads in the unit's two files of its slots,
// user/synth_slots.json and user/drum_slots.json, and what it writes into a tape's folder of its own.
//
// Nothing here touches the firmware or a file: these are functions of text alone, the same on the unit and on a
// computer, where tests/tape-plan-test.cpp tries them. No library, no division, no memory asked for.
//
// The unit's file of a kind of slot (synth or drum) is a JSON array of eight objects, one a slot, slot 0 first.
// The tape's file of a kind is a JSON object whose members are the slots the tape keeps, by their number as a text,
// "0" to "7", each the slot's object copied byte for byte from the unit's file:
//
//   {
//   "0": { ...slot 1's object, as the unit wrote it... },
//   "3": { ... }
//   }
//
// A slot the tape does not name is not kept with it: the tape leaves that slot as it finds it.

#ifndef SAVE_MOD_TAPE_PLAN_H
#define SAVE_MOD_TAPE_PLAN_H

namespace plan {

typedef unsigned int u32;

enum { SLOTS = 8, TYPE_ROOM = 16 };

// Where one object stands in a text: from `at` up to `end` (the byte after its closing brace). `end` is 0 when the
// slot is not there.
struct Span { u32 at, end; };

static inline int space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

static inline u32 skip_space(const char* t, u32 i, u32 n) {
    while (i < n && space(t[i])) ++i;
    return i;
}

// The end of the string that begins at t[i] (a quote): the byte after its closing quote, or 0 when the text ends first.
static inline u32 string_end(const char* t, u32 i, u32 n) {
    for (++i; i < n; ++i) {
        if (t[i] == '\\') { ++i; continue; }
        if (t[i] == '"') return i + 1;
        if (t[i] == 0) return 0;
    }
    return 0;
}

// The end of the value that begins at t[i]: an object, an array, a string, or a word or a number. 0 when the value
// does not end inside the text, when its brackets do not pair, or when it is nested more than 32 deep.
static inline u32 value_end(const char* t, u32 i, u32 n) {
    if (i >= n) return 0;
    char c = t[i];
    if (c == '"') return string_end(t, i, n);
    if (c == '{' || c == '[') {
        char stack[32];
        u32 depth = 0;
        for (; i < n; ++i) {
            c = t[i];
            if (c == '"') {
                u32 e = string_end(t, i, n);
                if (!e) return 0;
                i = e - 1;
            } else if (c == '{' || c == '[') {
                if (depth == 32u) return 0;
                stack[depth++] = c == '{' ? '}' : ']';
            } else if (c == '}' || c == ']') {
                if (depth == 0 || stack[depth - 1] != c) return 0;
                if (--depth == 0) return i + 1;
            } else if (c == 0) {
                return 0;
            }
        }
        return 0;
    }
    if (c == '}' || c == ']' || c == ',' || c == ':' || space(c)) return 0;
    for (; i < n; ++i) {                                   // a number, true, false or null: up to the next sign
        c = t[i];
        if (c == ',' || c == '}' || c == ']' || space(c)) return i;
        if (c == 0 || c == '"' || c == '{' || c == '[' || c == ':') return 0;
    }
    return i;
}

// The unit's file of a kind: a JSON array of exactly SLOTS objects. Each object's place is written into `slots`.
// Answers 1, or 0 for a text of any other form (nothing is to be read from it then).
static inline int array_slots(const char* t, u32 n, Span* slots) {
    for (u32 k = 0; k < (u32)SLOTS; ++k) { slots[k].at = 0; slots[k].end = 0; }
    u32 i = skip_space(t, 0, n);
    if (i >= n || t[i] != '[') return 0;
    i = skip_space(t, i + 1, n);
    u32 count = 0;
    if (i < n && t[i] == ']') return 0;                     // no slot at all
    for (;;) {
        if (i >= n || t[i] != '{' || count == (u32)SLOTS) return 0;
        u32 e = value_end(t, i, n);
        if (!e) return 0;
        slots[count].at = i;
        slots[count].end = e;
        ++count;
        i = skip_space(t, e, n);
        if (i < n && t[i] == ',') { i = skip_space(t, i + 1, n); continue; }
        if (i < n && t[i] == ']') break;
        return 0;
    }
    i = skip_space(t, i + 1, n);
    if (i != n && !(i < n && t[i] == 0)) return 0;          // something after the array
    return count == (u32)SLOTS;
}

// A tape's file of a kind: a JSON object. The members "0" to "7" whose value is an object are written into `slots`.
// `ignored` counts the members that are not taken: another name, a value that is not an object, a slot named twice
// (the first is taken). Answers 1, or 0 for a text that is not one JSON object (nothing is taken from it then).
static inline int object_slots(const char* t, u32 n, Span* slots, u32* ignored) {
    for (u32 k = 0; k < (u32)SLOTS; ++k) { slots[k].at = 0; slots[k].end = 0; }
    *ignored = 0;
    u32 i = skip_space(t, 0, n);
    if (i >= n || t[i] != '{') return 0;
    i = skip_space(t, i + 1, n);
    if (i < n && t[i] == '}') return skip_space(t, i + 1, n) >= n || t[skip_space(t, i + 1, n)] == 0;
    for (;;) {
        if (i >= n || t[i] != '"') return 0;
        u32 name_end = string_end(t, i, n);
        if (!name_end) return 0;
        int slot = -1;
        if (name_end == i + 3 && t[i + 1] >= '0' && t[i + 1] <= '7') slot = t[i + 1] - '0';
        i = skip_space(t, name_end, n);
        if (i >= n || t[i] != ':') return 0;
        i = skip_space(t, i + 1, n);
        u32 e = value_end(t, i, n);
        if (!e) return 0;
        if (slot >= 0 && t[i] == '{' && slots[slot].end == 0) {
            slots[slot].at = i;
            slots[slot].end = e;
        } else {
            ++*ignored;
        }
        i = skip_space(t, e, n);
        if (i < n && t[i] == ',') { i = skip_space(t, i + 1, n); continue; }
        if (i < n && t[i] == '}') break;
        return 0;
    }
    i = skip_space(t, i + 1, n);
    return i >= n || t[i] == 0;
}

// The text of the member `name` (a plain name, no escapes) at the top of the object at span, when it is a string of
// at most room - 1 plain characters, into `out`. Answers 1, or 0 (and "" in out) for no such member.
static inline int member_text(const char* t, Span s, const char* name, char* out, u32 room = TYPE_ROOM) {
    out[0] = 0;
    if (s.end == 0 || t[s.at] != '{') return 0;
    u32 i = skip_space(t, s.at + 1, s.end);
    while (i < s.end && t[i] == '"') {
        u32 name_end = string_end(t, i, s.end);
        if (!name_end) return 0;
        u32 k = 0;
        while (name[k] && i + 1 + k < name_end - 1 && t[i + 1 + k] == name[k]) ++k;
        int match = name[k] == 0 && i + 1 + k == name_end - 1;
        i = skip_space(t, name_end, s.end);
        if (i >= s.end || t[i] != ':') return 0;
        i = skip_space(t, i + 1, s.end);
        u32 e = value_end(t, i, s.end);
        if (!e) return 0;
        if (match) {
            if (t[i] != '"') return 0;
            u32 m = 0;
            for (u32 j = i + 1; j + 1 < e; ++j) {
                if (t[j] == '\\' || m + 1 >= room) { out[0] = 0; return 0; }
                out[m++] = t[j];
            }
            out[m] = 0;
            return 1;
        }
        i = skip_space(t, e, s.end);
        if (i < s.end && t[i] == ',') i = skip_space(t, i + 1, s.end);
        else break;
    }
    return 0;
}

static inline int same_text(const char* a, const char* b) {
    u32 i = 0;
    while (a[i] && a[i] == b[i]) ++i;
    return a[i] == b[i];
}

// Whether a slot of that kind (0 synth, 1 drum) and of that type has a sample the unit keeps in user/audio: a synth
// sound of the sampler, a drum sound of the drum sampler.
static inline int has_sample(u32 kind, const char* type) {
    return same_text(type, kind == 0 ? "sampler" : "drum");
}

// FNV-1a over the bytes of a span: whether a slot's object changed between two reads of the unit's file.
static inline u32 hash(const char* t, Span s) {
    u32 h = 2166136261u;
    for (u32 i = s.at; i < s.end; ++i) { h ^= (unsigned char)t[i]; h *= 16777619u; }
    return s.end ? h : 0;
}

// Whether two spans hold the same bytes.
static inline int same_bytes(const char* a, Span sa, const char* b, Span sb) {
    if (sa.end - sa.at != sb.end - sb.at) return 0;
    for (u32 i = 0; i < sa.end - sa.at; ++i) if (a[sa.at + i] != b[sb.at + i]) return 0;
    return 1;
}

// The pieces of a tape's file, in the order they are written. For slot k, the bytes come from the unit's file
// (`taken` has its bit) or from the tape's own file as it was (`kept` has its bit); a slot in neither is left out.
// write(piece, bytes) is handed each piece in turn and answers 0 when it could not write it.
template <typename Writer>
static inline int tape_text(const char* unit, const Span* unit_slots, u32 taken,
                            const char* tape, const Span* tape_slots, u32 kept, Writer& write) {
    static const char HEAD[] = "{\n";
    static const char TAIL[] = "\n}\n";
    static const char EMPTY_TAIL[] = "}\n";
    static const char BETWEEN[] = ",\n";
    char name[6];
    name[0] = '"'; name[1] = '0'; name[2] = '"'; name[3] = ':'; name[4] = ' '; name[5] = 0;
    if (!write(HEAD, 2u)) return 0;
    u32 written = 0;
    for (u32 k = 0; k < (u32)SLOTS; ++k) {
        const char* from = 0;
        Span s = { 0, 0 };
        if ((taken >> k) & 1u) { from = unit; s = unit_slots[k]; }
        else if ((kept >> k) & 1u) { from = tape; s = tape_slots[k]; }
        if (!from || s.end == 0) continue;
        if (written && !write(BETWEEN, 2u)) return 0;
        name[1] = (char)('0' + k);
        if (!write(name, 5u) || !write(from + s.at, s.end - s.at)) return 0;
        ++written;
    }
    return (written ? write(TAIL, 3u) : write(EMPTY_TAIL, 2u)) ? 1 : 0;
}

}  // namespace plan

#endif
