// save mod, version 5 and later: the synth's and the drum's eight slots kept with each tape, beside the member
// `save_mod` of save-mod.cpp, which this file leaves as it is.
//
// What the owner meets:
//   each tape has a folder of its own on the unit's disk, user/pf/save-mod/tape-1/ to user/pf/save-mod/tape-8/
//   (up to version 13 user/pf/save-mod-tape-N/, migrated at the first frame of v14), tape N being the tape list's
//   tape N. From version 14 those folders are inside the pack's own folder and the pack declares no folder of its own
//   in the disk mode: none of this shows at the root of the disk mode. The same files are shown in each tape's folder
//   of the disk mode, flat, by mtp.cpp.
//   It holds, under the unit's own names:
//     synth_slots.json, drum_slots.json   the slots the tape keeps: a JSON object whose members "0" to "7" are slot
//                                         1 to 8, each the slot's object as the unit wrote it into its own file
//                                         user/synth_slots.json or user/drum_slots.json, byte for byte
//     synth_N.raw, drum_N.raw             the sample of a kept slot that plays the synth's sampler or the drum's
//                                         sampler, a copy of the unit's user/audio/synth/synth_N.raw or
//                                         user/audio/drum/drum_N.raw, N the slot from 0
//   a tape whose folder does not hold its sixteen slots (the first time the pack sees it, a new tape, a folder of
//     version 5's first form): once the tape is loaded, all sixteen slots are taken as the unit has them, with
//     their samples. From then on the folder holds a whole set
//   a slot changes on the active tape (a sound loaded, a knob turned, a sample dropped): once the unit has written
//     its own file, the tape's folder takes that slot within a second or so (its sample first, then its object)
//   a tape the unit makes (a new tape, or a copy): what its folder held is from a tape that is gone; each file is
//     renamed old_<name>, and the folder takes the slots as the unit has them
//   [version 6 only] another tape is loaded: each slot its folder keeps and that differs from the unit's is put back,
//     its sample first, the way the unit itself puts a sound on a slot. The log names each slot put back
//   [version 11] a synth slot's object in the tape's file holds in front of the unit's members the members the base
//     keeps for that sound in user/pf/.sounds (the engine of a pack the slot rides, `op1f_engine`, and the values of
//     the packs' keys of level 7), the way a preset saved with them holds them. A synth slot that plays no sampler is
//     put back through the firmware's own job of the sound list, the one a pick in the list posts, with that object
//     as the preset read: the base sees the load where it watches the list (its places L1 and L2), sets the slot's
//     ride and its values, and tells the packs. A synth sampler's slot and the drum's slots are put back as before:
//     the base does not see them, and their packs' values do not follow the tape
//   [version 12] the slot's engine type word (0x11904714, one word a slot) is set to dsynth (12) before the list's
//     job is asked, so that the base's engines frame holds the ride the job's L2 sets. Without it, the base retires
//     the ride within a few frames: the type word stays as the engine the slot had before (the firmware's factory
//     writes it only when it runs, and the factory runs only when the interface applies the slot, which does not
//     happen for a slot that is not the current one). The firmware's factory, once it runs, writes the same value
//     (the file's type is "dsynth"), so the write stays consistent
//   [version 15] the put-back is also fired once at the first frame for the tape the unit boots on. Before,
//     back_begin ran only at a tape switch (load() below), so a pack's effect or engine that the tape's folder
//     held but the base's file user/pf/.sounds did not any longer (a change on another tape between the save and
//     the reboot) was never put back on that slot: the base loads .sounds at its first frame, tells the effects
//     unit for each slot of a sound that matches, and from then on the slot's ride is what .sounds held. With
//     version 15 the put-back runs then too, where the tape's slots differ from unit_text + .sounds, and the list's
//     job routes the slot's object (its op1f_engine, op1f_effect and packs' values at its top, merged in by the
//     take) through the base's op1f_keeps_read_list_synth, which hands the base those values and tells it a load:
//     the base writes .sounds, tells the effects unit again, and the ride is posed
//   [version 16] the slot's engine type word (0x11904714) is also set to dsynth (12) at the first frame for each
//     synth slot whose .sounds values hold op1f_engine, the same reason version 12 did it for the list's job's own
//     slots. Where the base's first_frame reads .sounds and hands OP1F_KEPT_START to the engines and effects units,
//     the engines unit posts the ride for the slot (places[place].ride = id), but the engines frame drops it
//     within a few frames because TYPE_WORDS[k] is whatever the firmware's factory last wrote (not DSYNTH for a
//     slot the owner has not played yet). Written before any engines frame sees the slot, the ride holds. The
//     factory, when it later runs at the apply, writes 12 again (the slot's "type" is "dsynth"): no conflict with
//     this pre-write. Nothing is done for a sampler slot (the firmware's own engine stays), and nothing for a
//     slot's effect: an effect's ride does not watch TYPE_WORDS, only an engine's does
//
// How, all on the display thread but the put-back of version 6:
//   every POLL_FRAMES frames, one of the unit's two files is read whole, synth and drum by turns, and each slot's
//     object is held by a hash against what it was; each kept sample's size too. A slot that changed is taken
//   a sample is copied 32 KiB a frame for a slot that changed, 64 KiB a frame for a whole set or a put-back (the
//     unit's write of a megabyte took some 312 ms in one go), into tmp/ first and
//     renamed over the tape's file; then the tape's file of that kind is written anew the same way, as the base writes
//     a pack's file (module/build_r2_folders.cpp of open-field, op1f_write): a temporary file opened "w+b", written,
//     closed, renamed over the file and held by the file's size afterwards. A step that fails takes the temporary off
//     the disk and leaves the tape's file as it was
//   nothing is written while the disk mode is open: a copy under way is given up and taken again later
//   [version 6] the put-back: the samples are copied into user/audio/ the same way, then one job is posted to the
//     firmware's worker, the thread the unit loads its sounds on, which for each slot: writes the slot's object into
//     the unit's file, puts it on the slot, and has the slot's sample read back. Then each slot put back is applied
//     by the interface's own thread once the unit is on its instrument and the slot is the current one: at once for
//     the slot in use, later for another as soon as it is chosen Its end is waited for before
//     anything else is read
//
// The firmware's functions this file calls, OS 1.7.3 (none is changed: the pack has no place in the firmware):
//   0x8c051f9c  int file_size(const char* path): -1 for no file
//   0x8c05206c  int make_folders(const char* path): the parts a slash ends
//   0x8fcba988  int open(const char* path, const char* mode): the file class's open, "rb" or "w+b"; -1 when it fails
//   0x8fcba954  int read(void* buffer, u32 size, u32 count, int handle): the count read
//   0x8fcba8c0  int write(const void* data, u32 size, u32 count, int handle): the count written
//   0x8fcba8ac  void close(int handle)
//   0x8c051f88  int rename(const char* from, const char* to): not 0 when it was made; a target there is replaced
//   0x8fcbefb4  int file_remove(const char* path)
//   0x8fc219a8  int tape_now(void): the tape the unit is on, 0 to 7 (the tape list's tape 1 to 8), -1 for none. Read
//               where the unit writes its tape's file, user/tape<N+1>.json
// and, in version 6 only, for the put-back:
//   0x8d4eb734  void post(u32 arg, u32 flag, void (*job)(u32 arg)): has the firmware's worker call job(arg), later,
//               on its own thread; the unit's start posts the reading of its slots' samples this way, with flag 0
//   0x8c085ba8  void json_ctor(void* value, int kind), 0x8c0844e0 void json_dtor(void* value)
//   0x8c0534d0  int json_read_file(const char* path, void* document): not 0 when read and parsed
//   0x8c085068  int json_has(const void* value, const char* key), 0x8c084f74 const void* json_get(value, key)
//   0x8d4fdff4  void synth_store(int slot, const void* sound): the slot's object written into user/synth_slots.json
//               (read whole, the slot's object set, written through tmp/ and renamed), as the unit does when it puts
//               a sound on a slot
//   0x8d4fe0c8  void drum_store(int slot, const void* sound): the same for user/drum_slots.json
//   0x8d4f6c3c  void synth_put(void* record, int slot, const void* sound, int flag) and 0x8d4f6748 drum_put: the
//               sound put on the slot (docs/firmware-interfaces.md of open-field), flag 0 as the unit's own calls
//               hand it; the records are 52 bytes a slot from 0x080235dc (synth) and 0x0802377c (drum)
//   0x8d4f7594  void synth_sample_read(int slot) and 0x8d4f7628 drum_sample_read: the slot's sample read back from
//               user/audio/synth/synth_N.raw or user/audio/drum/drum_N.raw, as the unit does at its start
//   [version 11]
//   0x8d4eb200  void list_load_synth(int slot, const FwString* path): what a pick in the sound list does, the picked
//               preset's path a string of the firmware's C++ library (a word, sixteen bytes of text or a pointer to
//               it, its size, and its room, 15 for a text kept inside: FwString below); the firmware copies the path into
//               a job of its own, which it puts at the end of the worker's queue. The job reads the file, sets the
//               member original_folder to the file's folder, puts the sound on the slot (the base's L2), asks the
//               interface to apply it, and writes the slot into user/synth_slots.json. A job for the slot the
//               worker is loading at that moment makes it give up; one for another slot does not
//   0x8c085e84  void* json_place(void* object, const char* key) and 0x8c0845b8 json_assign(void* to, const void* from):
//               original_folder given back the tape's after the list's job, on the slot's record, then written again
//               with synth_store, the record's document being what the job wrote
//   0x8c0b1e4c  void ask_apply_synth(u32 slot) and 0x8c0b1e30 ask_apply_drum: the interface asked to have the slot's
//               engine take the sound its record holds (the put changes the record's document only), as the sound
//               list asks it after a load; 0x8c0b2530 void wake_interface(void) then wakes the interface's thread.
//               The interface applies it only while the unit is on that instrument (the words 0x11902da4 and
//               0x84d21088 both 0 for the synth, 1 for the drum) and the slot is the current one (0x11904704 synth,
//               0x11904708 drum), with the notes held for it; otherwise it lets the ask go. So the pack asks only
//               then, one slot at a time, and waits for the flag (0x8400dbcc synth, 0x8400dbcd drum) to go back to 0
//
// The module links no runtime: nothing is divided, no memory is asked for, no library is called.

