"""Tests of the slots' texts (examples/save-mod/tape-plan.h) on a computer.

    python -I tests/run-tape-plan-tests.py [<user/synth_slots.json> <user/drum_slots.json>]

With no files it runs on the made-up slots files under tests/fixtures. Given a unit's own two files (kept outside
this repository), it runs on those as well. It builds tests/tape-plan-test.cpp with the computer's g++ and holds every
text the pack would write against Python's own JSON reader.
"""

import json
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
FIXTURES = os.path.join(HERE, "fixtures")
failures = []


def check(what, ok, more=""):
    print(("ok    " if ok else "FAIL  ") + what + (": " + more if more and not ok else ""))
    if not ok:
        failures.append(what)


def run(exe, *args):
    done = subprocess.run([exe] + list(args), capture_output=True, text=True)
    return done.returncode, done.stdout


def unit_file(exe, work, path, kind):
    name = os.path.basename(path)
    with open(path, "rb") as f:
        data = json.loads(f.read().decode("utf-8"))
    split = os.path.join(work, "split-" + kind + "-" + str(abs(hash(path))))
    os.makedirs(split)
    code, out = run(exe, "split", path, split)
    check(name + ": read as eight slots", code == 0 and len(data) == 8, out)
    if code:
        return data
    raw = open(path, "rb").read()
    for k in range(8):
        piece = open(os.path.join(split, "slot_%d.json" % k), "rb").read()
        check(name + ": slot %d is the same object" % k, json.loads(piece.decode("utf-8")) == data[k])
        check(name + ": slot %d is the file's own bytes" % k, piece in raw)
        typ = open(os.path.join(split, "type_%d.txt" % k)).read()
        check(name + ": slot %d's type" % k, typ == data[k].get("type", ""), typ)
    for mask in (0x00, 0x01, 0x81, 0xff, 0x5a):
        tape = os.path.join(work, "tape-%s-%02x.json" % (kind, mask))
        code, _ = run(exe, "tape", path, hex(mask), "-", "0", tape)
        text = open(tape, "rb").read()
        got = json.loads(text.decode("utf-8"))
        want = {str(k): data[k] for k in range(8) if mask >> k & 1}
        check(name + ": tape's file of slots %02x" % mask, code == 0 and got == want)
        code, out = run(exe, "keys", tape)
        check(name + ": tape's file of slots %02x read back" % mask,
              out.strip() == "slots" + "".join(" %d" % k for k in range(8) if mask >> k & 1) + "; ignored 0", out)
        for k in range(8):
            if mask >> k & 1:
                piece = open(os.path.join(split, "slot_%d.json" % k), "rb").read()
                check(name + ": slot %d kept byte for byte in %02x" % (k, mask), piece in text)
    # Taken from the unit over what the tape kept, and kept where the unit gives nothing.
    old = os.path.join(work, "old-%s.json" % kind)
    with open(old, "w") as f:
        f.write('{"2": {"name": "an older sound", "type": "x"}, "5": {"name": "kept", "type": "y"}}')
    tape = os.path.join(work, "merged-%s.json" % kind)
    code, _ = run(exe, "tape", path, "0x05", old, "0x24", tape)
    got = json.loads(open(tape, "rb").read().decode("utf-8"))
    check(name + ": taken over kept, and kept as it was",
          code == 0 and got == {"0": data[0], "2": data[2], "5": {"name": "kept", "type": "y"}}, json.dumps(got)[:200])
    return data


