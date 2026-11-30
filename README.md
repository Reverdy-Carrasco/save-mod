# save mod.pack

An [open-field](https://github.com/LaP0573/open-field) pack for the OP-1 Field (OS 1.7.3+0, base 30 or later) that keeps **with each tape**:
- the tape speed;
- the settings of Mixer pages 2 (EQ), 3 (FX) and 4 (master compressor);
- the master effect: which one, whether it is on, and a pack's effect riding it;
- the mixer's two memories, M1 and M2;
- from version 5, **the synth's and the drum's eight slots**, with their samples, in a folder of each tape's own; from version 7, all sixteen of them.

It changes **no place of the firmware**. It uses level 7 of the base (open-field's `docs/level-7.md`), which keeps a JSON member of the pack's own in the tape's file. The slots go into folders of the pack's own (level 3 of the base), which the pack writes with the firmware's own file calls.

There are two versions of the slots part. Only one of them goes into `user/pk/` at a time:

| File | Version | What it does with the slots |
|---|---|---|
| `save mod v7.pack` | 7 | Keeps each tape's sixteen slots in its folder. It writes nothing of the unit's own |
| `save mod v11.pack` | 11 | Does the same, and **puts a tape's slots back** when that tape is loaded, a synth slot's pack engine and packs' values with it |
| `save mod v13.pack` | 13 | Does what version 11 does (with version 12's fix), and also **shows each tape's slot files in the tape's own folder of the disk mode**. It changes two places of the firmware and does not go with `8 tracks` |
| `save mod v14.pack` | 14 | Does what version 13 does, and **drops the eight folders of the pack from the disk mode's root**. The slot files stay shown in each tape's own folder; on the unit's disk the pack keeps them in `user/pf/save-mod/tape-N/` (the pack declares no folder of its own). Files are moved at the first frame from the v13 path |

Versions 5 and 6, tried on a unit, kept only the slots that changed while a tape was loaded, so a tape took back few of its slots. Versions 7 and 9 replace them. Version 8 put a tape's sounds on its slots but did not have the slots' engines take them: the sound list showed the tape's sounds while the slots still played the ones before. Version 9 had the worker apply them, and the unit froze once while it was played during a put-back. Version 10 has the interface apply them, as it does for the sound list. Version 11 keeps with each synth slot the values the base keeps for its sound, the engine of a pack it rides among them, and puts the slot back through the firmware's own job of the sound list: with version 10 a slot that rode a pack's engine (`oud`, say) showed the tape's sound in the list but played the unit's dsynth.

## What it does

Each tape's file gets a member `save_mod`:

```json
"save_mod": {"eq":[0,0,0],"fx":[0,0,0,0,0,0,0,0],"fx_active":1,"fx_effect":"ping","fx_type":"delay",
             "m1":{"has_data":1,"params":[0,32767,23538,32767,0,0,0,0],"subscreen":1},
             "m2":{"has_data":0,"params":[0,0,0,0,0,0,0,0],"subscreen":0},
             "master":[0,0,0,0],"tape_speed":0,"version":3}
```

| Member | What it holds |
|---|---|
| `eq` | Mixer page 2: the master EQ, 3 values |
| `fx` | Mixer page 3: the master effect's 8 values |
| `fx_active` | Mixer page 3: the master effect switched on (1) or off (0) |
| `fx_effect` | a pack's effect riding the master, by its name in the unit's list (for instance a wagon effect of `fx train`). Left out when none rides it |
| `fx_type` | the unit's own effect on the master (the one a pack's effect rides, when one does), by the name `op1.json` gives it: `delay`, `grid`, `punch`, `phone`, `spring`, `mother`, `nitro`, `cwo`, `vocoder`, `terminal`, `fazer` |
| `m1`, `m2` | the mixer's two memories, the M1 and M2 keys under knobs 7 and 8 on the tape and mixer pages. Each holds whether it is set, its 8 values, and the mixer page it brings back (0 levels, 1 EQ, 2 effect, 3 compressor), as `op1.json` keeps them under `trick_1` and `trick_2` |
| `master` | Mixer page 4: the master compressor, L, R, drive, release |
| `tape_speed` | the tape speed, in semitones × 1024, from −24 to +12 semitones |
| `version` | the member's form, 3. Forms 1 and 2, written by earlier versions of the pack, are still read |

The values of `eq`, `fx`, `master` and of the memories' `params` are the same signed 16-bit numbers the unit writes into `op1.json`.

- **A tape is loaded** (a switch to another tape, a new tape or a copy): it takes its own values when it has a `save_mod`.
  - **A pack's effect** (`fx_effect`) is put on the master the way the unit's list puts it on. When that pack is not installed, the unit's own effect under it (`fx_type`) is put on instead, and the log says so once.
  - **One of the unit's own effects** is put on the way the unit's own load of `op1.json` puts it on. A pack's effect riding the master is then taken off. When it rides the very effect the tape keeps, the pack puts another effect on for one frame so that the base takes the ride off, then the tape's.
  - **Then the rest is set:** the 8 effect values, the 4 knob values held to the active effect's ranges, the switch, and M1 and M2.
  - **A tape with no `save_mod`** (an older tape, or a new one) takes the values the unit had at the start, those of `op1.json`, and keeps them from then on.
  - **A tape written by an earlier version** (form 1 or 2) keeps what it holds. A pack's effect on the master and M1/M2 stay as they are, and the switch takes the start's value. A form 1 tape, which keeps no effect, also keeps the active effect and its values.
- **A setting changes:** a value on one of the three pages, the effect or its switch, M1 or M2 set or cleared, or the tape speed. The tape's value follows, and is written into the file when the unit writes the tape. The unit decides when.
- **A file edited by hand:**
  - a tape speed out of range is brought back into `[-24, +12]` semitones;
  - `fx_active` other than 0 counts as 1;
  - a memory's values are held to 16 bits, and a page other than 0 to 3 counts as 0;
  - an effect name the unit does not know leaves the active effect as it is;
  - a member that has none of the three forms (a memory missing one of its three members, say) is ignored as a whole, and the tape takes the values of the start.

## The slots kept with each tape (versions 5 to 8)

Each tape has a folder of its own on the unit's disk, `user/pf/save-mod/tape-1/` to `user/pf/save-mod/tape-8/`, for tapes 1 to 8 of the tape list. From version 14 those folders are inside the pack's own folder and the pack declares no folder of its own in the disk mode, so none of this shows at the root of the disk mode. Up to version 13 the folders stood under `user/pf/save-mod-tape-N/` and were shown in the disk mode as `save mod tape 1` to `save mod tape 8`; the files are moved at the first frame of version 14. A folder holds, under the unit's own names:

| File | What it holds |
|---|---|
| `synth_slots.json`, `drum_slots.json` | The slots the tape keeps: a JSON object whose members `"0"` to `"7"` are slots 1 to 8. Each is the slot's object as the unit wrote it in its own `user/synth_slots.json` or `user/drum_slots.json`, byte for byte |
| `synth_N.raw`, `drum_N.raw` | The sample of a kept slot that plays the synth's sampler or the drum's sampler: a copy of the unit's `user/audio/synth/synth_N.raw` or `user/audio/drum/drum_N.raw`, N the slot from 0 |
| `old_<name>` | What the folder held before the unit made a new tape (or a copy) under that number |

```json
{
"3": { "adsr": [64, 16320, 0, 14784, 9216, 64, 18432, 16485], "name": "gauss bass", "type": "phase", ... },
"7": { "name": "voices", "type": "sampler", ... }
}
```

- **A tape whose folder does not hold its sixteen slots** (the first time the pack sees it, or a folder written by version 5 or 6): once the tape is loaded, and after the put-back of what the folder holds, all sixteen slots are taken as the unit has them, with their samples. The log says `save_mod_slots: all eight synth slots kept with tape N from now on`, and the same for the drum. With samples of a few megabytes this takes some seconds, in the background.
- **A slot changes** on the tape that is loaded: a sound loaded on it, a knob turned, a sample dropped. Once the unit has written its own file, the tape's folder takes that slot within a second or so: its sample first, then its object. 
- **The unit makes a tape** (a new tape, or a copy): the folder of that number held a tape that is gone. Its files are renamed `old_<name>`, and the folder takes the slots as the unit has them. A copy of a tape does not carry its slots.
- **Another tape is loaded (versions 6, 8, 9, 10 and 11):** each slot the tape's folder keeps, and that differs from the unit's, is put back. The log names each one: `save_mod_slots: synth slot 2 of tape 3 to be put back: 'cermon'`. Its sample is copied into `user/audio/` first. Then the firmware's own worker, the thread the unit loads its sounds on, writes the slot into the unit's file, puts the sound on the slot, reads its sample back. Then the slot's engine takes the sound, through the interface's own thread, as after a load from the sound list: at once for the slot in use when the unit is on its instrument, and for another slot as soon as it is chosen. Only the slot in use is heard, so a slot not chosen yet plays the tape's sound from its first note. 
- **A synth slot's pack values (version 11).** The firmware keeps of a slot's sound only the members it knows. The base keeps the others in a file of its own, `user/pf/.sounds`: the engine of a pack the slot rides (`op1f_engine`) and the values of the packs' keys of level 7, each row marked with the sound's `name` and `type`. Version 11 reads that file with the unit's, and keeps a synth slot's values in front of its object in the tape's file, the way a preset saved with them holds them:

  ```json
  "1": {"op1f_engine":"oud", "adsr": [...], "name": "oud lead", "type": "dsynth", ...}
  ```

  A row whose mark is not the slot's sound is another sound's, and is not taken. A change of the values alone (another engine, the same knobs) is taken as a change of the slot. When such a tape is loaded, each synth slot that plays no sampler goes back through the firmware's own job of the sound list, the one a pick in the list posts, with the slot's object as the preset it reads (a file `tmp/smod_N.json`, taken off afterwards). The base sees the load where it watches the list: it sets the slot's ride (`engine: synth 2 rides 'oud'` in the log), its values, and tells the packs. The list's job sets the slot's `original_folder` to the folder of that file; the pack gives the slot the tape's `original_folder` back right after it. A synth sampler's slot and the drum's slots go back as in version 10: the base does not see them, and their packs' values do not follow the tape. A pack's engine that is not installed leaves the slot silent, as the base does for any sound that names it.
- **A file edited by hand:** a member other than `"0"` to `"7"`, or one that is not an object, is ignored and said once in the log. A slot with no `type`, or a sampler slot whose sample is not in the folder, is not put back.
- **The disk mode:** nothing is written while it is open. A copy under way is given up, its temporary file removed, and taken again once the disk mode closes.

The log's lines begin with `save_mod_slots:`. At the start: `save_mod_slots: version 7, the slots kept with each tape; the unit is on tape 1` (or version 11). A put-back ends with `save_mod_slots: synth: 3 slot(s) of tape 1 put back, 2 through the sound list`.

What the folders cost: up to 18 files a folder, a sampler slot's sample each (a drum kit's can be 3.5 MB), so some tens of megabytes a tape. A sample is copied 64 KiB a frame for a whole set or a put-back, 32 KiB a frame for one slot that changed. The pack keeps 192 KiB of working memory for its texts and copies.

## The slots in the tape's own folder of the disk mode (version 13 and later)

In the disk mode, each tape's folder under `tapes` (`tape1` to `tape8`) holds, beside the unit's `tape.json`, `readme.txt` and `track_1.wav` to `track_4.wav`, the files of that tape's folder of the pack that are on the disk, flat, under their names: `synth_slots.json`, `drum_slots.json`, `synth_0.raw` to `synth_7.raw` and `drum_0.raw` to `drum_7.raw` (at most 18; `old_` files are not shown). They are the files of `user/pf/save-mod/tape-N/` (up to version 13: `user/pf/save-mod-tape-N/`), read and written through the firmware's own file class: a JSON file copied to the computer, changed and copied back lands in the tape's folder of the pack, and is taken the next time that tape is loaded. A name of the eighteen that the computer brings to a tape folder gets its file there (the pack's folder of that tape is made first when it is not there).