#ifndef TAPE_PLAN_RESTORE
#define TAPE_PLAN_RESTORE 1
#endif

#ifdef SAVE_MOD_HOST
#include "../../tests/mock-firmware.h"                    // the computer's stand-ins: a disk in memory, the calls below
#else
#include "build_r6e_card.h"
#endif
#include "tape-plan.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_save_mod_beta OP1F_NAMED("op1f_card_save_mod_beta");
extern "C" void save_mod_slots_frame(const Op1fFrame* now, unsigned loads, unsigned made) OP1F_NAMED("save_mod_slots_frame");

// v17 (save mod beta): the bridge to save-mod.cpp for the last-slot persistence. Both run on the
// display thread, so no synchronisation is needed. OP1F_NAMED on the declarations is required —
// without it, the linker would look for an underscore-prefixed symbol and the pack's check would
// show them in `wants:` instead of resolving intra-pack.
extern "C" void save_mod_note_slot(unsigned kind, int slot) OP1F_NAMED("save_mod_note_slot");
extern "C" int save_mod_last_slot(unsigned kind) OP1F_NAMED("save_mod_last_slot");

#ifndef SAVE_MOD_HOST
typedef int (*FileSizeFn)(const char* path);
typedef int (*MakeFoldersFn)(const char* path);
typedef int (*OpenFn)(const char* path, const char* mode);
typedef int (*ReadFn)(void* buffer, u32 size, u32 count, int handle);
typedef int (*WriteFn)(const void* data, u32 size, u32 count, int handle);
typedef void (*CloseFn)(int handle);
typedef int (*RenameFn)(const char* from, const char* to);
typedef int (*RemoveFn)(const char* path);
typedef int (*TapeNowFn)(void);
#define STOCK_FILE_SIZE ((FileSizeFn)0x8c051f9cu)
#define STOCK_MAKE_FOLDERS ((MakeFoldersFn)0x8c05206cu)
#define STOCK_OPEN ((OpenFn)0x8fcba988u)
#define STOCK_READ ((ReadFn)0x8fcba954u)
#define STOCK_WRITE ((WriteFn)0x8fcba8c0u)
#define STOCK_CLOSE ((CloseFn)0x8fcba8acu)
#define STOCK_RENAME ((RenameFn)0x8c051f88u)
#define STOCK_REMOVE ((RemoveFn)0x8fcbefb4u)
#define STOCK_TAPE_NOW ((TapeNowFn)0x8fc219a8u)

#if TAPE_PLAN_RESTORE
typedef void (*JobFn)(u32 arg);
typedef void (*PostFn)(u32 arg, u32 flag, JobFn job);
typedef void (*JsonCtorFn)(void* value, int kind);
typedef void (*JsonDtorFn)(void* value);
typedef int (*JsonReadFileFn)(const char* path, void* document);
typedef int (*JsonHasFn)(const void* value, const char* key);
typedef const void* (*JsonGetFn)(const void* value, const char* key);
typedef void (*StoreFn)(int slot, const void* sound);
typedef void (*PutFn)(void* record, int slot, const void* sound, int flag);
typedef void (*SampleReadFn)(int slot);
typedef void (*AskApplyFn)(u32 slot);
typedef void (*WakeFn)(void);
struct FwString;
typedef void (*ListLoadFn)(int slot, const FwString* path);
typedef void* (*JsonPlaceFn)(void* value, const char* key);
typedef u32 (*JsonAssignFn)(void* to, const void* from);
#define STOCK_POST ((PostFn)0x8d4eb734u)
#define STOCK_JSON_CTOR ((JsonCtorFn)0x8c085ba8u)
#define STOCK_JSON_DTOR ((JsonDtorFn)0x8c0844e0u)
#define STOCK_JSON_READ_FILE ((JsonReadFileFn)0x8c0534d0u)
#define STOCK_JSON_HAS ((JsonHasFn)0x8c085068u)
#define STOCK_JSON_GET ((JsonGetFn)0x8c084f74u)
// Each by its kind, 0 synth and 1 drum. Written as code, not as tables: a table of addresses made pointers would be
// set by code at the start, which a pack has none of.
#define STOCK_STORE(kind) ((kind) ? (StoreFn)0x8d4fe0c8u : (StoreFn)0x8d4fdff4u)
#define STOCK_PUT(kind) ((kind) ? (PutFn)0x8d4f6748u : (PutFn)0x8d4f6c3cu)
#define STOCK_SAMPLE_READ(kind) ((kind) ? (SampleReadFn)0x8d4f7628u : (SampleReadFn)0x8d4f7594u)
// The interface's own apply of a slot: a request (the slot, and a flag the interface takes), then its thread woken.
#define STOCK_ASK_APPLY(kind) ((kind) ? (AskApplyFn)0x8c0b1e30u : (AskApplyFn)0x8c0b1e4cu)
#define STOCK_WAKE_INTERFACE ((WakeFn)0x8c0b2530u)
#define STOCK_LIST_LOAD_SYNTH ((ListLoadFn)0x8d4eb200u)
#define STOCK_JSON_PLACE ((JsonPlaceFn)0x8c085e84u)
#define STOCK_JSON_ASSIGN ((JsonAssignFn)0x8c0845b8u)
#define RD32(a) (*(volatile u32*)(a))
#define RD8(a) (*(volatile unsigned char*)(a))
enum : u32 {
    ASKED_SYNTH = 0x8400dbccu,          // the interface's flag of a synth slot's apply asked, 0 once taken
    ASKED_DRUM = 0x8400dbcdu,           // the same for the drum
    INSTRUMENT_A = 0x11902da4u,         // the two words the interface holds to the kind (0 synth, 1 drum) before it
    INSTRUMENT_B = 0x84d21088u,         //   applies a slot
    CURRENT_SYNTH = 0x11904704u,        // the synth's current slot, 0 to 7
    CURRENT_DRUM = 0x11904708u,         // the drum's current slot
    TYPE_WORDS = 0x11904714u,           // v12: a word a synth slot, its engine's type; the factory sets it when it builds
};
enum { DSYNTH_TYPE = 12 };              // v12: the type word the firmware's factory writes for dsynth
#endif
#endif  // SAVE_MOD_HOST
#if TAPE_PLAN_RESTORE
static const u32 RECORDS[2] = { 0x080235dcu, 0x0802377cu };
enum { RECORD_BYTES = 52, RECORD_DOCUMENT = 8, JOB_FRAMES_MOST = 1200, JOB_FRAMES_GIVE_UP = 3600 };

// A text as the firmware's strings hold it (its C++ library's): a word the library keeps, sixteen bytes that hold a
// text of at most 15 bytes (or, with a room of 16 or more, a pointer to it), the size, the room.
struct FwString {
    u32 head;
    char text[16];
    u32 size, room;
};
static_assert(sizeof(FwString) == 28, "the firmware's string is 28 bytes");
#endif

using plan::Span;

enum { KINDS = 2, SLOTS = plan::SLOTS, TAPES = 8, TEXT_ROOM = 65536, CHUNK = 65536, CHUNK_SMALL = 32768,
       POLL_FRAMES = 30, PATH_ROOM = 64, LINES_MOST = 160, NAMES_SAID = 64, SETTLE_FRAMES = 60, NAME_ROOM = 32,
       ALL_SLOTS = 0xff,
       ACTIVITY_COOLDOWN_FRAMES = 60,   // v17c: ~1 s to wait after a user activity (slot change, mode switch) before the pre-fetch resumes
       BOOT_WAIT_FRAMES = 300 };    // v17b: ~5 s of wait before the boot back_begin, to let the firmware finish loading drum samples (a read_whole() competing with those yaffs reads is what spikes a single frame to ~250 ms)

