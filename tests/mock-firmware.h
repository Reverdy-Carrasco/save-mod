// The computer's stand-ins for what examples/save-mod/tape-plan.cpp meets on the unit, for tests/tape-plan-sim.cpp:
// the base's frame and log, a disk in memory with the firmware's file calls, the tape the unit is on, and, for the
// put-back, the worker's queue, a JSON reader that only finds members, and the slots' store, put and sample read.
//
// The slots' store stands in for the unit's: it writes the slot's object into the unit's file in place of the slot's
// old one, byte for byte (the unit writes it in its own layout; the test only needs the object).

#ifndef SAVE_MOD_MOCK_FIRMWARE_H
#define SAVE_MOD_MOCK_FIRMWARE_H

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>

#define OP1F_NAMED(x)
struct Op1fCard { int unused; };
struct Op1fFrame { unsigned bytes, frame, ms, mode, screen, shift, popup; const Op1fCard* page; unsigned disk; void* canvas; };

namespace mock {

static std::vector<std::string> lines;
static std::map<std::string, std::string> disk;
static int tape = 0;
static int renames_failing = 0;                            // the next renames that fail

struct Handle { std::string path, data; size_t at; bool write; bool open; };
static std::vector<Handle> handles;

struct Job { unsigned arg; void (*fn)(unsigned); };
static std::deque<Job> jobs;
struct Call { std::string what; unsigned kind, slot; };
static std::vector<Call> calls;

static void log(int level, const char*, int line, const char* format, ...) {
    char b[512];
    va_list v;
    va_start(v, format);
    std::vsnprintf(b, sizeof b, format, v);
    va_end(v);
    lines.push_back(std::to_string(level) + "/" + std::to_string(line) + " " + b);
}

static int file_size(const char* path) {
    auto f = disk.find(path);
    return f == disk.end() ? -1 : (int)f->second.size();
}
static int make_folders(const char*) { return 1; }
static int open(const char* path, const char* mode) {
    bool write = std::strcmp(mode, "w+b") == 0;
    if (!write && disk.find(path) == disk.end()) return -1;
    Handle h{path, write ? std::string() : disk[path], 0, write, true};
    handles.push_back(h);
    if (write) disk[path] = "";
    return (int)handles.size() - 1;
}
static int read(void* buffer, unsigned size, unsigned count, int handle) {
    Handle& h = handles.at(handle);
    size_t n = (size_t)size * count;
    if (h.at + n > h.data.size()) n = h.data.size() - h.at;
    std::memcpy(buffer, h.data.data() + h.at, n);
    h.at += n;
    return (int)(n / size);
}
static int write(const void* data, unsigned size, unsigned count, int handle) {
    Handle& h = handles.at(handle);
    h.data.append((const char*)data, (size_t)size * count);
    return (int)count;
}
static void close(int handle) {
    Handle& h = handles.at(handle);
    if (!h.open) { std::printf("FAIL  a handle closed twice\n"); return; }
    h.open = false;
    if (h.write) disk[h.path] = h.data;
}
static int rename(const char* from, const char* to) {
    if (renames_failing > 0) { --renames_failing; return 0; }
    auto f = disk.find(from);
    if (f == disk.end()) return 0;
    disk[to] = f->second;
    disk.erase(from);
    return 1;
}
static int remove(const char* path) { return disk.erase(path) ? 0 : -1; }
static int tape_now() { return tape; }
static int open_handles() {
    int n = 0;
    for (const Handle& h : handles) n += h.open;
    return n;
}

// The worker's queue: run by the test when it wants the worker to have run.
static void post(unsigned arg, unsigned, void (*fn)(unsigned)) { jobs.push_back(Job{arg, fn}); }
static bool worker_asleep = false;                          // a worker that never runs what is posted
static void run_jobs() {
    while (!worker_asleep && !jobs.empty()) { Job j = jobs.front(); jobs.pop_front(); j.fn(j.arg); }
}

}  // namespace mock

#include "../examples/save-mod/tape-plan.h"