Up to version 13 the same files were also shown in eight folders of the pack's own at the root of the disk mode, `save mod tape 1` to `save mod tape 8`. Version 14 drops those: the pack declares no folder of its own, so none of them appears, and the files only show in `tapes/tape1` to `tapes/tape8`. The pack's own storage moves from `user/pf/save-mod-tape-N/` to `user/pf/save-mod/tape-N/`, inside the pack's own folder (which the disk mode does not list the contents of): the move happens at the first frame of the pack, once, idempotently, and the log names how many files moved and on how many tapes. The v13 folders are handed to the firmware's remove; a filesystem that holds rmdir behind the same syscall takes them off, one that does not leaves them empty and unused (not shown in the disk mode, since the v14 card declares no folder).

This takes two places of the firmware, each an 8-byte jump to a stub of `examples/save-mod/mtp.s` (`examples/save-mod/profile.json` says which, in words and checksums):

| Place | Where | What the stub does |
|---|---|---|
| `0x8fcaf730` | the builder of a tape's folder in the disk mode, at the test that ends its loop over the four track files | the firmware's own test; at the loop's end, adds the pack's files of that tape that are on the disk |
| `0x8fcbbb86` | the search of a tape folder's file by its name, behind the comparison with `track_4.wav` | for one of the eighteen names, answers a file object made as the firmware makes the one of `tape.json`; otherwise the firmware's not-found |

