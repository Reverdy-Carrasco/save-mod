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

// The value of the member `name` (a plain name, no escapes) at the top of the object at span: its span, or end 0
// when the object has no such member (or is not an object).
static inline Span member_span(const char* t, Span s, const char* name) {
    Span none = { 0, 0 };
    if (s.end == 0 || t[s.at] != '{') return none;
    u32 i = skip_space(t, s.at + 1, s.end);
    while (i < s.end && t[i] == '"') {
        u32 name_end = string_end(t, i, s.end);
        if (!name_end) return none;
        u32 k = 0;
        while (name[k] && i + 1 + k < name_end - 1 && t[i + 1 + k] == name[k]) ++k;
        int match = name[k] == 0 && i + 1 + k == name_end - 1;
        i = skip_space(t, name_end, s.end);
        if (i >= s.end || t[i] != ':') return none;
        i = skip_space(t, i + 1, s.end);
        u32 e = value_end(t, i, s.end);
        if (!e) return none;
        if (match) { Span v = { i, e }; return v; }
        i = skip_space(t, e, s.end);
        if (i < s.end && t[i] == ',') i = skip_space(t, i + 1, s.end);
        else break;
    }
    return none;
}

// The text of the member `name` (a plain name, no escapes) at the top of the object at span, when it is a string of
// at most room - 1 plain characters, into `out`. Answers 1, or 0 (and "" in out) for no such member.
static inline int member_text(const char* t, Span s, const char* name, char* out, u32 room = TYPE_ROOM) {
    out[0] = 0;
    Span v = member_span(t, s, name);
    if (v.end == 0 || t[v.at] != '"') return 0;
    u32 m = 0;
    for (u32 j = v.at + 1; j + 1 < v.end; ++j) {
        if (t[j] == '\\' || m + 1 >= room) { out[0] = 0; return 0; }
        out[m++] = t[j];
    }
    out[m] = 0;
    return 1;
}

// ---------------------------------------------------------------- the base's own file of the slots' values (v11)
//
// The base (open-field's base pack) keeps in user/pf/.sounds the members of a slot's sound that the firmware drops at
// every put: the base's own (`op1f_engine`, the engine of a pack the slot rides; `op1f_lfo`, `op1f_effect`) and those
// of the packs' keys of level 7. Its form, written by the base alone:
//
//   {"names":[[name,files],...],"slots":[{"host":h,"name":..,"slot":s,"type":..,"values":{..}},...],"version":1}
//
// (a "master" member may come first, and a row may hold a "sample" member). `host` 0 is the synth, 1 the drum;
// `name` and `type` are the mark of the sound the values were kept for: its own `name` and `type`, each cut to 47
// bytes. A row whose mark is not the slot's sound is another sound's values, and is not taken.

enum { MARK_ROOM = 48 };

