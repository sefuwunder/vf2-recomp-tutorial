# Tutorial mode: finding the current-move field in work RAM

The tutorial mode's judging is input-only in Phase 1 (`src/host/tutorial.cpp`):
it matches player 1's pressed buttons against the lesson's sequence, then
confirms the hit by player 2's energy dropping (`+0x1ac` in the fighter
block). That works, but it cannot tell *which* move the buttons made — a jab
and an elbow both start with P, and a mistimed second press can look like the
right move. The fix is a field in work RAM that says which move a fighter is
doing now. This doc is the experiment to find it. It needs the real game
(`vf2.zip`, the player's own ROM) — it cannot run in the lab, which has no
ROM.

## What is known

- The fighter blocks live in work RAM at `0x510980` (player 1) and `0x512980`
  (player 2), as the i960 sees them. In a work-RAM dump those are offsets
  `0x10980` and `0x12980` (the `0x500000` base is the dump's start). Their
  known fields: `+0x1ac` energy (u16, little-endian), `+0x1b0` fighter
  number, `+0x1b1` fighter number without the costume, `+0x1b4` (see
  `src/machine/model2a.h` for the current reading).
- The game's move data is mapped only as numbers: the command dispatch at
  `0x1d1fc`, the global move numbering at `0x200d34c`, the fighter records at
  `0x200620c` (see `research/tutorial-mode.md` in the vf2-p2-tutorial repo for
  the full list).
- `tools/vf2run` is the tool for this experiment: it plays an input script
  (`--script`, the grammar in `src/host/input_script.h`) and dumps the whole
  work RAM at chosen frames (`--dump a,b` writes `fNNNNN_workram.bin` into
  `--out`, default `build/frames`). `tools/vf2detect` cannot do it: it runs
  two *random* players, and its candidate filter only prints bytes that go up
  by one or reset to zero — a move number jumps to arbitrary values, so it
  would be filtered out. (`vf2detect --watch 10980,...` is still useful
  afterwards, to watch a candidate offset change over a long random match.)

## The experiment

1. Build the game and `vf2run` (see the README), with the player's own
   `vf2.zip` in place.
2. Write a script that starts a versus match and throws one known move, on
   `tools/scripts/start_game.txt` as the template (it coins up, starts a 1P
   game and picks a fighter). For versus, add a second player after the
   first pick: `press start2 6`, wait, `press p2punch 4` to pick, wait for the
   round to start — then, at a known frame, one jab:
   ```
   at 3000
   press p1punch 4
   ```
   (The frame numbers depend on the waits above; find the round's first frame
   first with `--png` at a few frames and look at the pictures.)
3. Dump the work RAM just before the jab and while it is playing out:
   ```
   vf2run vf2.zip 3100 --script jab.txt --dump 2999,3010 --out /tmp/ram
   ```
   (`--dump` takes the frames at whose *end* the RAM is written; the jab
   pressed at frame 3000 is in the game by frame 3010.)
4. Compare the two dumps, looking only at player 1's fighter block
   (offsets `0x10980`–`0x10c00`):
   ```
   cmp -l /tmp/ram/f02999_workram.bin /tmp/ram/f03010_workram.bin
   ```
   (`cmp -l` prints the differing byte offsets in octal; convert to hex.)
   Most differing bytes are the animation timer and the idle-pose fields —
   they change every frame. The field you want is one that is steady while
   idle and takes a new value the moment the move starts.
5. Repeat with a different move — Akira's elbow (`f+P`, i.e. `press
   p1right+p1punch 4` in the script) — and then a throw (`P+G`). If the same
   offset takes a *different* value for each move, it is a move number (or an
   animation id): that is the field. If it takes the same value for every
   move but counts up while the move plays, it is a frame counter: useful,
   but it still cannot tell moves apart — pair it with the input sequence
   instead.
6. Repeat with a second fighter (Jacky, `f+P` elbow vs `P` jab): a field that
   takes the same values for the same move on both fighters is a global move
   number; one that differs per fighter is a per-fighter animation id. Both
   are usable — the lesson data just records which one it is.
7. Record the result: the offset (e.g. `+0x1xx`), the size (u8 / u16 / u32),
   the value for each of Akira's jab, elbow, knee, Yoho, single palm and
   throw, and whether it is a move number, an animation id, or a frame
   counter. Put the table in this doc.

## Wiring it in

`src/host/tutorial.h` has the hook ready: `CURRENT_MOVE_OFFSET` (currently
`-1`, "unknown") and `engine::ram_current_move()`. The change is one field:

1. Set `CURRENT_MOVE_OFFSET` to the offset found above (and `ram_current_move`
   to read it at the right size).
2. In `engine::step()`, when a sequence step matches, also check that
   `ram_current_move()` is the lesson's expected move (a new per-lesson field,
   e.g. `move <number>` in the lesson file) before counting the repetition.
3. Re-run `make test` (`tools/tutorial_test.cpp` has a `ram_current_move`
   check that expects `-1` today — update it to the found offset and add a
   case where the wrong move does not count).

Until that lands, the input-only judging stands: it is honest about what it
checks (the buttons, then the hit), and the lesson files say so in their
headers.