static const char LOG_FILE[] = "op1f/save_mod_slots.cpp";   // the log shows "save_mod_slots"
static const char* const KIND_NAME[2] = { "synth", "drum" };
static const char* const UNIT_FILE[2] = { "user/synth_slots.json", "user/drum_slots.json" };
static const char* const UNIT_AUDIO[2] = { "user/audio/synth/", "user/audio/drum/" };
static const char* const SLOTS_NAME[2] = { "synth_slots.json", "drum_slots.json" };
static const char FOLDER_HEAD[] = "user/pf/save-mod/tape-";   // and the tape's number, 1 to 8, and a slash. From v14, inside the pack's own folder, which does not show in the disk mode
static const char V13_FOLDER_HEAD[] = "user/pf/save-mod-tape-";   // v13 and earlier: the folder of the pack's card, moved into FOLDER_HEAD's at the first frame of v14
static const char TEMP_TEXT[] = "tmp/save_mod_slots.part";
static const char TEMP_RAW[] = "tmp/save_mod_raw.part";
static const char TEMP_FOLDER[] = "tmp/";
static const char READ_MODE[] = "rb";
static const char WRITE_MODE[] = "w+b";
static const char OLD[] = "old_";
static const char SOUNDS_PATH[] = "user/pf/.sounds";      // the base's file of the slots' values (v11)
static const char PRESET_HEAD[] = "tmp/smod_";            // + the slot + ".json": a sound put back through the list
static const char ORIGINAL_FOLDER[] = "original_folder";
static_assert(sizeof PRESET_HEAD - 1 + 1 + sizeof ".json" - 1 <= 15, "the path of a preset put back is kept inside its string");

// What the pack is doing, one thing at a time.
enum Work {
    IDLE,
    TAKE_COPY,                                            // a changed slot's sample copied into the tape's folder
    TAKE_WRITE,                                           // then the tape's file of that kind written
#if TAPE_PLAN_RESTORE
    BACK_COPY,                                            // the put-back: the tape's samples copied into user/audio/
    BACK_WAIT,                                            // the worker's job posted, its end waited for
#endif
};

// A copy of one file into another, a chunk a frame.
struct Copy {
    int from, to;                                         // the handles, -1 when not open
    int size;
    u32 done;
    u32 step;                                             // the bytes a frame
    char source[PATH_ROOM], target[PATH_ROOM];
};

static char unit_text[TEXT_ROOM];                         // the unit's file of a kind, as last read
static char tape_text[TEXT_ROOM];                         // the tape's file of a kind
static char chunk[CHUNK];

static struct {
    u32 started, lines;
    int tape;                                             // the tape the slots are taken for: 0 to 7, -1 for none
    u32 known[KINDS];                                     // the baseline holds this kind's slots
    u32 base_hash[KINDS][SLOTS];                          // each slot's object as last taken or found
    int base_size[KINDS][SLOTS];                          // each slot's sample's size as last taken or found, -1 none
    u32 poll_frames, poll_kind;
    u32 pending_load, pending_made;                       // a load told and not handled yet
    u32 flush;                                            // kinds still to be read for the tape before the load
    u32 settle;                                           // frames to wait before the baseline is read again
    Work work;
    u32 kind;                                             // of the work under way
    u32 mask;                                             // its slots
    u32 sample_mask;                                      // its slots whose sample is to be copied
    u32 slot;                                             // the slot whose sample is being copied
    u32 unit_bytes;
    Span unit_slots[SLOTS];
    int unit_sizes[SLOTS];
    Span unit_values[SLOTS];                              // v11: each synth slot's values in the base's file, in `chunk`
    u32 values_said;
    Copy copy;
    u32 taken, refused, named, no_sample_said;            // counts for the lines
    u32 check_whole;                                      // the tape's folder to be looked at: does it hold all sixteen?
    u32 whole_kinds;                                      // kinds still to be taken whole (bit 0 synth, bit 1 drum)
    u32 whole_taking;                                     // the work under way takes a kind whole
#if TAPE_PLAN_RESTORE
    u32 back_kind;                                        // the kind the put-back is at
    u32 wait_frames;
    u32 back_again;                                       // a put-back given up for the disk mode, to begin again
    u32 worker_lost;                                      // a job the worker never ran: nothing more is posted
    u32 to_apply[KINDS];                                  // slots put back whose engine has not taken them yet
    u32 list_mask;                                        // v11: the slots put back through the list's job
    Span back_slots[SLOTS];                               // v11: the tape's objects of the put-back, in tape_text
    u32 asked;                                            // 1 + the kind of an ask the interface has not taken yet
    u32 asked_frames, applied;
    u32 pending_mask[KINDS];                              // v17: slots that differ from the unit's and wait for the owner to select them for restore
    u32 chain_kinds;                                      // v17: 1 when back_kind_done should chain to the other kind (boot and tape switch), 0 for a single-slot restore from apply_frame
    int noted_slot[KINDS];                                // v17: the last slot save_mod_note_slot was told for each kind (-1 for none); avoids a cross-file call every frame
    u32 activity_cooldown;                                // v17c: frames remaining before pre-fetch can run after a detected user activity (slot change). At 0 and pending non-empty, pre-fetch triggers at the next IDLE frame — so after a tape switch (no activity yet), pre-fetch kicks in right after the SETTLE period, 2-3 s earlier than v17b.
    u32 boot_wait;                                        // v17b: frames left before the boot back_begin runs, to avoid competing with the firmware's drum sample loads
    u32 chain_drum_next;                                  // v17b: 1 when back_begin(1) should run at the NEXT frame (lissage: synth finished this frame, drum on the next, not both in one)
#endif
} p;

#if TAPE_PLAN_RESTORE
// Shared with the worker's job: written before the post, read by the job; the job's answer read after `job_done`.
static char job_path[PATH_ROOM];
static volatile u32 job_done;
static volatile int job_answer;
static u32 job_doc[4];                                     // the job's JSON value: 12 bytes the firmware's, 16 kept
#endif

// ---------------------------------------------------------------- lines

static void say(int level, int line, const char* format, int a = 0, int b = 0, int c = 0) {
    if (p.lines >= (u32)LINES_MOST) return;
    ++p.lines;
    op1f_log(level, LOG_FILE, line, format, a, b, c);
}

static void say_text(int level, int line, const char* format, const char* text, int a = 0, int b = 0, int c = 0) {
    if (p.lines >= (u32)LINES_MOST) return;
    ++p.lines;
    op1f_log(level, LOG_FILE, line, format, text, a, b, c);
}

#if TAPE_PLAN_RESTORE
static void say_name(int level, int line, const char* format, const char* text, int a, int b, const char* name) {
    if (p.lines >= (u32)LINES_MOST) return;
    ++p.lines;
    op1f_log(level, LOG_FILE, line, format, text, a, b, name);
}
#endif

// ---------------------------------------------------------------- paths

static u32 put(char* out, u32 at, const char* text) {
    while (*text && at + 1 < (u32)PATH_ROOM) out[at++] = *text++;
    out[at] = 0;
    return at;
}

static u32 put_digit(char* out, u32 at, u32 digit) {
    if (at + 1 < (u32)PATH_ROOM) out[at++] = (char)('0' + digit);
    out[at] = 0;
    return at;
}

// user/pf/save-mod/tape-<tape + 1>/
static u32 folder_path(char* out, int tape) {
    u32 at = put(out, 0, FOLDER_HEAD);
    at = put_digit(out, at, (u32)tape + 1u);
    return put(out, at, "/");
}

static void tape_slots_path(char* out, int tape, u32 kind, const char* before = "") {
    u32 at = folder_path(out, tape);
    at = put(out, at, before);
    put(out, at, SLOTS_NAME[kind]);
}

// <kind>_<slot>.raw, in a folder (the unit's user/audio/<kind>/, or the tape's), behind `before`.
static void raw_name(char* out, u32 at, u32 kind, u32 slot) {
    at = put(out, at, KIND_NAME[kind]);
    at = put(out, at, "_");
    at = put_digit(out, at, slot);
    put(out, at, ".raw");
}

static void unit_raw_path(char* out, u32 kind, u32 slot) { raw_name(out, put(out, 0, UNIT_AUDIO[kind]), kind, slot); }

static void tape_raw_path(char* out, int tape, u32 kind, u32 slot, const char* before = "") {
    raw_name(out, put(out, folder_path(out, tape), before), kind, slot);
}

// ---------------------------------------------------------------- files

// A whole file into a buffer, and a zero behind it. Its bytes, -1 for no file, -2 for one too large, -3 for a read
// that failed.
static int read_whole(const char* path, char* into, u32 room) {
    int size = STOCK_FILE_SIZE(path);
    if (size < 0) return -1;
    if ((u32)size + 1u > room) return -2;
    int handle = STOCK_OPEN(path, READ_MODE);
    if (handle < 0) return -3;
    int got = size ? STOCK_READ(into, 1, (u32)size, handle) : 0;
    STOCK_CLOSE(handle);
    if (got != size) return -3;
    into[size] = 0;
    return size;
}

// The end of a write through a temporary file: closed, renamed over the target, held by the target's size.
static int land(int handle, const char* temporary, const char* target, int bytes) {
    STOCK_CLOSE(handle);
    if (!STOCK_RENAME(temporary, target)) { STOCK_REMOVE(temporary); return 0; }
    if (STOCK_FILE_SIZE(target) != bytes) return 0;
    return 1;
}

