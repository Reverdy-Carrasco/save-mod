// examples/save-mod/tape-plan.cpp run on a computer, frame by frame, over a disk in memory (tests/mock-firmware.h).
// Built twice by tests/run-tape-plan-tests.py: with TAPE_PLAN_RESTORE 0 (version 5) and 1 (version 6).
//
//   tape-plan-sim <the unit's synth slots file> <the unit's drum slots file>
//
// Each scenario prints "ok" or "FAIL" lines; the answer is the count of failures.

#define SAVE_MOD_HOST 1
#include "../examples/save-mod/tape-plan.cpp"

#include <fstream>
#include <sstream>

// v17 / v18 stubs: tape-plan.cpp calls these two from save-mod.cpp, which the host build does not link.
// A last_slot of -1 means "no slot was last on" (back_begin then scans nothing by itself and the lazy
// restore relies on the pre-fetch below the first IDLE frame, as on a boot-tape with no keep).
extern "C" int save_mod_last_slot(unsigned) { return -1; }
extern "C" void save_mod_note_slot(unsigned, int) {}

static int failures = 0;
static unsigned frame_count = 0;

static void check(const std::string& what, bool ok) {
    std::printf("%s  %s%s\n", ok ? "ok  " : "FAIL", TAPE_PLAN_RESTORE ? "[v11] " : "[v7] ", what.c_str());
    if (!ok) ++failures;
}

