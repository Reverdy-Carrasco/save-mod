// The disk mode's part of version 13 (examples/save-mod/mtp.cpp) on a computer: which names it takes, which files it
// lists in a tape's folder, and which path each file object it makes stands on. Built and run by run-tape-plan-tests.py.
#define SAVE_MOD_HOST 1
#include <cstdio>
#include <cstring>
#include "mock-mtp.h"
#include "../examples/save-mod/mtp.cpp"

namespace mock_mtp {
Entry disk[MOST]; int entries;
char added[MOST][NAME]; int adds;
char made[MOST][NAME]; int makes;
int tape_place; void* add_answer = (void*)1;
int find(const char* path) { for (int i = 0; i < entries; ++i) if (!strcmp(disk[i].path, path)) return i; return -1; }
void put(const char* path, int size, int folder) {
    int i = find(path); if (i < 0) i = entries++;
    snprintf(disk[i].path, NAME, "%s", path); disk[i].size = size; disk[i].folder = folder;
}
}
using namespace mock_mtp;

static int failures;
static void check(const char* what, bool ok) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); if (!ok) ++failures; }
static void reset() { entries = adds = makes = 0; tape_place = 0; }

int main() {
    const char* yes[] = { "synth_slots.json", "drum_slots.json", "synth_0.raw", "synth_7.raw", "drum_0.raw", "drum_7.raw" };
    const char* no[] = { "synth_8.raw", "drum_.raw", "synth_0.raw.tmp", "synth_00.raw", "old_synth_0.raw", "tape.json",
                         "track_5.wav", "readme.txt", "synth_slots.jso", "", "SYNTH_0.raw" };
    bool all = true;
    for (const char* n : yes) all = all && save_mod_mtp_is_name(n);
    check("the eighteen names are taken", all);
    all = true;
    for (const char* n : no) all = all && !save_mod_mtp_is_name(n);
    check("other names, old_ files and the firmware's own are not", all && !save_mod_mtp_is_name(0));

    reset();
    put("user/pf/save-mod/tape-1", 0, 1);
    put("user/pf/save-mod/tape-1/synth_slots.json", 900, 0);
    put("user/pf/save-mod/tape-1/synth_1.raw", 4000, 0);
    put("user/pf/save-mod/tape-1/old_synth_2.raw", 4000, 0);
    put("user/pf/save-mod/tape-1/drum_3.raw", 0, 0);
    put("user/pf/save-mod/tape-2/drum_slots.json", 10, 0);
    save_mod_mtp_add((void*)8, 1);
    check("tape 1's folder lists what tape 1's folder holds, samples before their JSON file",
          adds == 3 && !strcmp(added[0], "synth_1.raw") && !strcmp(added[1], "synth_slots.json") && !strcmp(added[2], "drum_3.raw"));
    adds = 0; save_mod_mtp_add((void*)8, 3);
    check("a tape with no folder of the pack lists nothing more", adds == 0);
    adds = 0; save_mod_mtp_add((void*)8, 0); save_mod_mtp_add((void*)8, 9); save_mod_mtp_add(0, 1);
    check("no tape 0 or 9, and no folder node: nothing", adds == 0);

    reset();
    put("user/pf/save-mod/tape-4", 0, 1);
    put("user/pf/save-mod/tape-4/drum_slots.json", 10, 0);
    tape_place = 3;
    void* obj = save_mod_mtp_lookup((void*)8, "drum_slots.json");
    check("the lookup of tape 4's drum_slots.json stands on user/pf/save-mod/tape-4/drum_slots.json",
          obj && makes == 1 && !strcmp(made[0], "user/pf/save-mod/tape-4/drum_slots.json"));
    check("another name is the firmware's not-found", !save_mod_mtp_lookup((void*)8, "track_5.wav") && makes == 1);
    obj = save_mod_mtp_lookup((void*)8, "synth_6.raw");
    check("a name the computer brings gets an empty file first, then its object",
          obj && makes == 2 && mock_file_size("user/pf/save-mod/tape-4/synth_6.raw") == 0 && save_mod_mtp_brought == 1);
    tape_place = -1;
    check("a folder of no tape in the list: not found", !save_mod_mtp_lookup((void*)8, "drum_slots.json"));
    tape_place = 4;
    check("a tape with no folder of the pack: not found, and nothing made on the disk",
          !save_mod_mtp_lookup((void*)8, "drum_slots.json") && find("user/pf/save-mod/tape-5/drum_slots.json") < 0);
    tape_place = 8;
    check("the ninth place: not found", !save_mod_mtp_lookup((void*)8, "drum_slots.json"));
    return failures ? 1 : 0;
}