Both places are also changed by `8 tracks` (for its track files 5 to 8). The loader refuses a second pack on a place another pack holds, so version 13 and `8 tracks` are not installed together: use version 11 with `8 tracks`. Removing version 13 or 14 leaves the files on the disk; version 14 leaves them under `user/pf/save-mod/tape-N/`, where a later install reads them back.

**Removing version 14 cleanly:** take the pack out of `user/pk/`, then delete the folder `user/pf/save-mod/` in the bootloader's drive mode (or from the open-field tools) if you want a fully clean disk. The files are never shown in the disk mode once the pack is gone (the pack declared them nowhere), so there is nothing to clean from the disk mode itself.

## Backward compatibility

The base writes only the member `save_mod` and never touches a member of the unit's own. Without the pack, or without open-field, the firmware reads the file as it always does and ignores `save_mod`. Once the pack is removed, the base still keeps the member with the tape.

Going back from version 4 to version 3 of the pack: version 3 does not read form 3, so tapes written by version 4 then take the values of the start. Nothing is damaged, and the next save under version 3 writes form 2. Version 4 reads all three forms.

Versions 5 to 8 keep the member `save_mod` exactly as version 4 does (form 3). Going back to version 4 leaves the tapes' folders on the disk: nothing reads them, and the slots stay as the unit has them. The folders are no longer shown in the disk mode once no pack lists them; they can be deleted in the bootloader's drive mode.