namespace mock {
// A JSON value as the jobs hold it: its text, and for a slot of the job's document the slot.
struct Value { std::string text; int slot; };
static Value doc_value, slot_values[8], member_value;
static void json_ctor(void* value, int) { std::memset(value, 0, 12); }
static void json_dtor(void*) {}
static int json_read_file(const char* path, void*) {
    auto f = disk.find(path);
    if (f == disk.end()) return 0;
    doc_value.text = f->second;
    doc_value.slot = -1;
    return 1;
}
static plan::Span whole_of(const std::string& t) {
    plan::u32 i = plan::skip_space(t.data(), 0, (plan::u32)t.size());
    plan::Span s = { i, plan::value_end(t.data(), i, (plan::u32)t.size()) };
    return s;
}
static plan::Span member_of(const std::string& t, const char* key) { return plan::member_span(t.data(), whole_of(t), key); }
// The job's own document (the pack's words) stands for the file it read last.
static const Value* value_of(const void* v) {
    for (int k = 0; k < 8; ++k) if (v == &slot_values[k]) return &slot_values[k];
    return v == &member_value ? &member_value : &doc_value;
}
static int json_has(const void* v, const char* key) { return member_of(value_of(v)->text, key).end != 0; }
static const void* json_get(const void* v, const char* key) {
    const Value* x = value_of(v);
    plan::Span m = member_of(x->text, key);
    if (x == &doc_value) {
        int k = key[0] - '0';
        slot_values[k].text = x->text.substr(m.at, m.end - m.at);
        slot_values[k].slot = k;
        return &slot_values[k];
    }
    member_value.text = x->text.substr(m.at, m.end - m.at);
    member_value.slot = -1;
    return &member_value;
}

static const char* const UNIT[2] = { "user/synth_slots.json", "user/drum_slots.json" };

// The synth slots' records as the list's job leaves them: each slot's document as a text (v11).
static std::string record_text[8];
static unsigned long record_document(int slot) { return 0x080235dcul + 52ul * (unsigned long)slot + 8ul; }

static void set_unit_slot(unsigned kind, int slot, const std::string& object) {
    std::string& unit = disk[UNIT[kind]];
    plan::Span us[8];
    if (!plan::array_slots(unit.data(), (plan::u32)unit.size(), us)) { std::printf("FAIL  the unit's file is not eight slots\n"); return; }
    unit = unit.substr(0, us[slot].at) + object + unit.substr(us[slot].end);
}

static void store(unsigned kind, int slot, const void* sound) {
    if (kind == 0 && (unsigned long)sound == record_document(slot)) {   // the record's document, after the list's job
        set_unit_slot(kind, slot, record_text[slot]);
        calls.push_back(Call{"store-record", kind, (unsigned)slot});
        return;
    }
    const Value* v = (const Value*)sound;
    if (v != &slot_values[slot] || v->slot != slot) { std::printf("FAIL  the store was handed something else\n"); return; }
    set_unit_slot(kind, slot, v->text);
    calls.push_back(Call{"store", kind, (unsigned)slot});
}

// The members of an object as (name, value text) pairs, in order.
typedef std::vector<std::pair<std::string, std::string>> Members;
static Members members_of(const std::string& t) {
    Members out;
    plan::Span w = whole_of(t);
    plan::u32 n = w.end, i = plan::skip_space(t.data(), w.at + 1, n);
    while (i < n && t[i] == '"') {
        plan::u32 ne = plan::string_end(t.data(), i, n);
        std::string name = t.substr(i + 1, ne - i - 2);
        i = plan::skip_space(t.data(), ne, n);
        i = plan::skip_space(t.data(), i + 1, n);
        plan::u32 e = plan::value_end(t.data(), i, n);
        out.push_back(std::make_pair(name, t.substr(i, e - i)));
        i = plan::skip_space(t.data(), e, n);
        if (i < n && t[i] == ',') i = plan::skip_space(t.data(), i + 1, n);
        else break;
    }
    return out;
}
static std::string object_of(const Members& m, const char* between = ", ", const char* colon = ": ") {
    std::string t = "{";
    for (size_t i = 0; i < m.size(); ++i) t += (i ? between : "") + ("\"" + m[i].first + "\"" + colon) + m[i].second;
    return t + "}";
}

// The interface: the instrument the unit is on, the current slots, the flags of an ask, and what it applied.
static unsigned instrument = 2, current[2] = { 0, 0 };
static unsigned char asked_flag[2] = { 0, 0 };
static unsigned asked_slot = 99;
static void ask_apply_synth(unsigned slot) { asked_slot = slot; asked_flag[0] = 1; }
static void ask_apply_drum(unsigned slot) { asked_slot = slot; asked_flag[1] = 1; }
// The interface's thread, run by the test between two frames: what the unit's own handler does with an ask.
static void interface_runs() {
    for (unsigned kind = 0; kind < 2; ++kind) {
        if (!asked_flag[kind]) continue;
        if (instrument == kind && asked_slot == current[kind]) calls.push_back(Call{"apply", kind, asked_slot});
        asked_flag[kind] = 0;
    }
}
static void asked_slot_list(int slot) { asked_slot = (unsigned)slot; asked_flag[0] = 1; }

// The base's file of the slots' values (user/pf/.sounds), as the base writes it: a row a synth slot with values.
struct Row { std::string name, type, values; };
static std::map<int, Row> rows;
static void write_sounds() {
    if (rows.empty()) { disk.erase("user/pf/.sounds"); return; }
    std::string t = "{\"names\":[[\"op1f_engine\",1],[\"vowel_layer\",1]],\"slots\":[";
    bool first = true;
    for (auto& r : rows) {
        if (!first) t += ",";
        first = false;
        t += "{\"host\":0,\"name\":" + r.second.name + ",\"slot\":" + std::to_string(r.first) + ",\"type\":" + r.second.type +
             ",\"values\":" + r.second.values + "}";
    }
    disk["user/pf/.sounds"] = t + "],\"version\":1}\n";
}
static bool sounds_later = false;                           // the base writes its file only at a later frame
static bool sounds_due = false;

// The members the firmware drops at a put, and the base keeps: its own and those of the packs' keys.
static bool kept_by_the_base(const std::string& name) { return name.compare(0, 5, "op1f_") == 0 || name == "vowel_layer"; }

// The firmware's job of the sound list (0x8d4eb200's): the file read (the base takes the members it keeps, L1), its
// folder set as original_folder, the sound put on the slot (the base sets the ride and the slot's values, L2), the
// interface asked to apply it, the slot written into the unit's file.
static std::deque<std::pair<int, std::string>> list_queue;
static void list_job(unsigned) {
    std::pair<int, std::string> j = list_queue.front();
    list_queue.pop_front();
    int slot = j.first;
    auto f = disk.find(j.second);
    if (f == disk.end()) { calls.push_back(Call{"list-failed", 0, (unsigned)slot}); return; }
    Members all = members_of(f->second), firmware, values;
    for (auto& m : all) (kept_by_the_base(m.first) ? values : firmware).push_back(m);
    std::string folder = j.second.substr(0, j.second.rfind('/'));
    bool placed = false;
    for (auto& m : firmware) if (m.first == "original_folder") { m.second = "\"" + folder + "\""; placed = true; }
    if (!placed) firmware.push_back(std::make_pair(std::string("original_folder"), "\"" + folder + "\""));
    record_text[slot] = object_of(firmware);
    calls.push_back(Call{"list", 0, (unsigned)slot});
    std::string name = "\"\"", type = "\"\"";
    for (auto& m : firmware) { if (m.first == "name") name = m.second; if (m.first == "type") type = m.second; }
    for (auto& m : values) if (m.first == "op1f_engine") calls.push_back(Call{"ride " + m.second, 0, (unsigned)slot});
    if (values.empty()) rows.erase(slot);
    else rows[slot] = Row{name, type, object_of(values, ",", ":")};
    if (sounds_later) sounds_due = true; else write_sounds();
    asked_slot_list(slot);
    set_unit_slot(0, slot, record_text[slot]);
}
static void list_load_synth(int slot, const void* text) {
    const unsigned char* s = (const unsigned char*)text;
    unsigned size, room;
    std::memcpy(&size, s + 20, 4);
    std::memcpy(&room, s + 24, 4);
    if (room != 15 || size > 15) std::printf("FAIL  the list's path is not a string kept inside\n");
    list_queue.push_back(std::make_pair(slot, std::string((const char*)s + 4, size)));
    jobs.push_back(Job{0, list_job});
}

// v11: original_folder given back on a record's document.
struct Place { int slot; std::string key; };
static Place places[8];
static void* json_place(void* document, const char* key) {
    for (int k = 0; k < 8; ++k)
        if ((unsigned long)document == record_document(k)) { places[k].slot = k; places[k].key = key; return &places[k]; }
    std::printf("FAIL  a member placed in something else than a synth record\n");
    return &places[0];
}
static unsigned json_assign(void* to, const void* from) {
    Place* p = (Place*)to;
    Members m = members_of(record_text[p->slot]);
    for (auto& x : m) if (x.first == p->key) x.second = ((const Value*)from)->text;
    record_text[p->slot] = object_of(m);
    calls.push_back(Call{"folder", 0, (unsigned)p->slot});
    return 0;
}
static void synth_store(int slot, const void* sound) { store(0, slot, sound); }
static void drum_store(int slot, const void* sound) { store(1, slot, sound); }
static void synth_put(void* record, int slot, const void*, int flag) {
    if ((unsigned long)record != 0x080235dcul + 52ul * (unsigned long)slot || flag != 0) std::printf("FAIL  synth_put's record or flag\n");
    calls.push_back(Call{"put", 0, (unsigned)slot});
}
static void drum_put(void* record, int slot, const void*, int flag) {
    if ((unsigned long)record != 0x0802377cul + 52ul * (unsigned long)slot || flag != 0) std::printf("FAIL  drum_put's record or flag\n");
    calls.push_back(Call{"put", 1, (unsigned)slot});
}
static void synth_sample_read(int slot) { calls.push_back(Call{"sample", 0, (unsigned)slot}); }
static void drum_sample_read(int slot) { calls.push_back(Call{"sample", 1, (unsigned)slot}); }
static bool woken = false;
static void wake_interface() { woken = true; }
enum : unsigned long { ASKED_SYNTH = 1, ASKED_DRUM, INSTRUMENT_A, INSTRUMENT_B, CURRENT_SYNTH, CURRENT_DRUM };
static unsigned rd(unsigned long a) {
    switch (a) {
    case ASKED_SYNTH: return asked_flag[0];
    case ASKED_DRUM: return asked_flag[1];
    case INSTRUMENT_A: case INSTRUMENT_B: return instrument;
    case CURRENT_SYNTH: return current[0];
    case CURRENT_DRUM: return current[1];
    }
    std::printf("FAIL  a word read that the stand-ins do not hold\n");
    return 0;
}
}  // namespace mock