// The pieces of a tape's file, written into an open temporary file.
struct PieceWriter {
    int handle;
    int bytes;
    int operator()(const char* piece, u32 n) {
        if (n && STOCK_WRITE(piece, 1, n, handle) != (int)n) return 0;
        bytes += (int)n;
        return 1;
    }
};

static void copy_drop(Copy* c) {
    if (c->from >= 0) STOCK_CLOSE(c->from);
    if (c->to >= 0) STOCK_CLOSE(c->to);
    c->from = -1;
    c->to = -1;
    STOCK_REMOVE(TEMP_RAW);
}

// Opens a copy. 1 when it is under way, 0 when it could not begin (no source, or a file that would not open).
static int copy_begin(Copy* c, const char* source, const char* target, const char* target_folder, u32 step) {
    c->from = -1;
    c->to = -1;
    c->done = 0;
    c->step = step;
    put(c->source, 0, source);
    put(c->target, 0, target);
    c->size = STOCK_FILE_SIZE(source);
    if (c->size < 0) return 0;
    STOCK_MAKE_FOLDERS(TEMP_FOLDER);
    STOCK_MAKE_FOLDERS(target_folder);
    c->from = STOCK_OPEN(source, READ_MODE);
    if (c->from < 0) { copy_drop(c); return 0; }
    c->to = STOCK_OPEN(TEMP_RAW, WRITE_MODE);
    if (c->to < 0) { copy_drop(c); return 0; }
    return 1;
}

// One chunk of a copy. 1 while it goes on, 2 when it landed, 0 when it failed (nothing of the target changed then).
static int copy_step(Copy* c) {
    u32 left = (u32)c->size - c->done;
    u32 n = left < c->step ? left : c->step;
    if (n) {
        if (STOCK_READ(chunk, 1, n, c->from) != (int)n || STOCK_WRITE(chunk, 1, n, c->to) != (int)n) { copy_drop(c); return 0; }
        c->done += n;
        if (c->done < (u32)c->size) return 1;
    }
    STOCK_CLOSE(c->from);
    c->from = -1;
    if (STOCK_FILE_SIZE(c->source) != c->size) { copy_drop(c); return 0; }   // the unit wrote it in the meantime
    int handle = c->to;
    c->to = -1;
    return land(handle, TEMP_RAW, c->target, c->size) ? 2 : 0;
}

// ---------------------------------------------------------------- the unit's slots

// v11: the base's values of each synth slot that plays no sampler, from user/pf/.sounds read into `chunk`: the span
// of the row's `values` when its mark is the sound now on the slot (unit_text), else none. The drum's slots and the
// synth sampler's are put back the way the base does not see, so their values are not taken.
static void read_values(u32 kind) {
    for (u32 k = 0; k < (u32)SLOTS; ++k) { p.unit_values[k].at = 0; p.unit_values[k].end = 0; }
    if (kind != 0 || !TAPE_PLAN_RESTORE) return;          // version 7 takes the slots as it always did
    int got = read_whole(SOUNDS_PATH, chunk, sizeof chunk);
    if (got < 0) {
        if (got != -1 && p.values_said < 4u) {
            ++p.values_said;
            say(2, 28, "save_mod_slots: the base's file of the slots' values is not read (%d): no value of a pack taken", got);
        }
        return;
    }
    for (u32 k = 0; k < (u32)SLOTS; ++k) {
        char type[plan::TYPE_ROOM];
        plan::member_text(unit_text, p.unit_slots[k], "type", type);
        if (plan::has_sample(0, type)) continue;
        Span values, name, mark_type;
        if (!plan::sounds_row(chunk, (u32)got, 0, (int)k, &values, &name, &mark_type)) continue;
        if (!plan::mark_matches(unit_text, p.unit_slots[k], chunk, name, mark_type)) continue;   // another sound's: let go
        if (plan::has_inner(chunk, values)) p.unit_values[k] = values;
    }
}

// The unit's file of a kind read into unit_text, its slots found, their samples' sizes, and (v11) the base's values of
// its synth slots. 1, or 0 when it could not be read as eight slots.
static int read_unit(u32 kind) {
    int got = read_whole(UNIT_FILE[kind], unit_text, sizeof unit_text);
    if (got < 0 || !plan::array_slots(unit_text, (u32)got, p.unit_slots)) {
        if (!p.refused) say_text(2, 1, "save_mod_slots: %s is not read as eight slots (%d): nothing taken from it", UNIT_FILE[kind], got);
        ++p.refused;
        return 0;
    }
    p.unit_bytes = (u32)got;
    char path[PATH_ROOM];
    for (u32 k = 0; k < (u32)SLOTS; ++k) {
        char type[plan::TYPE_ROOM];
        plan::member_text(unit_text, p.unit_slots[k], "type", type);
        if (plan::has_sample(kind, type)) {
            unit_raw_path(path, kind, k);
            p.unit_sizes[k] = STOCK_FILE_SIZE(path);
            if (p.unit_sizes[k] < 0 && p.no_sample_said < 16u) {
                ++p.no_sample_said;
                say_text(2, 24, "save_mod_slots: %s slot %d plays a sampler, and its sample in user/audio/ is not there (%d)", KIND_NAME[kind], (int)k + 1, p.unit_sizes[k]);
            }
        } else {
            p.unit_sizes[k] = -1;
        }
    }
    read_values(kind);
    return 1;
}

// A slot's hash: its object, and the base's values of it (v11), as the tape's file would hold them.
static u32 slot_hash(u32 k) {
    return plan::merged_hash(unit_text, p.unit_slots[k], chunk, p.unit_values[k]);
}

static void baseline(u32 kind) {
    if (!read_unit(kind)) { p.known[kind] = 0; return; }
    for (u32 k = 0; k < (u32)SLOTS; ++k) {
        p.base_hash[kind][k] = slot_hash(k);
        p.base_size[kind][k] = p.unit_sizes[k];
    }
    p.known[kind] = 1;
}

// ---------------------------------------------------------------- taking a tape's slots

static void take_next_sample();

// Reads the unit's file of a kind and takes the slots that changed since the baseline.
static void poll(u32 kind) {
    if (p.tape < 0 || !p.known[kind]) { baseline(kind); return; }
    if (!read_unit(kind)) return;
    u32 mask = 0, samples = 0;
    for (u32 k = 0; k < (u32)SLOTS; ++k) {
        int changed = slot_hash(k) != p.base_hash[kind][k];
        int sample_changed = p.unit_sizes[k] >= 0 && p.unit_sizes[k] != p.base_size[kind][k];
        if (changed || sample_changed) {
            mask |= 1u << k;
            if (p.unit_sizes[k] >= 0) samples |= 1u << k;
        }
    }
    if (!mask) return;
    p.kind = kind;
    p.mask = mask;
    p.sample_mask = samples;
    p.slot = 0;
    p.work = TAKE_COPY;
    take_next_sample();
}

static void take_write();

// The next sample of the slots taken, or the tape's file when none is left.
static void take_next_sample() {
    char from[PATH_ROOM], to[PATH_ROOM], folder[PATH_ROOM];
    while (p.slot < (u32)SLOTS) {
        u32 k = p.slot;
        if ((p.sample_mask >> k) & 1u) {
            unit_raw_path(from, p.kind, k);
            tape_raw_path(to, p.tape, p.kind, k);
            folder_path(folder, p.tape);
            if (copy_begin(&p.copy, from, to, folder, p.whole_taking ? (u32)CHUNK : (u32)CHUNK_SMALL)) return;   // a chunk a frame from the next
            say_text(2, 2, "save_mod_slots: the sample of %s slot %d could not be copied: the slot is not taken", KIND_NAME[p.kind], (int)k + 1);
            p.mask &= ~(1u << k);
        }
        ++p.slot;
    }
    p.work = TAKE_WRITE;
}

static void take_frame() {
    int step = copy_step(&p.copy);
    if (step == 1) return;
    if (step == 0) {
        say_text(2, 3, "save_mod_slots: the sample of %s slot %d did not land in the tape's folder: the slot is not taken",
                 KIND_NAME[p.kind], (int)p.slot + 1);
        p.mask &= ~(1u << p.slot);
    }
    ++p.slot;
    take_next_sample();
}