What versions 6, 8, 9, 10 and 11 write of the unit's own: `user/audio/synth/synth_N.raw` and `user/audio/drum/drum_N.raw` of the slots it puts back, through a temporary file renamed over each; and, through the firmware's own call, the slot's object in `user/synth_slots.json` or `user/drum_slots.json`. Version 11 also writes `tmp/smod_N.json`, the preset the list's job reads, and takes it off. Versions 5 and 7 write neither.

## Install

Requirements: OS 1.7.3+0, open-field installed with base 30 or later, `base.pack` in `user/pk/`. Versions 5 and 6 were built against open-field 0.26 (base 44).

Before version 11, copy the unit's `user/synth_slots.json`, `user/drum_slots.json` and `user/audio/` to a computer (the bootloader's drive mode shows them), and for version 11 the base's `user/pf/.sounds` too.

1. Take any other `save mod` pack out of `user/pk/`: only one version at a time.
2. Copy `save mod v7.pack` (or `save mod v11.pack`) into `user/pk/`.
3. Eject and reboot. At start-up the log says `keeps: 'save mod' keeps 1 value(s) in tapes`, `folders: 'save mod tape 1' folder 1 of 8 ...`, `save_mod: the values of the start kept`, then `save_mod_slots: version 7, ...` (or 11).

To remove it: delete the file and reboot. To undo what version 11 put on the slots, copy the saved `user/synth_slots.json`, `user/drum_slots.json`, `user/audio/` and `user/pf/.sounds` back.

If anything goes wrong, hold the Help key at start-up: the unit starts without any pack, and nothing is erased.

## Compatibility

Up to version 12 no place of the firmware is changed, so the pack cannot collide with another pack. Version 13 changes two (above), which `8 tracks` changes too. Versions 5 to 8 call functions of the firmware by their address, as version 4 already did: the list is at the top of `examples/save-mod/tape-plan.cpp`. Tried on a unit together with `fx train`, `lfo`, `master mod`, `sidechain` and `garden`.

- **What it asks of the base:** `op1f_rack_at` and `op1f_rack_list`, the base's list of the packs' effects, which any pack may read.
- **How it puts a pack's effect on the master:** through the mixer controller's word that the base stands in (its `op1f_fx_master_pick`), read as the unit holds it. The pack names no function of the base that the base does not offer. If a later base stops standing in that word, a pack's effect is no longer put back, but nothing else breaks.
- **What happens to a pack's effect already on the master:** when the pack puts one of the unit's own effects on the master, the base takes it off, as it does when the unit, MIDI or `fx train` changes the effect.
- **Choosing an effect clears memories of page 2:** putting a pack's effect on clears any memory of the effect page, as choosing an effect on the unit does. The tape's memories are set right after it.
- **The member's name,** `save_mod`, is the pack's own.
- **Other packs:** another pack that also writes the master EQ, effect, compressor or memories when a tape loads would compete with this one.