#define op1f_log mock::log
#define STOCK_FILE_SIZE mock::file_size
#define STOCK_MAKE_FOLDERS mock::make_folders
#define STOCK_OPEN mock::open
#define STOCK_READ mock::read
#define STOCK_WRITE mock::write
#define STOCK_CLOSE mock::close
#define STOCK_RENAME mock::rename
#define STOCK_REMOVE mock::remove
#define STOCK_TAPE_NOW mock::tape_now
#define STOCK_POST mock::post
#define STOCK_JSON_CTOR mock::json_ctor
#define STOCK_JSON_DTOR mock::json_dtor
#define STOCK_JSON_READ_FILE mock::json_read_file
#define STOCK_JSON_HAS mock::json_has
#define STOCK_JSON_GET mock::json_get
#define STOCK_STORE(kind) ((kind) ? mock::drum_store : mock::synth_store)
#define STOCK_PUT(kind) ((kind) ? mock::drum_put : mock::synth_put)
#define STOCK_SAMPLE_READ(kind) ((kind) ? mock::drum_sample_read : mock::synth_sample_read)
#define STOCK_ASK_APPLY(kind) ((kind) ? mock::ask_apply_drum : mock::ask_apply_synth)
#define STOCK_WAKE_INTERFACE mock::wake_interface
#define STOCK_LIST_LOAD_SYNTH mock::list_load_synth
#define STOCK_JSON_PLACE mock::json_place
#define STOCK_JSON_ASSIGN mock::json_assign
#define RD32(a) mock::rd((unsigned long)(a))
#define RD8(a) mock::rd((unsigned long)(a))
using mock::ASKED_SYNTH;
using mock::ASKED_DRUM;
using mock::INSTRUMENT_A;
using mock::INSTRUMENT_B;
using mock::CURRENT_SYNTH;
using mock::CURRENT_DRUM;
typedef void (*JobFn)(unsigned arg);

#endif