// The tape's file of the kind written anew: the slots taken from the unit's file, the others as the tape kept them.
static void take_write() {
    p.work = IDLE;
    u32 whole = p.whole_taking;
    p.whole_taking = 0;
    if (!p.mask) return;
    char path[PATH_ROOM], folder[PATH_ROOM];
    read_values(p.kind);                                  // v11: `chunk` held the samples' copies since the poll
    tape_slots_path(path, p.tape, p.kind);
    Span kept_slots[SLOTS];
    u32 kept = 0, ignored = 0;
    int got = read_whole(path, tape_text, sizeof tape_text);
    if (got >= 0 && plan::object_slots(tape_text, (u32)got, kept_slots, &ignored)) {
        for (u32 k = 0; k < (u32)SLOTS; ++k) if (kept_slots[k].end) kept |= 1u << k;
        if (ignored) say_text(2, 4, "save_mod_slots: the %s file of tape %d names %d member(s) that are no slot: left out when it is written", KIND_NAME[p.kind], p.tape + 1, (int)ignored);
    } else if (got >= 0 || got == -2) {
        say_text(2, 5, "save_mod_slots: the %s file of tape %d is not a JSON object of slots (%d): it is not written over", KIND_NAME[p.kind], p.tape + 1, got);
        return;
    }
    folder_path(folder, p.tape);
    STOCK_MAKE_FOLDERS(TEMP_FOLDER);
    STOCK_MAKE_FOLDERS(folder);
    int handle = STOCK_OPEN(TEMP_TEXT, WRITE_MODE);
    if (handle < 0) { say(2, 6, "save_mod_slots: the temporary file could not be opened (%d)", handle); return; }
    PieceWriter w;
    w.handle = handle;
    w.bytes = 0;
    if (!plan::tape_text(unit_text, p.unit_slots, p.mask, tape_text, kept_slots, kept & ~p.mask, w, chunk, p.unit_values)) {
        STOCK_CLOSE(handle);
        STOCK_REMOVE(TEMP_TEXT);
        say_text(2, 7, "save_mod_slots: the %s file of tape %d was not written whole: it is left as it was", KIND_NAME[p.kind], p.tape + 1);
        return;
    }
    if (!land(handle, TEMP_TEXT, path, w.bytes)) {
        say_text(2, 8, "save_mod_slots: the %s file of tape %d did not land (%d bytes): it is left as it was", KIND_NAME[p.kind], p.tape + 1, w.bytes);
        return;
    }
    for (u32 k = 0; k < (u32)SLOTS; ++k)
        if ((p.mask >> k) & 1u) {
            p.base_hash[p.kind][k] = slot_hash(k);
            p.base_size[p.kind][k] = p.unit_sizes[k];
        }
    if (whole && p.mask == (u32)ALL_SLOTS)
        say_text(3, 23, "save_mod_slots: all eight %s slots kept with tape %d from now on", KIND_NAME[p.kind], p.tape + 1);
    ++p.taken;
    if (p.taken <= 16u && !whole) say_text(3, 9, "save_mod_slots: %s slots of tape %d written, mask 0x%02x (bit 0 slot 1)", KIND_NAME[p.kind], p.tape + 1, (int)p.mask);
}

// ---------------------------------------------------------------- a whole set

// The kinds the tape's folder does not hold whole (bit 0 synth, bit 1 drum): a file missing or of another form, a slot
// missing, or a sampler slot whose sample is not there.
static u32 missing_kinds(int tape) {
    u32 kinds = 0;
    char path[PATH_ROOM];
    for (u32 kind = 0; kind < (u32)KINDS; ++kind) {
        tape_slots_path(path, tape, kind);
        int got = read_whole(path, tape_text, sizeof tape_text);
        Span slots[SLOTS];
        u32 ignored = 0;
        if (got < 0 || !plan::object_slots(tape_text, (u32)got, slots, &ignored)) { kinds |= 1u << kind; continue; }
        for (u32 k = 0; k < (u32)SLOTS; ++k) {
            char type[plan::TYPE_ROOM];
            if (!slots[k].end) { kinds |= 1u << kind; break; }
            plan::member_text(tape_text, slots[k], "type", type);
            if (!plan::has_sample(kind, type)) continue;
            tape_raw_path(path, tape, kind, k);
            if (STOCK_FILE_SIZE(path) < 0) { kinds |= 1u << kind; break; }
        }
    }
    return kinds;
}

// All eight slots of a kind taken as the unit has them, with their samples.
static void take_whole(u32 kind) {
    if (!read_unit(kind)) return;
    u32 samples = 0;
    for (u32 k = 0; k < (u32)SLOTS; ++k) {
        // A baseline that differs from the unit: a slot the set fails to take is taken at the next poll.
        p.base_hash[kind][k] = slot_hash(k) ^ 1u;
        p.base_size[kind][k] = -2;
        if (p.unit_sizes[k] >= 0) samples |= 1u << k;
    }
    p.known[kind] = 1;
    p.kind = kind;
    p.mask = (u32)ALL_SLOTS;
    p.sample_mask = samples;
    p.slot = 0;
    p.whole_taking = 1;
    u32 count = 0;
    for (u32 k = 0; k < (u32)SLOTS; ++k) count += (samples >> k) & 1u;
    say_text(3, 25, "save_mod_slots: all eight %s slots of tape %d to be taken, %d with a sample", KIND_NAME[kind], p.tape + 1, (int)count);
    p.work = TAKE_COPY;
    take_next_sample();
}

// ---------------------------------------------------------------- a tape the unit made

// The folder of a tape the unit just made held a tape that is gone: each of its files renamed old_<name>.
static void made(int tape) {
    char from[PATH_ROOM], to[PATH_ROOM];
    u32 moved = 0;
    for (u32 kind = 0; kind < (u32)KINDS; ++kind) {
        tape_slots_path(from, tape, kind);
        tape_slots_path(to, tape, kind, OLD);
        if (STOCK_FILE_SIZE(from) >= 0 && STOCK_RENAME(from, to)) ++moved;
        for (u32 k = 0; k < (u32)SLOTS; ++k) {
            tape_raw_path(from, tape, kind, k);
            tape_raw_path(to, tape, kind, k, OLD);
            if (STOCK_FILE_SIZE(from) >= 0 && STOCK_RENAME(from, to)) ++moved;
        }
    }
    if (moved) say(3, 10, "save_mod_slots: tape %d is a new tape or a copy: %d file(s) of its folder renamed old_", tape + 1, (int)moved);
}

#if TAPE_PLAN_RESTORE
// ---------------------------------------------------------------- putting a tape's slots back (version 6)

// On the firmware's worker: each slot of the mask put on, from the tape's file at job_path. The arg holds the kind
// (bit 0), the slots (bits 8 to 15), the slots whose sample is read back (bits 16 to 23), and (v11) the slots the
// list's jobs put back before this one ran (bits 24 to 31): each is given back its original_folder, which the list's
// job set to the folder of the file it read, and written again into the unit's file.
static void back_job(u32 arg) {
    u32 kind = arg & 1u, mask = (arg >> 8) & 0xffu, samples = (arg >> 16) & 0xffu, listed = (arg >> 24) & 0xffu;
    int put_on = 0;
    STOCK_JSON_CTOR(job_doc, 0);
    if (STOCK_JSON_READ_FILE(job_path, job_doc)) {
        char key[2];
        key[1] = 0;
        for (u32 k = 0; k < (u32)SLOTS; ++k) {
            if (!(((mask | listed) >> k) & 1u)) continue;
            key[0] = (char)('0' + k);
            if (!STOCK_JSON_HAS(job_doc, key)) continue;
            const void* sound = STOCK_JSON_GET(job_doc, key);
            void* record = (void*)(unsigned long)(RECORDS[kind] + (u32)RECORD_BYTES * k);
            if ((listed >> k) & 1u) {
                if (STOCK_JSON_HAS(sound, ORIGINAL_FOLDER)) {
                    void* document = (char*)record + RECORD_DOCUMENT;
                    STOCK_JSON_ASSIGN(STOCK_JSON_PLACE(document, ORIGINAL_FOLDER), STOCK_JSON_GET(sound, ORIGINAL_FOLDER));
                    STOCK_STORE(kind)((int)k, document);
                }
                ++put_on;
                continue;
            }
            STOCK_STORE(kind)((int)k, sound);
            STOCK_PUT(kind)(record, (int)k, sound, 0);
            if ((samples >> k) & 1u) STOCK_SAMPLE_READ(kind)((int)k);
            ++put_on;
        }
    } else {
        put_on = -1;
    }
    STOCK_JSON_DTOR(job_doc);
    job_answer = put_on;
    asm volatile("" : : : "memory");
    job_done = 1;
}

static void back_next_sample();

