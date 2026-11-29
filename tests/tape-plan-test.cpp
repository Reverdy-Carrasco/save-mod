// Tries the texts of examples/save-mod/tape-plan.h on a computer. Run by tests/run-tape-plan-tests.py, which builds it
// and holds what it prints against Python's own JSON reader.
//
//   tape-plan-test split <the unit's slots file> <out folder>   writes slot_<k>.json and type_<k>.txt for each slot
//   tape-plan-test tape <the unit's slots file> <taken mask> <tape file or -> <kept mask> <out file>
//                                                              writes the tape's file as the pack would
//   tape-plan-test keys <tape file>                            prints the slots a tape's file names, and how many
//                                                              members it ignores
//   tape-plan-test check <file>                                prints whether it reads as the unit's file (array)
//                                                              and as a tape's file (object)
//   tape-plan-test values <the unit's slots file> <the base's .sounds> <out folder>
//                                                              writes merged_<k>.json, each slot as a tape's file
//                                                              would keep it (v11), and prints the slots with values

#include "../examples/save-mod/tape-plan.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using plan::Span;
using plan::u32;

static std::vector<char> slurp(const char* path) {
    std::vector<char> v;
    FILE* f = std::fopen(path, "rb");
    if (!f) { std::fprintf(stderr, "cannot read %s\n", path); std::exit(2); }
    char b[4096];
    size_t n;
    while ((n = std::fread(b, 1, sizeof b, f)) > 0) v.insert(v.end(), b, b + n);
    std::fclose(f);
    return v;
}

static void spill(const std::string& path, const char* p, size_t n) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { std::fprintf(stderr, "cannot write %s\n", path.c_str()); std::exit(2); }
    std::fwrite(p, 1, n, f);
    std::fclose(f);
}

struct ToString {
    std::string out;
    int fail_at = -1, calls = 0;                       // a write that fails, for the test of a failed write
    int operator()(const char* p, u32 n) {
        if (calls++ == fail_at) return 0;
        out.append(p, n);
        return 1;
    }
};

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    std::string what = argv[1];
    if (what == "values" && argc == 5) {
        std::vector<char> t = slurp(argv[2]), v = slurp(argv[3]);
        Span s[plan::SLOTS];
        if (!plan::array_slots(t.data(), (u32)t.size(), s)) { std::printf("not the unit's file\n"); return 1; }
        std::printf("values");
        for (u32 k = 0; k < (u32)plan::SLOTS; ++k) {
            Span values = { 0, 0 }, name, type;
            int host = 0;
            if (!plan::sounds_row(v.data(), (u32)v.size(), host, (int)k, &values, &name, &type) ||
                !plan::mark_matches(t.data(), s[k], v.data(), name, type) || !plan::has_inner(v.data(), values)) {
                values.at = 0;
                values.end = 0;
            }
            ToString w;
            if (!plan::merged(t.data(), s[k], v.data(), values, w)) return 1;
            spill(std::string(argv[4]) + "/merged_" + std::to_string(k) + ".json", w.out.data(), w.out.size());
            int same = plan::merged_same(w.out.data(), Span{0, (u32)w.out.size()}, t.data(), s[k], v.data(), values);
            u32 h = plan::merged_hash(t.data(), s[k], v.data(), values);
            ToString again;
            plan::merged(t.data(), s[k], v.data(), values, again);
            Span all = { 0, (u32)again.out.size() };
            if (!same || h != plan::hash(again.out.data(), all)) { std::printf(" mismatch%u", k); continue; }
            if (values.end) std::printf(" %u", k);
        }
        std::printf("\n");
        return 0;
    }
    if (what == "split" && argc == 4) {
        std::vector<char> t = slurp(argv[2]);
        Span s[plan::SLOTS];
        if (!plan::array_slots(t.data(), (u32)t.size(), s)) { std::printf("not the unit's file\n"); return 1; }
        for (u32 k = 0; k < (u32)plan::SLOTS; ++k) {
            std::string base = std::string(argv[3]) + "/";
            spill(base + "slot_" + std::to_string(k) + ".json", t.data() + s[k].at, s[k].end - s[k].at);
            char type[plan::TYPE_ROOM];
            plan::member_text(t.data(), s[k], "type", type);
            spill(base + "type_" + std::to_string(k) + ".txt", type, std::strlen(type));
            std::printf("slot %u: %u bytes, type %s, hash %08x, sample %d\n", k, s[k].end - s[k].at, type,
                        plan::hash(t.data(), s[k]), plan::has_sample(std::strstr(argv[2], "drum") ? 1u : 0u, type));
        }
        return 0;
    }
    if (what == "tape" && argc == 7) {
        std::vector<char> u = slurp(argv[2]);
        Span us[plan::SLOTS], ts[plan::SLOTS];
        if (!plan::array_slots(u.data(), (u32)u.size(), us)) return 1;
        std::vector<char> t;
        u32 ignored = 0;
        for (u32 k = 0; k < (u32)plan::SLOTS; ++k) { ts[k].at = 0; ts[k].end = 0; }
        if (std::strcmp(argv[4], "-") != 0) {
            t = slurp(argv[4]);
            if (!plan::object_slots(t.data(), (u32)t.size(), ts, &ignored)) return 1;
        }
        ToString w;
        if (!plan::tape_text(u.data(), us, (u32)std::strtoul(argv[3], 0, 0), t.data(), ts,
                             (u32)std::strtoul(argv[5], 0, 0), w)) return 1;
        spill(argv[6], w.out.data(), w.out.size());
        // A write that fails partway answers 0.
        for (int at = 0; at < 6; ++at) {
            ToString f;
            f.fail_at = at;
            if (plan::tape_text(u.data(), us, (u32)std::strtoul(argv[3], 0, 0), t.data(), ts,
                                (u32)std::strtoul(argv[5], 0, 0), f)) {
                if (at < f.calls) { std::printf("a failed write was not seen\n"); return 1; }
            }
        }
        return 0;
    }
    if (what == "keys" && argc == 3) {
        std::vector<char> t = slurp(argv[2]);
        Span s[plan::SLOTS];
        u32 ignored = 0;
        if (!plan::object_slots(t.data(), (u32)t.size(), s, &ignored)) { std::printf("not a tape's file\n"); return 0; }
        std::printf("slots");
        for (u32 k = 0; k < (u32)plan::SLOTS; ++k) if (s[k].end) std::printf(" %u", k);
        std::printf("; ignored %u\n", ignored);
        return 0;
    }
    if (what == "check" && argc == 3) {
        std::vector<char> t = slurp(argv[2]);
        Span s[plan::SLOTS];
        u32 ignored = 0;
        std::printf("array %d object %d\n", plan::array_slots(t.data(), (u32)t.size(), s),
                    plan::object_slots(t.data(), (u32)t.size(), s, &ignored));
        return 0;
    }
    return 2;
}
