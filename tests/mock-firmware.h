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

// A JSON value as the job holds it: the text of the file read, and for a member its name.
struct Value { std::string text; char key; };
static Value doc_value, member_value;
static void json_ctor(void* value, int) { std::memset(value, 0, 12); }
static void json_dtor(void*) {}
static int json_read_file(const char* path, void*) {
    auto f = disk.find(path);
    if (f == disk.end()) return 0;
    doc_value.text = f->second;
    return 1;
}
static int json_has(const void*, const char* key) {
    std::string k = std::string("\"") + key + "\":";
    return doc_value.text.find(k) != std::string::npos;
}
static const void* json_get(const void*, const char* key) { member_value.key = key[0]; return &member_value; }
}  // namespace mock

#include "../examples/save-mod/tape-plan.h"

namespace mock {
static const char* const UNIT[2] = { "user/synth_slots.json", "user/drum_slots.json" };
static std::string job_tape_path;                          // the tape's file the job's member comes from

static void store(unsigned kind, int slot, const void* sound) {
    const Value* v = (const Value*)sound;
    std::string& unit = disk[UNIT[kind]];
    plan::Span us[8], ts[8];
    plan::u32 ignored;
    if (!plan::array_slots(unit.data(), (plan::u32)unit.size(), us) ||
        !plan::object_slots(doc_value.text.data(), (plan::u32)doc_value.text.size(), ts, &ignored) || v->key - '0' != slot) {
        std::printf("FAIL  the store was handed something else\n");
        return;
    }
    plan::Span t = ts[slot], u = us[slot];
    unit = unit.substr(0, u.at) + doc_value.text.substr(t.at, t.end - t.at) + unit.substr(u.end);
    calls.push_back(Call{"store", kind, (unsigned)slot});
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