// v17 (save mod beta): the put-back of one kind, limited to the slots the owner is deemed to be
// about to play. `scan_mask` names those slots (bits 0..7, bit k for slot k+1); every slot that
// differs from the unit's and is NOT in scan_mask is dropped into p.pending_mask[kind] for a later
// on-demand restore from apply_frame when the owner actually selects it. In version 16 and before,
// this function was called with every slot by design (scan_mask effectively ALL_SLOTS), which piled
// list_presets() + list_loads() + STOCK_POST() in a single frame and stole the audio for 251 ms.
static void back_begin_with_mask(u32 kind, u32 scan_mask) {
    p.back_kind = kind;
    char path[PATH_ROOM];
    tape_slots_path(path, p.tape, kind);
    int got = read_whole(path, tape_text, sizeof tape_text);
    Span tape_slots[SLOTS];
    u32 ignored = 0;
    p.mask = 0;
    p.sample_mask = 0;
    if (got == -1) {                                      // the tape keeps none of this kind: nothing to restore
        p.pending_mask[kind] = 0;
        return;
    }
    if (got < 0 || !plan::object_slots(tape_text, (u32)got, tape_slots, &ignored)) {
        say_text(2, 11, "save_mod_slots: the %s file of tape %d is not a JSON object of slots (%d): nothing put back", KIND_NAME[kind], p.tape + 1, got);
        p.pending_mask[kind] = 0;
        return;
    }
    if (ignored) say_text(2, 12, "save_mod_slots: the %s file of tape %d names %d member(s) that are no slot: ignored", KIND_NAME[kind], p.tape + 1, (int)ignored);
    if (!read_unit(kind)) { p.pending_mask[kind] = 0; return; }
    p.list_mask = 0;
    u32 full_mask = 0;                                    // v17: every slot that differs, whether in scan_mask or not
    char raw[PATH_ROOM];
    for (u32 k = 0; k < (u32)SLOTS; ++k) {
        p.back_slots[k] = tape_slots[k];
        if (!tape_slots[k].end) continue;
        char type[plan::TYPE_ROOM];
        if (!plan::member_text(tape_text, tape_slots[k], "type", type)) {
            say_text(2, 13, "save_mod_slots: %s slot %d of tape %d has no type: not put back", KIND_NAME[kind], (int)k + 1, p.tape + 1);
            continue;
        }
        int sample = plan::has_sample(kind, type);
        int tape_size = -1;
        if (sample) {
            tape_raw_path(raw, p.tape, kind, k);
            tape_size = STOCK_FILE_SIZE(raw);
            if (tape_size < 0) {
                say_text(2, 14, "save_mod_slots: %s slot %d of tape %d has no sample in the tape's folder: not put back", KIND_NAME[kind], (int)k + 1, p.tape + 1);
                continue;
            }
        }
        if (plan::merged_same(tape_text, tape_slots[k], unit_text, p.unit_slots[k], chunk, p.unit_values[k]) &&
            (!sample || tape_size == p.unit_sizes[k])) continue;
        full_mask |= 1u << k;
        if (!((scan_mask >> k) & 1u)) continue;           // v17: deferred to pending_mask
        p.mask |= 1u << k;
        if (sample) p.sample_mask |= 1u << k;
        else if (kind == 0) p.list_mask |= 1u << k;       // v11: through the list's job, which the base watches
        if (p.named < (u32)NAMES_SAID) {
            ++p.named;
            char name[NAME_ROOM];
            if (!plan::member_text(tape_text, tape_slots[k], "name", name, sizeof name)) put(name, 0, "?");
            say_name(3, 22, "save_mod_slots: %s slot %d of tape %d to be put back: '%s'", KIND_NAME[kind], (int)k + 1, p.tape + 1, name);
        }
    }
    // Slots that differ but were not named in scan_mask wait for the owner.
    p.pending_mask[kind] = full_mask & ~scan_mask;
    if (!p.mask) return;
    put(job_path, 0, path);
    p.slot = 0;
    p.work = BACK_COPY;
    back_next_sample();
}

// v17: the lazy put-back for a tape load or a tape switch. Pre-loads only the slot the owner was
// last on (save-mod.cpp keeps save_mod.last_slot_{synth,drum} in the tape's member); the others go
// into p.pending_mask. The owner meets the slot they left on in ~500 ms, the seven others in a
// few hundred ms each as they select them.
static void back_begin(u32 kind) {
    int hint = save_mod_last_slot(kind);
    u32 scan_mask = (hint >= 0 && hint < (int)SLOTS) ? (1u << (u32)hint) : 0u;
    back_begin_with_mask(kind, scan_mask);
}

static void back_post();

static void back_next_sample() {
    char from[PATH_ROOM], to[PATH_ROOM];
    while (p.slot < (u32)SLOTS) {
        u32 k = p.slot;
        if ((p.sample_mask >> k) & 1u) {
            tape_raw_path(from, p.tape, p.back_kind, k);
            unit_raw_path(to, p.back_kind, k);
            if (copy_begin(&p.copy, from, to, UNIT_AUDIO[p.back_kind], (u32)CHUNK)) return;
            say_text(2, 15, "save_mod_slots: the sample of %s slot %d of tape %d could not be copied: the slot is not put back", KIND_NAME[p.back_kind], (int)k + 1, p.tape + 1);
            p.mask &= ~(1u << k);
            p.sample_mask &= ~(1u << k);
        }
        ++p.slot;
    }
    back_post();
}

static void back_copy_frame() {
    int step = copy_step(&p.copy);
    if (step == 1) return;
    if (step == 0) {
        say_text(2, 16, "save_mod_slots: the sample of %s slot %d of tape %d did not land in user/audio/: the slot is not put back", KIND_NAME[p.back_kind], (int)p.slot + 1, p.tape + 1);
        p.mask &= ~(1u << p.slot);
        p.sample_mask &= ~(1u << p.slot);
    }
    ++p.slot;
    back_next_sample();
}

static void back_kind_done();

// v11: tmp/smod_<slot>.json, the path of a sound put back through the list's job.
static u32 preset_path(char* out, u32 slot) {
    u32 at = put(out, 0, PRESET_HEAD);
    at = put_digit(out, at, slot);
    return put(out, at, ".json");
}

// v11: the tape's object of each slot to go through the list's job written into a file of its own, as a preset the
// list would read; a slot whose file did not land is not put back.
static void list_presets() {
    char path[PATH_ROOM];
    STOCK_MAKE_FOLDERS(TEMP_FOLDER);
    for (u32 k = 0; k < (u32)SLOTS; ++k) {
        if (!((p.list_mask >> k) & 1u)) continue;
        preset_path(path, k);
        Span s = p.back_slots[k];
        int handle = STOCK_OPEN(TEMP_TEXT, WRITE_MODE);
        int ok = handle >= 0 && STOCK_WRITE(tape_text + s.at, 1, s.end - s.at, handle) == (int)(s.end - s.at);
        if (handle >= 0) {
            if (!ok) { STOCK_CLOSE(handle); STOCK_REMOVE(TEMP_TEXT); }
            else ok = land(handle, TEMP_TEXT, path, (int)(s.end - s.at));
        }
        if (!ok) {
            say_text(2, 29, "save_mod_slots: the sound of %s slot %d of tape %d could not be written for the list: the slot is not put back", KIND_NAME[0], (int)k + 1, p.tape + 1);
            p.list_mask &= ~(1u << k);
            p.mask &= ~(1u << k);
        }
    }
}

// v11: the list's job asked for each such slot, as a pick in the list asks it, before the job of the others.
// v12: the slot's engine type word written to dsynth before the list job is asked; without it, the base's engines unit
// retires the ride set at L2 within a few frames, because the slot's type word is left as the engine before (the
// firmware's factory sets it, and the factory does not run until the interface applies the slot, which does not happen
// until the owner is on it). The firmware's own pick path writes it through ROOM_PICK(dsynth, slot); the list's job,
// which we use instead to stay inside level 7, does not. The firmware's factory, once it runs, writes the same value
// (the file's type is "dsynth" from the merge), so the write stays consistent, and no audio code reads another type
// before the engine's voices are in place (the base's op1f_engine_built swap_in at the apply holds the synth's voices).
static void list_loads() {
    static FwString text;
    for (u32 k = 0; k < (u32)SLOTS; ++k) {
        if (!((p.list_mask >> k) & 1u)) continue;
        text.head = 0;
        u32 n = preset_path(text.text, k);
        text.size = n;
        text.room = 15;
#ifndef SAVE_MOD_HOST
        *(volatile u32*)(unsigned long)(TYPE_WORDS + 4u * k) = (u32)DSYNTH_TYPE;   // v12: the base's slot_type == DSYNTH check
#endif
        STOCK_LIST_LOAD_SYNTH((int)k, &text);
    }
}

static void list_presets_off() {
    char path[PATH_ROOM];
    for (u32 k = 0; k < (u32)SLOTS; ++k)
        if ((p.list_mask >> k) & 1u) { preset_path(path, k); STOCK_REMOVE(path); }
}

static void back_post() {
    if (p.back_kind == 0 && p.list_mask && !p.worker_lost) list_presets();
    if (!p.mask || p.worker_lost) { back_kind_done(); return; }
    job_done = 0;
    job_answer = 0;
    asm volatile("" : : : "memory");
    if (p.back_kind == 0) list_loads();                    // into the worker's queue first: this kind's job runs after
    u32 others = p.mask & ~p.list_mask;
    STOCK_POST(p.back_kind | (others << 8) | (p.sample_mask << 16) | (p.list_mask << 24), 0, back_job);
    p.wait_frames = 0;
    p.work = BACK_WAIT;
}

static void back_wait_frame() {
    if (!job_done) {
        if (++p.wait_frames == (u32)JOB_FRAMES_MOST)
            say(1, 17, "save_mod_slots: the worker has not put tape %d's slots back after %d frames: still waiting", p.tape + 1, (int)JOB_FRAMES_MOST);
        if (p.wait_frames < (u32)JOB_FRAMES_GIVE_UP) return;
        // The job may still run some day: it keeps job_path and job_doc, so no other job is posted from now on.
        p.worker_lost = 1;
        p.back_kind = 1;
        say(1, 21, "save_mod_slots: the worker never ran tape %d's put-back: no slot is put back until the next start", p.tape + 1);
        back_kind_done();
        return;
    }
    if (p.back_kind == 0) list_presets_off();
    if (job_answer < 0) say_text(2, 18, "save_mod_slots: the worker could not read the %s file of tape %d: nothing put back", KIND_NAME[p.back_kind], p.tape + 1);
    else {
        u32 listed = 0;
        for (u32 k = 0; k < (u32)SLOTS; ++k) listed += (p.list_mask >> k) & 1u;
        say_text(3, 19, "save_mod_slots: %s: %d slot(s) of tape %d put back, %d through the sound list", KIND_NAME[p.back_kind], job_answer, p.tape + 1, (int)listed);
        p.to_apply[p.back_kind] |= p.mask;                // the engines take them through the interface (apply_frame)
    }
    p.list_mask = 0;
    back_kind_done();
}

