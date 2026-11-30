// The pack `save mod`, version 14: each tape's own files of the pack, shown in the disk mode inside the tape's own
// folder (`tape1` to `tape8`, beside tape.json, readme.txt and track_1.wav to track_4.wav), flat, under their names.
//
// From version 5 the pack keeps with each tape, in a folder of its own on the unit's disk (user/pf/save-mod/tape-N/,
// N the tape from 1; up to version 13 user/pf/save-mod-tape-N/, migrated at the first frame of v14), the files
// synth_slots.json, drum_slots.json, synth_0.raw to synth_7.raw and drum_0.raw to drum_7.raw. From version 14 the pack
// declares no folder of its own in the disk mode, so the root of the disk mode holds nothing of save mod's; each tape's
// folder of the disk mode shows those files instead, flat, so that a computer finds a tape's slots with the tape. It is
// the same file on the disk, read and written through the firmware's own filesystem-backed file class: nothing is
// copied, and nothing is moved.
//
// Two places of the firmware, each an 8-byte jump to a stub of mtp.s (profile.json says which, in words and sums):
//
//   the folder population (the disk mode's builder of `tapes`, after it has added track_4.wav to a tape's folder):
//     save_mod_mtp_add(folder, tape) adds each of the eighteen names whose file is on the disk, through the
//     firmware's own file adder, which asks the folder's lookup below for the file object;
//   the lookup of a tape folder's file by its name (after its comparison with track_4.wav found no match):
//     save_mod_mtp_lookup(behaviour, name) answers a file object of the firmware's filesystem-backed class for one of
//     the eighteen names, made as the firmware makes the one of tape.json (heap, 0x40 bytes, the class's
//     constructor with the path), or 0, and the stub then leaves through the firmware's own not-found way out.
//
// The firmware's calls (OS 1.7.3+0), each as our code meets it:
//   0x8fcaed68  the disk mode's file adder (folder, name): the file's node, or 0 (module/build_r2_folders.cpp)
//   0x8d4e63bc  the heap (bytes)
//   0x8fcbabb8  the filesystem-backed file class's constructor (object, path): 0x40 bytes
//   0x8c051f9c  a file's size (path): -1 when there is no file, and no line in the log
//   0x8c052054  1 when the path opens as a folder
//   0x8fcba988  open (path, mode): a handle, or -1;  0x8fcba8ac  close (handle)
//   0x8fcbaebc  a tape folder's behaviour (the object the lookup is called on): the tape's place in the tape list,
//               from 0, or -1. The firmware names the tape's file user/tape%02d.json with that place plus one, which is
//               the pack's N.
//
// Both run on the thread that serves the disk mode (USB), never on the audio thread; the pack's frame function writes
// nothing while the disk mode is open (tape-plan.cpp), so the two never write one file at once.

#ifdef SAVE_MOD_HOST
#include "../../tests/mock-mtp.h"                         // the computer's stand-ins: a disk and the disk mode's calls (tests/mtp-test.cpp)
#else
#include "build_r6e_card.h"
#endif

typedef unsigned int u32;

typedef void* (*AddFileFn)(void* folder, const char* name);
typedef void* (*HeapAllocFn)(u32 bytes);
typedef void (*FsFileCtorFn)(void* obj, const char* path);
typedef int (*FileSizeFn)(const char* path);
typedef int (*IsFolderFn)(const char* path);
typedef int (*OpenFn)(const char* path, const char* mode);
typedef void (*CloseFn)(int handle);
typedef int (*TapePlaceFn)(void* behaviour);

#ifndef SAVE_MOD_HOST
#define STOCK_ADD_FILE ((AddFileFn)0x8fcaed68u)
#define STOCK_HEAP_ALLOC ((HeapAllocFn)0x8d4e63bcu)
#define STOCK_FS_FILE_CTOR ((FsFileCtorFn)0x8fcbabb8u)
#define STOCK_FILE_SIZE ((FileSizeFn)0x8c051f9cu)
#define STOCK_IS_FOLDER ((IsFolderFn)0x8c052054u)
#define STOCK_OPEN ((OpenFn)0x8fcba988u)
#define STOCK_CLOSE ((CloseFn)0x8fcba8acu)
#define STOCK_TAPE_PLACE ((TapePlaceFn)0x8fcbaebcu)
#endif

enum { TAPES = 8, PATH = 64, FS_FILE_BYTES = 0x40 };

static const char FOLDER[] = "user/pf/save-mod/tape-";   // + N + "/": a folder of the pack's own on the unit's disk, not shown in the disk mode
static const char WRITE_MODE[] = "w+b";
static const char* const JSON_NAMES[2] = { "synth_slots.json", "drum_slots.json" };
static const char* const RAW_KINDS[2] = { "synth_", "drum_" };