// A JSON string at t[s.at], its quotes included, decoded into `out` (at most room - 1 bytes, cut there, a zero
// behind them). \uXXXX is written as UTF-8 (a surrogate as three bytes of its own). 1, or 0 when it is not a string.
static inline int decode_string(const char* t, Span s, char* out, u32 room) {
    out[0] = 0;
    if (s.end < s.at + 2 || t[s.at] != '"' || t[s.end - 1] != '"') return 0;
    u32 m = 0;
    char put_[4];
    for (u32 j = s.at + 1; j + 1 < s.end; ++j) {
        u32 n = 1;
        char c = t[j];
        put_[0] = c;
        if (c == '\\') {
            if (j + 2 >= s.end) return 0;
            c = t[++j];
            switch (c) {
            case 'b': put_[0] = '\b'; break;
            case 'f': put_[0] = '\f'; break;
            case 'n': put_[0] = '\n'; break;
            case 'r': put_[0] = '\r'; break;
            case 't': put_[0] = '\t'; break;
            case 'u': {
                if (j + 5 >= s.end) return 0;
                u32 code = 0;
                for (u32 h = 1; h <= 4u; ++h) {
                    char x = t[j + h];
                    u32 d = x >= '0' && x <= '9' ? (u32)(x - '0') : x >= 'a' && x <= 'f' ? (u32)(x - 'a' + 10)
                          : x >= 'A' && x <= 'F' ? (u32)(x - 'A' + 10) : 16u;
                    if (d == 16u) return 0;
                    code = code << 4 | d;
                }
                j += 4;
                if (code < 0x80u) put_[0] = (char)code;
                else if (code < 0x800u) { put_[0] = (char)(0xc0u | code >> 6); put_[1] = (char)(0x80u | (code & 0x3fu)); n = 2; }
                else { put_[0] = (char)(0xe0u | code >> 12); put_[1] = (char)(0x80u | (code >> 6 & 0x3fu)); put_[2] = (char)(0x80u | (code & 0x3fu)); n = 3; }
                break;
            }
            default: put_[0] = c; break;                     // \" \\ \/
            }
        }
        for (u32 q = 0; q < n; ++q) {
            if (m + 1 >= room) { out[m] = 0; return 1; }
            out[m++] = put_[q];
        }
    }
    out[m] = 0;
    return 1;
}

// A whole number at t[s.at] (an optional minus, digits). 1 and *out, or 0.
static inline int whole_number(const char* t, Span s, int* out) {
    if (s.end <= s.at) return 0;
    u32 i = s.at;
    int minus = t[i] == '-';
    if (minus) ++i;
    if (i >= s.end) return 0;
    int v = 0;
    for (; i < s.end; ++i) {
        if (t[i] < '0' || t[i] > '9' || v > 100000000) return 0;
        v = v * 10 + (t[i] - '0');
    }
    *out = minus ? -v : v;
    return 1;
}

// The row of the base's file for that slot: the span of its `values` object, and of its mark's `name` and `type`
// strings. 1, or 0 when the file holds no such row (or is not of the base's form).
static inline int sounds_row(const char* t, u32 n, int host, int slot, Span* values, Span* name, Span* type) {
    Span whole = { 0, 0 };
    u32 i = skip_space(t, 0, n);
    if (i >= n || t[i] != '{') return 0;
    whole.at = i;
    whole.end = value_end(t, i, n);
    if (!whole.end) return 0;
    Span rows = member_span(t, whole, "slots");
    if (rows.end == 0 || t[rows.at] != '[') return 0;
    i = skip_space(t, rows.at + 1, rows.end);
    while (i < rows.end && t[i] == '{') {
        Span row = { i, value_end(t, i, rows.end) };
        if (!row.end) return 0;
        int h = -1, s = -1;
        if (whole_number(t, member_span(t, row, "host"), &h) && whole_number(t, member_span(t, row, "slot"), &s) && h == host && s == slot) {
            *values = member_span(t, row, "values");
            *name = member_span(t, row, "name");
            *type = member_span(t, row, "type");
            return values->end != 0 && t[values->at] == '{' && name->end != 0 && type->end != 0;
        }
        i = skip_space(t, row.end, rows.end);
        if (i < rows.end && t[i] == ',') i = skip_space(t, i + 1, rows.end);
        else break;
    }
    return 0;
}

// Whether a row's mark (`name` and `type` spans of the base's file `m`) is the mark of the slot's object `s` in `t`:
// the object's own `name` and `type` as texts, each cut to 47 bytes as the base cuts them ("" for one it lacks).
static inline int mark_matches(const char* t, Span s, const char* m, Span name, Span type) {
    static const char* const WHICH[2] = { "name", "type" };
    for (u32 k = 0; k < 2u; ++k) {
        char mine[MARK_ROOM], kept[MARK_ROOM];
        Span v = member_span(t, s, WHICH[k]);
        if (v.end == 0 || t[v.at] != '"' || !decode_string(t, v, mine, MARK_ROOM)) mine[0] = 0;
        if (!decode_string(m, k ? type : name, kept, MARK_ROOM)) return 0;
        u32 i = 0;
        while (mine[i] && mine[i] == kept[i]) ++i;
        if (mine[i] != kept[i]) return 0;
    }
    return 1;
}