static void back_kind_done() {
    p.work = IDLE;
    if (p.back_kind == 0 && p.chain_kinds) {              // v17: chain only at boot / tape switch, not for a single-slot lazy restore
        // v17b: defer back_begin(1) to the next frame instead of running it here, so that the two
        // reads of tape_text + user/*.json + user/pf/.sounds are spread over two frames rather
        // than piled in one (which is what caused the 258 ms single-frame spike v17 still showed).
        p.chain_drum_next = 1;
        return;
    }
    p.chain_kinds = 0;                                    // v17: a chain is one-shot
    p.chain_drum_next = 0;                                // v17b: cleared whenever the chain is done or skipped
    p.known[0] = 0;
    p.known[1] = 0;
    p.settle = SETTLE_FRAMES;                             // the unit's own writes of what was put on, then the baseline
}

// Each frame: a slot put back whose engine has not taken it, applied by the interface when the unit is on its
// instrument and the slot is the current one. One ask at a time: the next waits for the interface's flag.
//
// v17 additions:
//   - the slot the owner is on, for the instrument the unit shows, is noted to save-mod.cpp once a change (not every
//     frame: the cross-file call is kept to transitions). save-mod.cpp lands it in save_mod.last_slot_{synth,drum} of
//     the tape's member, so the next load of this tape can pre-load it alone;
//   - a slot the owner selects that is in p.pending_mask[kind] triggers a single-slot back_begin for that slot: the
//     seven other slots that differ from the unit's at the load stay deferred until the owner wants them, which keeps
//     the audio frames out of the one-shot pile-up of version 16.
static void apply_frame() {
    // v17: note the current slot to save-mod.cpp whenever the owner changed slot on the shown instrument.
    for (u32 kind = 0; kind < (u32)KINDS; ++kind) {
        int seen = -1;
        if (RD32(INSTRUMENT_A) == kind && RD32(INSTRUMENT_B) == kind) {
            u32 slot = RD32(kind ? CURRENT_DRUM : CURRENT_SYNTH);
            if (slot < (u32)SLOTS) seen = (int)slot;
        }
        if (seen != p.noted_slot[kind]) {
            p.noted_slot[kind] = seen;
            if (seen >= 0) save_mod_note_slot(kind, seen);   // -1 is not sent: the slot stays as it was on the tape
            // v17c: treat this as user activity — reload the cooldown so the background pre-fetch
            // pauses for a second, giving the owner room to react without the display thread being
            // busy with another slot's I/O.
            if (seen >= 0) p.activity_cooldown = (u32)ACTIVITY_COOLDOWN_FRAMES;
        }
    }
    if (p.work == BACK_WAIT) return;                      // v11: the list's jobs ask the interface themselves meanwhile
    if (p.asked) {
        u32 kind = p.asked - 1u;
        if (RD8(kind ? ASKED_DRUM : ASKED_SYNTH) == 0) { p.asked = 0; return; }
        if (++p.asked_frames >= 120u) {                   // two seconds: the interface let it go, or is busy
            p.asked = 0;
            say_text(2, 26, "save_mod_slots: the interface has not taken the ask for a %s slot after 120 frames", KIND_NAME[kind]);
        }
        return;
    }
    for (u32 kind = 0; kind < (u32)KINDS; ++kind) {
        if (!p.to_apply[kind]) continue;
        if (RD32(INSTRUMENT_A) != kind || RD32(INSTRUMENT_B) != kind) continue;
        u32 slot = RD32(kind ? CURRENT_DRUM : CURRENT_SYNTH);
        if (slot >= (u32)SLOTS || !((p.to_apply[kind] >> slot) & 1u)) continue;
        if (RD8(ASKED_SYNTH) != 0 || RD8(ASKED_DRUM) != 0) return;   // an ask of the unit's own is under way
        p.to_apply[kind] &= ~(1u << slot);
        STOCK_ASK_APPLY(kind)(slot);
        STOCK_WAKE_INTERFACE();
        p.asked = kind + 1u;
        p.asked_frames = 0;
        if (++p.applied <= 32u) say_text(3, 27, "save_mod_slots: %s slot %d asked of the interface: its engine takes the sound put back", KIND_NAME[kind], (int)slot + 1);
        return;
    }
    // v17: owner just selected a slot whose values were deferred at the load. Fire the single-slot restore here; it
    // runs on the display thread, spreads over BACK_COPY frames the usual way, and the engine applies at BACK_WAIT's
    // end through this same apply_frame on a later pass.
    if (p.work != IDLE) return;
    for (u32 kind = 0; kind < (u32)KINDS; ++kind) {
        if (!p.pending_mask[kind]) continue;
        if (RD32(INSTRUMENT_A) != kind || RD32(INSTRUMENT_B) != kind) continue;
        u32 slot = RD32(kind ? CURRENT_DRUM : CURRENT_SYNTH);
        if (slot >= (u32)SLOTS || !((p.pending_mask[kind] >> slot) & 1u)) continue;
        // chain_kinds stays 0: only this slot, not the other kind.
        back_begin_with_mask(kind, 1u << slot);
        if (p.work == IDLE) p.pending_mask[kind] &= ~(1u << slot);   // nothing to do (file gone, already matching): drop the bit
        return;
    }
}
#endif

// ---------------------------------------------------------------- a load

static void load() {
    int now = STOCK_TAPE_NOW();
    if (now < -1 || now >= (int)TAPES) now = -1;
    int before = p.tape;
    u32 was_made = p.pending_made;
    p.pending_load = 0;
    p.pending_made = 0;
    p.tape = now;
    p.known[0] = 0;
    p.known[1] = 0;
    p.whole_kinds = 0;                                    // a set still to take was the tape before's
    if (now < 0) return;
    p.check_whole = 1;                                    // after the put-back, when there is one
    if (was_made) { made(now); return; }
#if TAPE_PLAN_RESTORE
    if (now != before) {
        // v17: reset pending slots of the tape before, and ask back_kind_done to chain to the drum once synth is done.
        p.pending_mask[0] = 0;
        p.pending_mask[1] = 0;
        p.chain_kinds = 1;
        back_begin(0);
        if (p.work == IDLE) back_kind_done();
        return;
    }
#endif
    (void)before;
}

// ---------------------------------------------------------------- the frame

static void give_up() {
    if (p.work == TAKE_COPY
#if TAPE_PLAN_RESTORE
        || p.work == BACK_COPY
#endif
    ) copy_drop(&p.copy);
#if TAPE_PLAN_RESTORE
    if (p.work == BACK_COPY) p.back_again = 1;            // the put-back begun again once the disk mode closes
#endif
    if (p.whole_taking) { p.whole_taking = 0; p.check_whole = 1; }   // the set taken again once the disk mode closes
    p.work = IDLE;
}

// v14: move a tape's files from the v13 folder (user/pf/save-mod-tape-N/) into the v14 folder (user/pf/save-mod/tape-N/).
// The call is cheap when the v13 folder is not there (18 FILE_SIZE calls that all answer -1) and runs once at the first
// frame, before any poll or take. The v13 folder, once empty, is handed to STOCK_REMOVE: a filesystem that holds rmdir
// behind the same syscall takes it, one that does not leaves it empty and unused (not shown in the disk mode, since the
// v14 card declares no folder). The log names the count of files moved, per tape, if any.
static u32 migrate_v13_tape(int tape) {
    char old_folder[PATH_ROOM];
    char new_folder[PATH_ROOM];
    char old_path[PATH_ROOM];
    char new_path[PATH_ROOM];
    u32 at = put(old_folder, 0, V13_FOLDER_HEAD);
    at = put_digit(old_folder, at, (u32)tape + 1u);
    put(old_folder, at, "/");
    at = put(new_folder, 0, FOLDER_HEAD);
    at = put_digit(new_folder, at, (u32)tape + 1u);
    put(new_folder, at, "/");
    u32 moved = 0;
    int made = 0;                                             // the v14 folder made only if the v13 folder holds files
    // The two JSON files, then the sixteen samples.
    for (u32 k = 0; k < (u32)KINDS; ++k) {
        u32 oat = put(old_path, 0, old_folder);
        put(old_path, oat, SLOTS_NAME[k]);
        if (STOCK_FILE_SIZE(old_path) < 0) continue;
        if (!made) { STOCK_MAKE_FOLDERS(new_folder); made = 1; }
        u32 nat = put(new_path, 0, new_folder);
        put(new_path, nat, SLOTS_NAME[k]);
        if (STOCK_RENAME(old_path, new_path)) ++moved;
    }
    for (u32 k = 0; k < (u32)KINDS; ++k) {
        for (u32 n = 0; n < (u32)SLOTS; ++n) {
            u32 oat = put(old_path, 0, old_folder);
            raw_name(old_path, oat, k, n);
            if (STOCK_FILE_SIZE(old_path) < 0) continue;
            if (!made) { STOCK_MAKE_FOLDERS(new_folder); made = 1; }
            u32 nat = put(new_path, 0, new_folder);
            raw_name(new_path, nat, k, n);
            if (STOCK_RENAME(old_path, new_path)) ++moved;
        }
    }
    if (made) {
        char bare[PATH_ROOM];
        u32 bat = put(bare, 0, V13_FOLDER_HEAD);
        put_digit(bare, bat, (u32)tape + 1u);
        STOCK_REMOVE(bare);                                   // its answer is not read: a folder left empty is harmless
    }
    return moved;
}