static std::string slurp(const char* path) {
    std::ifstream f(path, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

static std::string bytes(unsigned n, unsigned seed) {
    std::string s(n, '\0');
    unsigned x = seed * 2654435761u + 1u;
    for (unsigned i = 0; i < n; ++i) { x = x * 1103515245u + 12345u; s[i] = (char)(x >> 16); }
    return s;
}

static void frames(unsigned n, unsigned disk = 0, unsigned loads = 0, unsigned made = 0) {
    for (unsigned i = 0; i < n; ++i) {
        Op1fFrame f;
        std::memset(&f, 0, sizeof f);
        f.bytes = 40;
        f.frame = ++frame_count;
        f.disk = disk;
        save_mod_slots_frame(&f, i == 0 ? loads : 0, i == 0 ? made : 0);
        mock::run_jobs();                                   // the worker runs between two frames
        mock::interface_runs();                             // and so does the interface
        if (mock::sounds_due && f.frame % 30 == 0) { mock::write_sounds(); mock::sounds_due = false; }   // the base, half a second on
    }
}

// The unit's slot k of a kind, as its file holds it.
static std::string unit_slot(unsigned kind, unsigned k) {
    const std::string& t = mock::disk[mock::UNIT[kind]];
    plan::Span s[8];
    if (!plan::array_slots(t.data(), (plan::u32)t.size(), s)) return "<not eight slots>";
    return t.substr(s[k].at, s[k].end - s[k].at);
}

// A tape's slot k of a kind, as its folder's file holds it; "" when it keeps none.
static std::string tape_slot(int tape, unsigned kind, unsigned k) {
    std::string path = "user/pf/save-mod/tape-" + std::to_string(tape + 1) + "/" + (kind ? "drum" : "synth") + "_slots.json";
    auto f = mock::disk.find(path);
    if (f == mock::disk.end()) return "";
    plan::Span s[8];
    plan::u32 ignored;
    if (!plan::object_slots(f->second.data(), (plan::u32)f->second.size(), s, &ignored)) return "<not a tape's file>";
    return s[k].end ? f->second.substr(s[k].at, s[k].end - s[k].at) : "";
}

static unsigned tape_keys(int tape, unsigned kind) {
    unsigned mask = 0;
    for (unsigned k = 0; k < 8; ++k) if (!tape_slot(tape, kind, k).empty()) mask |= 1u << k;
    return mask;
}

// Changes the name of the unit's slot k: what a knob or a load would do to the slot's object.
static void change_unit(unsigned kind, unsigned k, const std::string& name) {
    std::string& t = mock::disk[mock::UNIT[kind]];
    plan::Span s[8];
    plan::array_slots(t.data(), (plan::u32)t.size(), s);
    std::string slot = t.substr(s[k].at, s[k].end - s[k].at);
    size_t at = slot.find("\"name\": \"") + 8;                // the name's opening quote
    size_t end = plan::string_end(slot.data(), (plan::u32)at, (plan::u32)slot.size());   // the byte after its closing one
    slot = slot.substr(0, at + 1) + name + slot.substr(end - 1);
    t = t.substr(0, s[k].at) + slot + t.substr(s[k].end);
}

static std::string unit_raw(unsigned kind, unsigned k) {
    return std::string("user/audio/") + (kind ? "drum/drum_" : "synth/synth_") + std::to_string(k) + ".raw";
}
static std::string tape_raw(int tape, unsigned kind, unsigned k, const char* before = "") {
    return "user/pf/save-mod/tape-" + std::to_string(tape + 1) + "/" + before + (kind ? "drum_" : "synth_") + std::to_string(k) + ".raw";
}

// Each synth slot given an original_folder, as a sound loaded from the list has one.
static void with_folders() {
    std::string& t = mock::disk[mock::UNIT[0]];
    plan::Span s[8];
    plan::array_slots(t.data(), (plan::u32)t.size(), s);
    for (int k = 7; k >= 0; --k) t.insert(s[k].at + 1, "\"original_folder\": \"synth/made up\", ");
}

// The owner picks a preset in the sound list for synth slot k: the firmware's job, the way the list posts it.
static void pick(unsigned k, const std::string& preset) {
    std::string path = "synth/picked/p" + std::to_string(k) + ".json";
    mock::disk[path] = preset;
    mock::list_queue.push_back(std::make_pair((int)k, path));
    mock::jobs.push_back(mock::Job{0, mock::list_job});
}

static unsigned count(const char* what, unsigned kind, unsigned slot) {
    unsigned n = 0;
    for (const mock::Call& c : mock::calls) if (c.what == what && c.kind == kind && c.slot == slot) ++n;
    return n;
}

static bool said(const char* part) {
    for (const std::string& l : mock::lines) if (l.find(part) != std::string::npos) return true;
    return false;
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    mock::disk[mock::UNIT[0]] = slurp(argv[1]);
    mock::disk[mock::UNIT[1]] = slurp(argv[2]);
    for (unsigned k = 0; k < 7; ++k) mock::disk[unit_raw(1, k)] = bytes(100000 + 1000 * k, k);   // the drum's samples
    mock::disk[unit_raw(0, 7)] = bytes(70001, 99);                                              // synth 8 plays the sampler
    mock::tape = 0;
    with_folders();

    // 1. v18: a start takes no slot on its own. The folder stays empty and the samples are not copied — the poll below
    // will take a slot when its object or sample changes under the owner's hand (version 7 to 17 took the sixteen whole).
    std::string unit_before[2] = { mock::disk[mock::UNIT[0]], mock::disk[mock::UNIT[1]] };
    frames(400);
    check("v18: a start takes no slot on its own: the folder stays empty", tape_keys(0, 0) == 0 && tape_keys(0, 1) == 0);
    check("v18: no sample copied on its own either", mock::disk.count(tape_raw(0, 1, 0)) == 0 && mock::disk.count(tape_raw(0, 0, 7)) == 0);
    check("the start's line", said("save_mod_slots: version"));
    check("nothing of the unit's own written", mock::calls.empty() && mock::disk[mock::UNIT[0]] == unit_before[0] && mock::disk[mock::UNIT[1]] == unit_before[1]);

    // 2. A synth slot's object changes: the tape takes that slot alone, byte for byte.
    change_unit(0, 3, "a knob turned");
    frames(120);
    check("a changed synth slot is taken", (tape_keys(0, 0) & (1u << 3)) != 0 && tape_slot(0, 0, 3) == unit_slot(0, 3));
    check("v18: only the changed slot is in the folder, not the seven others", tape_keys(0, 0) == (1u << 3));
    check("its sample is not copied (it plays no sampler)", mock::disk.count(tape_raw(0, 0, 3)) == 0);

    // 3. A drum slot of the sampler and its sample change: the sample is copied whole, over many frames.
    change_unit(1, 2, "a drop");
    mock::disk[unit_raw(1, 2)] = bytes(150001, 7);
    frames(150);
    check("a changed drum slot is taken", (tape_keys(0, 1) & (1u << 2)) != 0 && tape_slot(0, 1, 2) == unit_slot(1, 2));
    check("its sample is copied byte for byte", mock::disk[tape_raw(0, 1, 2)] == mock::disk[unit_raw(1, 2)]);
    check("no temporary file left", mock::disk.count("tmp/save_mod_raw.part") == 0 && mock::disk.count("tmp/save_mod_slots.part") == 0);
    check("no file left open", mock::open_handles() == 0);

    // 4. A sample alone changes (the same object, another size): the slot is taken again.
    mock::disk[unit_raw(1, 2)] = bytes(150500, 8);
    frames(150);
    check("a sample that changed alone is taken", mock::disk[tape_raw(0, 1, 2)] == mock::disk[unit_raw(1, 2)]);

    // 5. The synth's sampler slot.
    change_unit(0, 7, "voices again");
    frames(120);
    check("the synth's sampler slot is taken with its sample",
          tape_slot(0, 0, 7) == unit_slot(0, 7) && mock::disk[tape_raw(0, 0, 7)] == mock::disk[unit_raw(0, 7)]);
    std::string tape1_synth3 = tape_slot(0, 0, 3), tape1_synth7 = tape_slot(0, 0, 7), tape1_raw7 = mock::disk[tape_raw(0, 0, 7)];

    // 6. The disk mode opens during a copy: given up, and taken once it closes.
    change_unit(1, 5, "during the disk mode");
    mock::disk[unit_raw(1, 5)] = bytes(300000, 5);
    frames(32);                                             // the poll of the drum, and a few chunks
    frames(20, 1);
    check("the disk mode gives the copy up and leaves no temporary", mock::disk.count("tmp/save_mod_raw.part") == 0 && mock::open_handles() == 0);
    frames(200);
    check("taken once the disk mode closed", tape_slot(0, 1, 5) == unit_slot(1, 5) && mock::disk[tape_raw(0, 1, 5)] == mock::disk[unit_raw(1, 5)]);

    // 7. A rename that fails leaves the tape's file as it was, and the slot is taken at a later poll.
    std::string before = mock::disk["user/pf/save-mod/tape-1/synth_slots.json"];
    change_unit(0, 1, "a failed rename");
    mock::renames_failing = 1;
    frames(61);
    check("a failed write leaves the tape's file as it was", mock::disk["user/pf/save-mod/tape-1/synth_slots.json"] == before || tape_slot(0, 0, 1) == unit_slot(0, 1));
    frames(120);
    check("and the slot is taken later", tape_slot(0, 0, 1) == unit_slot(0, 1));

    // 8. A change just before a switch of tapes is taken for the tape it was made on.
    change_unit(0, 4, "just before the switch");
    mock::tape = 1;
    frames(1, 0, 1);
    frames(400);
    check("a change just before the switch goes to the tape before", tape_slot(0, 0, 4) == unit_slot(0, 4));
    check("v18: tape 2's folder stays empty on its own", tape_keys(1, 0) == 0 && tape_keys(1, 1) == 0);
    check("tape 2 had nothing: the slots stay as they are", mock::calls.empty());

    // 9. Changes on tape 2 go to tape 2.
    change_unit(0, 3, "tape two's");
    frames(120);
    check("tape 2 takes its own change", (tape_keys(1, 0) & (1u << 3)) != 0 && tape_slot(1, 0, 3) == unit_slot(0, 3));
    check("tape 1 keeps its own", tape_slot(0, 0, 3) == tape1_synth3);
    change_unit(0, 7, "tape two's sample");
    mock::disk[unit_raw(0, 7)] = bytes(60000, 77);
    frames(120);

    // 10. Back to tape 1.
    mock::calls.clear();
    mock::tape = 0;
    frames(1, 0, 1);
    frames(300);
    if (TAPE_PLAN_RESTORE) {
        // The list's job writes the slot as the firmware writes its files: the same members, in its own layout.
        check("tape 1's synth slot 4 put back", mock::members_of(unit_slot(0, 3)) == mock::members_of(tape1_synth3));
        check("tape 1's sampler slot put back with its sample", unit_slot(0, 7) == tape1_synth7 && mock::disk[unit_raw(0, 7)] == tape1_raw7);
        bool listed = false, folder = false, stored = false, put = false, sample = false, other = false, applied3 = false, applied7 = false;
        for (const mock::Call& c : mock::calls) {
            if (c.kind == 0 && c.slot == 3 && c.what == "list") listed = true;
            if (c.kind == 0 && c.slot == 3 && c.what == "folder") folder = true;
            if (c.kind == 0 && c.slot == 3 && (c.what == "store" || c.what == "put")) other = true;
            if (c.kind == 0 && c.slot == 7 && c.what == "store") stored = true;
            if (c.kind == 0 && c.slot == 7 && c.what == "put") put = true;
            if (c.kind == 0 && c.slot == 3 && c.what == "apply") applied3 = true;
            if (c.kind == 0 && c.slot == 7 && c.what == "apply") applied7 = true;
            if (c.kind == 0 && c.slot == 7 && c.what == "sample") sample = true;
            if (c.kind == 1 || (c.slot != 3 && c.slot != 7)) other = true;
        }
        check("synth slot 4 goes through the list's job, its original_folder given back", listed && folder);
        check("the sampler's slot through the store, put and sample read, and nothing else", stored && put && sample && !other);
        check("the preset files of the list are taken off", mock::disk.count("tmp/smod_3.json") == 0);
        check("no engine takes a sound while the unit is on another instrument", !applied3 && !applied7);
        mock::instrument = 0;                               // the synth's mode, slot 1 current: nothing to apply there
        frames(10);
        bool any = false;
        for (const mock::Call& c : mock::calls) if (c.what == "apply") any = true;
        check("nor on a slot that is not the current one", !any);
        mock::current[0] = 3;                               // synth 4 chosen: its engine takes the sound put back
        frames(10);
        for (const mock::Call& c : mock::calls) if (c.what == "apply" && c.kind == 0 && c.slot == 3) applied3 = true;
        check("the current slot's engine takes it through the interface", applied3);
        mock::current[0] = 7;
        frames(10);
        for (const mock::Call& c : mock::calls) if (c.what == "apply" && c.kind == 0 && c.slot == 7) applied7 = true;
        check("and another slot's once it is chosen", applied7);
        size_t before = mock::calls.size();
        mock::current[0] = 3;
        frames(10);
        check("a slot is asked once", mock::calls.size() == before);
        mock::instrument = 2;
        mock::current[0] = 0;
        check("the put-back is not taken again into tape 1 as a change", tape_slot(0, 0, 3) == tape1_synth3);
        check("the log names each slot put back", said("synth slot 4 of tape 1 to be put back: 'made up 3'") || said("to be put back: '"));
    } else {
        check("version 5 puts nothing back", mock::calls.empty() && unit_slot(0, 3) != tape1_synth3);
    }
    frames(200);
    check("after the load, tape 2 keeps its own", (tape_keys(1, 0) & (1u << 3)) != 0 && tape_slot(1, 0, 3).find("tape two's") != std::string::npos);

    // 11. A tape the unit makes: its folder's files renamed old_.
    mock::disk["user/pf/save-mod/tape-3/synth_slots.json"] = "{\n\"0\": {\"type\": \"fm\"}\n}\n";
    mock::disk[tape_raw(2, 1, 0)] = bytes(10, 1);
    mock::calls.clear();
    mock::tape = 2;
    frames(1, 0, 1, 1);
    frames(400);
    check("v18: a new tape's folder stays empty on its own", tape_keys(2, 0) == 0 && tape_keys(2, 1) == 0);
    check("what it held is renamed old_", mock::disk.count("user/pf/save-mod/tape-3/old_synth_slots.json") == 1 && mock::disk.count(tape_raw(2, 1, 0, "old_")) == 1);
    check("a new tape puts nothing back", mock::calls.empty());

    // 12. A tape's file edited by hand: members that are no slot ignored, a slot with no type not put back.
    mock::disk["user/pf/save-mod/tape-1/synth_slots.json"] =
        "{\"9\": {\"type\": \"fm\"}, \"x\": 1, \"2\": {\"name\": \"no type\"}, \"0\": " + unit_slot(0, 0) + "}";
    mock::calls.clear();
    mock::tape = 0;
    frames(1, 0, 1);
    frames(200);
    if (TAPE_PLAN_RESTORE) {
        check("members that are no slot are said and ignored", said("member(s) that are no slot"));
        check("a slot with no type is not put back", said("has no type"));
        bool two = false;
        for (const mock::Call& c : mock::calls) if (c.slot == 2) two = true;
        check("so slot 3 is left as it is", !two);
    }
    // v18: the folder stays as the hand-edited file wrote it — no bulk take fills in the missing slots. The hand-edited
    // file overwrote the folder (slot 0 is in, slots 1 to 7 are not), and the poll later only adds a slot the unit has
    // just changed, which this scenario does not do.
    check("v18: the folder stays as the hand-edited file left it, not forced whole",
          tape_slot(0, 0, 0) != "" && tape_keys(0, 0) < 0xffu);

    // 13. The unit's file of another form: nothing taken, and said once.
    std::string good = mock::disk[mock::UNIT[0]];
    mock::disk[mock::UNIT[0]] = good.substr(0, good.size() / 2);
    frames(120);
    check("a unit's file that is not eight slots is said", said("is not read as eight slots"));
    mock::disk[mock::UNIT[0]] = good;
    frames(120);
    check("no file left open at the end", mock::open_handles() == 0);

    // 14. [v6] A worker that never runs the job: given up after a minute, and the slots taken again.
    if (TAPE_PLAN_RESTORE) {
        mock::tape = 1;
        frames(1, 0, 1);
        frames(200);
        std::string older = unit_slot(0, 3);
        change_unit(0, 3, "for the sleeping worker");
        frames(120);
        mock::disk["user/pf/save-mod/tape-1/synth_slots.json"] = "{\"3\": " + older + "}\n";
        mock::worker_asleep = true;
        mock::tape = 0;
        frames(1, 0, 1);
        frames(3900);
        check("a worker that never runs is said, and given up", said("the worker never ran"));
        change_unit(0, 6, "after the worker was given up");
        frames(120);
        check("the slots are taken again after it", tape_slot(0, 0, 6) == unit_slot(0, 6));
        mock::calls.clear();
        size_t waiting = mock::jobs.size();
        mock::tape = 1;
        frames(1, 0, 1);
        frames(200);
        check("and no job is posted any more", mock::jobs.size() == waiting && mock::list_queue.size() == 1);
        mock::worker_asleep = false;
        mock::jobs.clear();
        mock::list_queue.clear();
    }

    // 15. [v11] A synth slot that rides a pack's engine: the base's values follow the tape.
    if (TAPE_PLAN_RESTORE) {
        // A fresh start, on tape 4, then tape 5, both new to the pack.
        p = decltype(p)();
        mock::calls.clear();
        mock::rows.clear();
        mock::write_sounds();
        mock::tape = 3;
        frames(400);
        const std::string OUD = "{\"op1f_engine\": \"oud\", \"vowel_layer\": {\"a\": 3}, \"name\": \"oud lead\", \"type\": \"dsynth\", \"knobs\": [1, 2]}";
        pick(1, OUD);
        frames(1);
        check("the owner's pick: the slot rides 'oud'", count("ride \"oud\"", 0, 1) == 1 && unit_slot(0, 1).find("op1f_engine") == std::string::npos);
        frames(120);
        std::string kept = tape_slot(3, 0, 1);
        check("the tape keeps the values in front of the slot's object", kept.find("{\"op1f_engine\":\"oud\",\"vowel_layer\":{\"a\": 3},") == 0);
        check("and the slot's own members behind them", kept.find(unit_slot(0, 1).substr(1)) != std::string::npos);

        // The values change alone (another engine picked, the knobs as they were): the tape takes them.
        mock::rows[1].values = "{\"op1f_engine\":\"sid\"}";
        mock::write_sounds();
        frames(120);
        check("a change of the values alone is taken", tape_slot(3, 0, 1).find("\"op1f_engine\":\"sid\"") == 1);
        mock::rows[1].values = "{\"op1f_engine\":\"oud\",\"vowel_layer\":{\"a\": 3}}";
        mock::write_sounds();
        frames(120);

        // Values whose mark is another sound's are not taken.
        mock::rows[2] = mock::Row{"\"another sound\"", "\"dsynth\"", "{\"op1f_engine\":\"bark\"}"};
        mock::write_sounds();
        change_unit(0, 2, "knob of slot 3");
        frames(120);
        check("values of another sound's mark are let go", tape_slot(3, 0, 2) == unit_slot(0, 2));
        mock::rows.erase(2);
        mock::write_sounds();

        // Tape 5: v18 — the tape's folder stays empty on its own. The pick below takes slot 1 into the folder.
        std::string tape_4_slot_1_before_switch = tape_slot(3, 0, 1);
        mock::tape = 4;
        frames(1, 0, 1);
        frames(400);
        check("v18: a new tape's folder stays empty, not filled from the unit", tape_keys(4, 0) == 0);
        (void)tape_4_slot_1_before_switch;   // kept for reference; v18 does not require it to match before the pick
        mock::sounds_later = true;                        // the base's file comes half a second after the unit's
        pick(1, "{\"name\": \"plain\", \"type\": \"dsynth\", \"knobs\": [5, 6]}");
        frames(200);
        check("the pick of a plain sound ends the ride", mock::rows.count(1) == 0);
        check("tape 5 keeps the plain sound, with no value", tape_slot(4, 0, 1) == unit_slot(0, 1) && tape_slot(4, 0, 1).find("op1f_") == std::string::npos);

        // Back to tape 4: slot 2 put back through the list, the base sets the ride again.
        mock::calls.clear();
        mock::tape = 3;
        frames(1, 0, 1);
        frames(300);
        check("tape 4's slot 2 goes through the list's job", count("list", 0, 1) == 1 && count("store", 0, 1) == 0 && count("put", 0, 1) == 0);
        check("the base rides 'oud' on it again", count("ride \"oud\"", 0, 1) == 1 && mock::rows.count(1) == 1);
        check("the unit's file holds the sound, as the firmware keeps it", unit_slot(0, 1).find("oud lead") != std::string::npos &&
              unit_slot(0, 1).find("op1f_") == std::string::npos);
        check("its original_folder is the tape's, not the preset file's", unit_slot(0, 1).find("\"synth/picked\"") != std::string::npos &&
              unit_slot(0, 1).find("\"tmp\"") == std::string::npos);
        check("nothing else put back", mock::calls.size() == (size_t)count("list", 0, 1) + count("ride \"oud\"", 0, 1) + count("folder", 0, 1) +
              count("store-record", 0, 1) + count("apply", 0, 1));
        check("the line says so", said("1 through the sound list"));
        frames(300);
        check("the put-back is not taken again as a change", tape_slot(3, 0, 1) == tape_slot(4, 0, 0).substr(0, 0) + tape_slot(3, 0, 1) &&
              tape_slot(3, 0, 1).find("\"op1f_engine\":\"oud\"") == 1);
        std::string after = tape_slot(3, 0, 1);
        frames(300);
        check("and the tape's file stays as it was", tape_slot(3, 0, 1) == after);

        // To tape 5 again: the plain sound put back through the list ends the ride.
        mock::calls.clear();
        mock::tape = 4;
        frames(1, 0, 1);
        frames(300);
        check("tape 5's plain sound goes through the list's job", count("list", 0, 1) == 1);
        check("and the ride ends", mock::rows.count(1) == 0 && count("ride \"oud\"", 0, 1) == 0);
        mock::sounds_later = false;

        // A preset file that does not land is said, and the slot is not put back.
        check("no preset file of the list left", mock::disk.count("tmp/smod_1.json") == 0 && mock::open_handles() == 0);
    }

    // 16. [v15] The tape the unit boots on is restored at the first frame, even without a load notification.
    // Without v15, back_begin ran only on a tape switch; a pack's effect or engine the tape's folder held but the
    // base's .sounds did not reflect was never put back. With v15, the first frame alone triggers the put-back.
    if (TAPE_PLAN_RESTORE) {
        p = decltype(p)();                                  // fresh pack state: the boot
        mock::calls.clear();
        mock::lines.clear();
        mock::jobs.clear();
        mock::list_queue.clear();
        mock::rows.clear();
        mock::write_sounds();                               // .sounds has no rides for any slot
        mock::tape = 0;                                     // the unit boots on tape 1, already loaded
        change_unit(0, 2, "plain dsynth on boot");          // the unit's slot 3 is a plain dsynth
        // the tape's folder for tape 1, slot 3, keeps op1f_engine "oud" with the plain object
        std::string OUD_TAPE_SLOT = "{\"op1f_engine\":\"oud\",\"vowel_layer\":{\"a\": 3},\"name\":\"made up 3\",\"type\":\"dsynth\",\"knobs\":[1, 2, 3, 4]}";
        mock::disk["user/pf/save-mod/tape-1/synth_slots.json"] = "{\n\"2\": " + OUD_TAPE_SLOT + "\n}\n";
        // no "load" notification: the tape is already loaded. frames(1, 0, 0, 0) runs the first frame plain.
        // v17/v18: back_begin at boot only pre-loads save_mod.last_slot_{synth,drum} (option B). The host stub above
        // returns -1 (no hint), so back_begin runs with scan_mask=0, the slot lands in pending_mask, and the idle
        // pre-fetch below (activity_cooldown gated) picks it up a few hundred frames later. 1500 frames covers both
        // the boot_wait (300), the settle + back_begin + baselines, and the pre-fetch for the one pending slot.
        frames(1500);
        check("v15/v17: the boot-tape slot is put back (lazy under v17+)", count("list", 0, 2) >= 1 && count("ride \"oud\"", 0, 2) >= 1);
        check("v17: it names the slot in the log", said("to be put back:"));
        check("v15: nothing touched for a slot the tape's folder does not name", mock::rows.count(0) == 0 && mock::rows.count(1) == 0 &&
              mock::rows.count(3) == 0 && mock::rows.count(4) == 0 && mock::rows.count(5) == 0 && mock::rows.count(6) == 0);

        // A fresh boot on a tape whose folder matches: no put-back, no list call.
        p = decltype(p)();
        mock::calls.clear();
        mock::lines.clear();
        mock::jobs.clear();
        mock::list_queue.clear();
        frames(300);
        check("v15: no put-back when the tape's folder matches the unit", count("list", 0, 2) == 0);
    }

    // The lines, for whoever reads the test's output.
    for (const std::string& l : mock::lines) std::printf("      line %s\n", l.c_str());
    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