// Whether an object holds something between its braces.
static inline int has_inner(const char* t, Span s) {
    if (s.end < s.at + 2 || t[s.at] != '{') return 0;
    return skip_space(t, s.at + 1, s.end - 1) < s.end - 1;
}

// The slot's object with the base's values of it in front, as one object, the way a preset the owner saves with the
// packs' values holds them: each value a member of its own at the top. `vals` (in text `vt`) is the row's `values`
// object, or end 0 for none; with none (or an empty one) the object goes as it is, byte for byte.
//   {"op1f_engine":"oud", <the members of the slot's object, as the unit wrote them>}
template <typename Writer>
static inline int merged(const char* t, Span obj, const char* vt, Span vals, Writer& write) {
    if (vals.end == 0 || !has_inner(vt, vals)) return write(t + obj.at, obj.end - obj.at);
    if (!write("{", 1u) || !write(vt + vals.at + 1, vals.end - vals.at - 2)) return 0;
    if (has_inner(t, obj) && (!write(",", 1u) || !write(t + obj.at + 1, obj.end - obj.at - 2))) return 0;
    return write("}", 1u);
}

// FNV-1a over pieces, as hash() does over one span.
struct HashWriter {
    u32 h;
    int operator()(const char* p, u32 n) {
        for (u32 i = 0; i < n; ++i) { h ^= (unsigned char)p[i]; h *= 16777619u; }
        return 1;
    }
};

// Whether pieces put end to end are a span's bytes.
struct SameWriter {
    const char* t;
    u32 at, end;
    int same;
    int operator()(const char* p, u32 n) {
        if (!same || end - at < n) { same = 0; return 1; }
        for (u32 i = 0; i < n; ++i) if (t[at + i] != p[i]) { same = 0; return 1; }
        at += n;
        return 1;
    }
};

// The hash of a slot as merged() writes it: hash() of the object alone when it has no values.
static inline u32 merged_hash(const char* t, Span obj, const char* vt, Span vals) {
    if (obj.end == 0) return 0;
    HashWriter w = { 2166136261u };
    merged(t, obj, vt, vals, w);
    return w.h;
}

// Whether `kept` (in text `kt`, a tape's object) is byte for byte what merged() writes of the slot.
static inline int merged_same(const char* kt, Span kept, const char* t, Span obj, const char* vt, Span vals) {
    SameWriter w = { kt, kept.at, kept.end, 1 };
    merged(t, obj, vt, vals, w);
    return w.same && w.at == kept.end;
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
// (`taken` has its bit), merged with the base's values of the slot when `values` (spans in `vt`) holds some, or from
// the tape's own file as it was (`kept` has its bit); a slot in neither is left out. write(piece, bytes) is handed
// each piece in turn and answers 0 when it could not write it.
template <typename Writer>
static inline int tape_text(const char* unit, const Span* unit_slots, u32 taken,
                            const char* tape, const Span* tape_slots, u32 kept, Writer& write,
                            const char* vt = 0, const Span* values = 0) {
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
        Span v = { 0, 0 };
        if ((taken >> k) & 1u) { from = unit; s = unit_slots[k]; if (values) v = values[k]; }
        else if ((kept >> k) & 1u) { from = tape; s = tape_slots[k]; }
        if (!from || s.end == 0) continue;
        if (written && !write(BETWEEN, 2u)) return 0;
        name[1] = (char)('0' + k);
        if (!write(name, 5u) || !merged(from, s, vt, v, write)) return 0;
        ++written;
    }
    return (written ? write(TAIL, 3u) : write(EMPTY_TAIL, 2u)) ? 1 : 0;
}

}  // namespace plan

#endif