static void migrate_from_v13() {
    u32 total = 0;
    u32 tapes_touched = 0;
    for (int tape = 0; tape < (int)TAPES; ++tape) {
        u32 moved = migrate_v13_tape(tape);
        if (moved) { total += moved; ++tapes_touched; }
    }
    if (total) say(3, 24, "save_mod_slots: v14 migration, %u file(s) moved from the v13 folder on %u tape(s)",
                   (int)total, (int)tapes_touched);
}

extern "C" void save_mod_slots_frame(const Op1fFrame* now, unsigned loads, unsigned made_too) {
    if (!p.started) {
        p.started = 1;
        migrate_from_v13();
        p.copy.from = -1;
        p.copy.to = -1;
        p.noted_slot[0] = -1;                             // v17: no slot noted yet
        p.noted_slot[1] = -1;
        int tape = STOCK_TAPE_NOW();
        p.tape = tape >= 0 && tape < (int)TAPES ? tape : -1;
        say(3, 20, "save_mod_slots: version %d, the slots kept with each tape; the unit is on tape %d", TAPE_PLAN_RESTORE ? 17 : 7, p.tape + 1);
        if (p.tape >= 0) p.check_whole = 1;
#if TAPE_PLAN_RESTORE
        // v15: the tape the unit boots on is already loaded, so load() will not run for it on its own.
        // Fire the put-back here, the same as a tape switch would, so the tape's op1f_engine /
        // op1f_effect / packs' values reach the base at the start.
        // v17: back_begin is lazy — it pre-loads only the slot kept in save_mod.last_slot_{kind}.
        // v17b: and the boot back_begin is deferred by BOOT_WAIT_FRAMES, because at the first frame
        // the firmware is still streaming the drum samples from yaffs and any read_whole() we issue
        // competes for the same I/O. Without this defer, a single save_mod_slots frame spikes to
        // ~250 ms around 2-3 s after boot (v17 log 15:49 line 155).
        if (p.tape >= 0) {
            p.chain_kinds = 1;                            // v17: chain to drum after synth
            p.boot_wait = (u32)BOOT_WAIT_FRAMES;          // v17b: fire back_begin(0) only after the firmware's own loads are done
        }
#endif
    }
#if TAPE_PLAN_RESTORE
    // v17b: once the boot wait is over, run what used to live in the first-frame block above:
    // back_begin(0) + the v16 TYPE_WORDS pre-write + the chain to drum via back_kind_done. One
    // frame of work only — if back_begin fills BACK_COPY, the state machine takes over from there.
    if (p.boot_wait) {
        --p.boot_wait;
        if (p.boot_wait == 0 && p.tape >= 0) {
            back_begin(0);
            // v16: for synth slots where .sounds holds op1f_engine, force TYPE_WORDS = DSYNTH so
            // the base's own ride (posed at its first_frame from OP1F_KEPT_START) holds.
            if (p.unit_values[0].end == 0 && p.unit_values[1].end == 0 && p.unit_values[2].end == 0 &&
                p.unit_values[3].end == 0 && p.unit_values[4].end == 0 && p.unit_values[5].end == 0 &&
                p.unit_values[6].end == 0 && p.unit_values[7].end == 0) {
                (void)read_unit(0);
            }
#ifndef SAVE_MOD_HOST
            for (u32 k = 0; k < (u32)SLOTS; ++k) {
                if (p.unit_values[k].end == 0 || !plan::has_inner(chunk, p.unit_values[k])) continue;
                char eng[plan::TYPE_ROOM];
                if (plan::member_text(chunk, p.unit_values[k], "op1f_engine", eng) && eng[0]) {
                    *(volatile u32*)(unsigned long)(TYPE_WORDS + 4u * k) = (u32)DSYNTH_TYPE;
                }
            }
#endif
            if (p.work == IDLE) back_kind_done();
        }
        return;                                           // nothing else this frame
    }
    // v17b: chained drum back_begin, deferred by back_kind_done to the next frame.
    if (p.chain_drum_next) {
        p.chain_drum_next = 0;
        if (p.tape >= 0) {
            back_begin(1);
            if (p.work == IDLE) back_kind_done();
        }
        return;
    }
#endif
    if (loads) {
        p.pending_load = 1;
        if (made_too) p.pending_made = 1;
        if (!p.flush) p.flush = 2;                         // what changed on the tape before is taken first
    }
    if (now->disk) {                                      // the computer owns the disk: nothing written
        if (p.work != IDLE
#if TAPE_PLAN_RESTORE
            && p.work != BACK_WAIT
#endif
        ) give_up();
        return;
    }
#if TAPE_PLAN_RESTORE
    apply_frame();                                        // asks no file: it goes on whatever the work under way
#endif
    switch (p.work) {
    case TAKE_COPY: take_frame(); return;
    case TAKE_WRITE: take_write(); return;
#if TAPE_PLAN_RESTORE
    case BACK_COPY: back_copy_frame(); return;
    case BACK_WAIT: back_wait_frame(); return;
#endif
    case IDLE: break;
    }
    if (p.pending_load) {
        if (p.flush) {
            u32 kind = 2u - p.flush;
            --p.flush;
            if (p.tape >= 0 && p.known[kind]) poll(kind);
            return;
        }
        load();
        return;
    }
#if TAPE_PLAN_RESTORE
    if (p.back_again) {
        p.back_again = 0;
        back_begin(0);
        if (p.work == IDLE) back_kind_done();
        return;
    }
#endif
    if (p.settle) { --p.settle; return; }
    if (p.tape < 0) return;
    if (p.check_whole) {
        p.check_whole = 0;
        p.whole_kinds = missing_kinds(p.tape);
        return;
    }
    if (p.whole_kinds) {
        u32 kind = (p.whole_kinds & 1u) ? 0u : 1u;
        p.whole_kinds &= ~(1u << kind);
        take_whole(kind);
        return;
    }
    if (!p.known[0]) { baseline(0); return; }
    if (!p.known[1]) { baseline(1); return; }
#if TAPE_PLAN_RESTORE
    // v17c: background pre-fetch of pending slots, gated by activity_cooldown instead of a plain
    // IDLE counter. activity_cooldown is reloaded to ACTIVITY_COOLDOWN_FRAMES (~1 s) by apply_frame
    // whenever the owner is seen on a new slot — so after a tape switch (no slot change activity
    // yet) the cooldown is 0 and pre-fetch starts immediately at the next IDLE frame. While the
    // cooldown counts down, we only tick it and skip pre-fetch; apply_frame still fires on-demand
    // restores if the owner selects a pending slot. BACK_COPY is chunked and non-blocking; if the
    // owner clicks another slot mid-pre-fetch, apply_frame sees p.work != IDLE and lets it finish.
    if (p.activity_cooldown) { --p.activity_cooldown; }
    else {
        u32 any_pending = p.pending_mask[0] | p.pending_mask[1];
        if (any_pending) {
            u32 pick_kind = p.pending_mask[0] ? 0u : 1u;
            u32 mask = p.pending_mask[pick_kind];
            u32 pick_slot = (u32)SLOTS;
            int cur = -1;
            if (RD32(INSTRUMENT_A) == pick_kind && RD32(INSTRUMENT_B) == pick_kind) {
                u32 s = RD32(pick_kind ? CURRENT_DRUM : CURRENT_SYNTH);
                if (s < (u32)SLOTS) cur = (int)s;
            }
            if (cur >= 0) {
                for (int dist = 1; dist < (int)SLOTS && pick_slot == (u32)SLOTS; ++dist) {
                    int cand = cur + dist;
                    if (cand < (int)SLOTS && ((mask >> cand) & 1u)) { pick_slot = (u32)cand; break; }
                    cand = cur - dist;
                    if (cand >= 0 && ((mask >> cand) & 1u)) { pick_slot = (u32)cand; break; }
                }
            }
            if (pick_slot == (u32)SLOTS) {                 // fallback: lowest bit
                pick_slot = 0;
                while (!((mask >> pick_slot) & 1u)) ++pick_slot;
            }
            // chain_kinds stays 0: single slot, no chain to the other kind.
            back_begin_with_mask(pick_kind, 1u << pick_slot);
            if (p.work == IDLE) p.pending_mask[pick_kind] &= ~(1u << pick_slot);   // nothing to do: drop the bit so we don't retry it every frame
            return;
        }
    }
#endif
    if (++p.poll_frames < (u32)POLL_FRAMES) return;
    p.poll_frames = 0;
    p.poll_kind ^= 1u;
    poll(p.poll_kind);
}