def main():
    with tempfile.TemporaryDirectory() as work:
        exe = os.path.join(work, "tape-plan-test")
        build = subprocess.run(["g++", "-std=gnu++11", "-O2", "-Wall", "-Wextra", "-Werror", "-o", exe,
                                os.path.join(HERE, "tape-plan-test.cpp")], capture_output=True, text=True)
        check("the test builds", build.returncode == 0, build.stderr)
        if build.returncode:
            return 1
        files = [(os.path.join(FIXTURES, "synth_slots.json"), "synth"), (os.path.join(FIXTURES, "drum_slots.json"), "drum")]
        if len(sys.argv) == 3:
            files += [(sys.argv[1], "synth"), (sys.argv[2], "drum")]
        for path, kind in files:
            unit_file(exe, work, path, kind)

        def write(text):
            p = os.path.join(work, "case.json")
            with open(p, "w") as f:
                f.write(text)
            return p

        hostile = [
            ('{"0": {"type": "a"}, "8": {"type": "b"}, "x": {}, "1": 3, "0": {"type": "c"}, "12": {}}', "slots 0; ignored 5"),
            ('{}', "slots; ignored 0"),
            ('  {"7": {"s": "a \\" } brace"}}  \n', "slots 7; ignored 0"),
            ('{"0": {"type": "a"}', "not a tape's file"),
            ('{"0": {"type": "a"}} trailing', "not a tape's file"),
            ('[{"type": "a"}]', "not a tape's file"),
            ('{"0": {"a": [1, 2}}', "not a tape's file"),
            ('', "not a tape's file"),
        ]
        for text, want in hostile:
            code, out = run(exe, "keys", write(text))
            check("a tape's file edited by hand: %r" % text[:40], out.strip() == want, out)
        arrays = [
            ("[" + ",".join(['{"type": "a"}'] * 8) + "]", "array 1 object 0"),
            ("[" + ",".join(['{"type": "a"}'] * 7) + "]", "array 0 object 0"),
            ("[" + ",".join(['{"type": "a"}'] * 9) + "]", "array 0 object 0"),
            ("[" + ",".join(['{"type": "a"}'] * 7) + ",3]", "array 0 object 0"),
            ("[" + ",".join(['{"type": "a"}'] * 8), "array 0 object 0"),
            ("[]", "array 0 object 0"),
        ]
        for text, want in arrays:
            code, out = run(exe, "check", write(text))
            check("the unit's file of another form: %r" % text[-24:], out.strip() == want, out)
        # v11: each synth slot merged with the base's values of it, held against Python's reading of both files.
        out = os.path.join(work, "values")
        os.makedirs(out)
        synth = os.path.join(FIXTURES, "synth_slots.json")
        sounds = json.load(open(os.path.join(FIXTURES, "sounds.json"), "rb"))
        code, printed = run(exe, "values", synth, os.path.join(FIXTURES, "sounds.json"), out)
        # Rows of the synth whose mark is the slot's sound and whose values hold something: 1 and 2 (3's mark is an
        # older sound's, 4's row is the drum's, 5's values are empty, 7's row is matched by its escaped name).
        check("the slots with the base's values", code == 0 and printed.strip() == "values 1 2 7", printed)
        units = json.load(open(synth, "rb"))
        for k in range(8):
            text = open(os.path.join(out, "merged_%d.json" % k), "rb").read().decode("utf-8")
            got = json.loads(text, object_pairs_hook=list)
            want_values = []
            for row in sounds["slots"]:
                if row["host"] == 0 and row["slot"] == k and row["name"] == units[k].get("name", "")[:47] and \
                   row["type"] == units[k].get("type", "") and row["values"]:
                    want_values = list(row["values"].items())
            want = [(n, json.loads(json.dumps(v), object_pairs_hook=list)) for n, v in want_values]
            want += json.loads(json.dumps(units[k]), object_pairs_hook=list)
            check("synth slot %d merged: the values first, then the slot's members" % k, got == want, text[:160])
        # The pack's frames over a disk in memory, for version 7 (no put-back) and version 11.
        for restore in (0, 1):
            sim = os.path.join(work, "tape-plan-sim-%d" % restore)
            built = subprocess.run(["g++", "-std=gnu++11", "-O1", "-Wall", "-Wno-unused-function", "-Werror",
                                    "-DTAPE_PLAN_RESTORE=%d" % restore, "-o", sim, os.path.join(HERE, "tape-plan-sim.cpp")],
                                   capture_output=True, text=True)
            check("the simulation of version %d builds" % (11 if restore else 7), built.returncode == 0, built.stderr)
            if built.returncode:
                continue
            for synth, drum in [(files[i][0], files[i + 1][0]) for i in range(0, len(files), 2)]:
                done = subprocess.run([sim, synth, drum], capture_output=True, text=True)
                for line in done.stdout.splitlines():
                    if line.startswith("FAIL"):
                        failures.append(line)
                        print(line)
                check("version %d's frames on %s" % (11 if restore else 7, os.path.basename(os.path.dirname(synth)) or synth),
                      done.returncode == 0, done.stdout[-300:])
        # Version 13's disk mode part (examples/save-mod/mtp.cpp) over the stand-ins of tests/mock-mtp.h.
        mtp = os.path.join(work, "mtp-test")
        built = subprocess.run(["g++", "-std=gnu++11", "-O2", "-Wall", "-Wextra", "-Werror", "-o", mtp,
                                os.path.join(HERE, "mtp-test.cpp")], capture_output=True, text=True)
        check("the disk mode's part of version 13 builds", built.returncode == 0, built.stderr)
        if not built.returncode:
            done = subprocess.run([mtp], capture_output=True, text=True)
            for line in done.stdout.splitlines():
                if line.startswith("FAIL"):
                    failures.append(line)
                    print(line)
            check("version 13's disk mode part", done.returncode == 0, done.stdout[-300:])
    print("%d failure(s)" % len(failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