## Build

In a clone of open-field with the toolchain installed (`docs/build.md`):

```bash
cp -r <this repository>/examples/save-mod examples/
```

```bash
python -I tools/pack_build.py build3 --recipe examples/save-mod/recipe-a.json --profile profiles/op1f-1.7.3.json --out "out/save mod v7.pack"
```

```bash
python -I tools/pack_build.py build3 --recipe examples/save-mod/recipe.json --profile examples/save-mod/profile.json --out "out/save mod v13.pack"
```

The tests of the slots' part run on a computer with g++ and Python, without the unit and without open-field:

```bash
python -I tests/run-tape-plan-tests.py
```

Given a unit's own `user/synth_slots.json` and `user/drum_slots.json` (kept outside this repository), it runs on them too:

```bash
python -I tests/run-tape-plan-tests.py <synth_slots.json> <drum_slots.json>
```

## Status

- **Version 14**: sources only, not yet built. Changes the recipe's `card.folders` to the empty list (the pack declares no folder of its own in the disk mode), the storage path to `user/pf/save-mod/tape-N/`, and adds a one-shot migration at the first frame from the v13 path. Tests of the slot part (`tests/run-tape-plan-tests.py`) pass on the v14 paths; tests of the disk mode part pass with the sources updated. **Not built, not run on a unit.**
- **Version 13**: built and checked with `pack_build.py check`: format 3, 2 places of the firmware, both with their sums as the OS 1.7.3+0 file has them, none of base 44's or base 49's. The disk mode's part was tested on a computer only (tests/mtp-test.cpp, over stand-ins of the firmware's calls); versions 11's tests still pass. **It has not run on a unit yet.** Built with the same Linux toolchain as `out/save mod v11.pack`, which it rebuilds byte for byte. Version 12's sources did not build (their card still said version 11); version 13 writes the card again.
- **Version 11**: built and checked with `pack_build.py check`, 0 places of the firmware. Its texts, the reading of the base's file and its frames were tested on a computer only, over a disk in memory and a stand-in of the list's job and of the base. **It has not run on a unit yet.** `out/save mod v7.pack` is version 7 as built from the sources of version 10; the sources of version 11 build a version 7 that does the same.
- **Version 10** ran on a unit (open-field 0.26, base 44): with the unit's own engines the slots put back played the tape's sounds; a slot whose sound rides a pack's engine showed its name but played the unit's dsynth.
- **Version 8** ran on a unit: each tape's folder took its slots, but the slots put back were not played: the sound list showed them, the engines did not take them. Version 9 adds the engine's take, the call the unit makes after such a put.
- **Version 9** ran on a unit: the slots put back played the tape's sounds. The unit froze once, while it was played during the put-back of a drum kit; the worker then applied the engines while the notes played.
- **Version 7** (all sixteen slots): built and checked with `pack_build.py check`, 0 places of the firmware. Their texts and their frames were tested on a computer only, over a disk in memory that stands in for the unit's. It has not run on a unit.
- **Version 6** ran on a unit (OS 1.7.3+0, open-field 0.26, base 44): the slots that changed were taken into the folders with their samples, and a tape's put-back ran (the firmware read a drum slot's sample back). It kept only the slots that changed on each tape, so most slots did not come back with a tape; versions 7 and 8 keep them all. One frame of its took 187 ms at a put-back, and one 672 ms as the disk mode opened.
- **Version 4 of the pack** (member form 3): tried on a unit (OS 1.7.3+0, open-field 0.12, base 30). The tape speed, the EQ, the master effect with its values, its switch and a pack's effect riding it, the compressor, and M1 and M2 come back with each tape. Built and checked with `pack_build.py check`; the member's text, its three forms and the way the effect is put on were also tested on a computer.
- **Version 3** (member form 2): tried on a unit. It keeps everything but the effect's switch, a pack's effect on the master and M1/M2.
- Versions 1 and 2 are not to be used:
  - version 1 did not keep the master effect, and could put one effect's values on another; a freeze was seen with it while changing the effect;
  - version 2 brought back another effect than the one saved.
- `out/save mod.pack` was built with a Blackfin toolchain compiled on Linux from the fork open-xy pins. With that toolchain, open-field's loader and examples come out byte for byte the same as the kept ones; only `base.pack` differs slightly. A build with the Windows reference toolchain may give a different but equivalent file.

## Licence

MIT, see [LICENSE](LICENSE).