extern "C" u32 save_mod_mtp_listed OP1F_NAMED("save_mod_mtp_listed");    // files added to tapes' folders, since the start
extern "C" u32 save_mod_mtp_made OP1F_NAMED("save_mod_mtp_made");        // file objects made by the lookup
extern "C" u32 save_mod_mtp_brought OP1F_NAMED("save_mod_mtp_brought");  // empty files made for a name the computer brings
u32 save_mod_mtp_listed;
u32 save_mod_mtp_made;
u32 save_mod_mtp_brought;

static int same(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

static u32 copy(char* to, u32 at, const char* from) {
    while (*from && at < (u32)PATH - 1) to[at++] = *from++;
    to[at] = 0;
    return at;
}

// 1 for synth_slots.json, drum_slots.json, synth_0.raw .. synth_7.raw and drum_0.raw .. drum_7.raw; 0 for anything else.
extern "C" int save_mod_mtp_is_name(const char* name) OP1F_NAMED("save_mod_mtp_is_name");
extern "C" int save_mod_mtp_is_name(const char* name) {
    if (!name) return 0;
    for (u32 k = 0; k < 2; ++k) {
        if (same(name, JSON_NAMES[k])) return 1;
        const char* p = RAW_KINDS[k];
        const char* n = name;
        while (*p && *p == *n) { ++p; ++n; }
        if (*p) continue;
        if (n[0] >= '0' && n[0] <= '7' && same(n + 1, ".raw")) return 1;
    }
    return 0;
}

// The tape's folder of the pack, "user/pf/save-mod/tape-N/", N from 1 to 8; its length, or 0 for another tape.
static u32 folder_path(char* path, int tape) {
    if (tape < 1 || tape > TAPES) return 0;
    u32 at = copy(path, 0, FOLDER);
    path[at++] = (char)('0' + tape);
    path[at++] = '/';
    path[at] = 0;
    return at;
}

static void file_name(char* name, u32 k, u32 n) {            // n < 8: synth_n.raw / drum_n.raw; n == 8: the JSON file
    if (n == 8) { copy(name, 0, JSON_NAMES[k]); return; }
    u32 at = copy(name, 0, RAW_KINDS[k]);
    name[at++] = (char)('0' + n);
    copy(name, at, ".raw");
}

// From the population's stub: the folder of tape `tape` (from 1), once the firmware has added its six files.
extern "C" void save_mod_mtp_add(void* folder, int tape) OP1F_NAMED("save_mod_mtp_add");
extern "C" void save_mod_mtp_add(void* folder, int tape) {
    char path[PATH];
    u32 at = folder_path(path, tape);
    if (!folder || !at) return;
    for (u32 k = 0; k < 2; ++k) {
        for (u32 n = 0; n <= 8; ++n) {                       // the JSON file last, after the samples, as tape-plan.cpp writes them
            char name[PATH];
            file_name(name, k, n);
            copy(path, at, name);
            if (STOCK_FILE_SIZE(path) < 0) continue;         // only what is on the disk
            if (STOCK_ADD_FILE(folder, name)) ++save_mod_mtp_listed;   // through save_mod_mtp_lookup
        }
    }
}

// From the lookup's stub: a tape folder's file object for one of the eighteen names, or 0 (the firmware's not-found).
extern "C" void* save_mod_mtp_lookup(void* behaviour, const char* name) OP1F_NAMED("save_mod_mtp_lookup");
extern "C" void* save_mod_mtp_lookup(void* behaviour, const char* name) {
    if (!behaviour || !save_mod_mtp_is_name(name)) return 0;
    int place = STOCK_TAPE_PLACE(behaviour);
    char path[PATH];
    u32 at = folder_path(path, place + 1);
    if (place < 0 || !at) return 0;
    path[at - 1] = 0;
    if (!STOCK_IS_FOLDER(path)) return 0;                    // the pack has no folder for this tape: nothing to show
    path[at - 1] = '/';
    copy(path, at, name);
    if (STOCK_FILE_SIZE(path) < 0) {                         // a name the computer brings (a file put back after a delete):
        int handle = STOCK_OPEN(path, WRITE_MODE);           // a place first, as the base does for a pack's folder
        if (handle < 0) return 0;
        STOCK_CLOSE(handle);
        ++save_mod_mtp_brought;
    }
    void* obj = STOCK_HEAP_ALLOC(FS_FILE_BYTES);
    if (!obj) return 0;
    STOCK_FS_FILE_CTOR(obj, path);
    ++save_mod_mtp_made;
    return obj;
}
