# Moveset integration — CNgee guide to tutorial lessons

## Source

GameFAQs, "Virtua Fighter 2 – Move List and Guide" by CNgee (Chia Jin Ngee),
Version 3.00, updated 04/27/1995 (revised Tue, Apr 11, 1995; completed Thu,
Apr 27, 1995). Source file: `~/workspace/user/files/pasted-text.txt`
(5,417 lines), read in full. It covers arcade VF2 2.0-era play; vf2-recomp
is the arcade Version 2.1 program, so every lesson is still draft content
needing a live playtest pass.

## Frame counts transfer directly

The guide's frame is 1/60s; the recomp runs at 57.52 Hz. Frame COUNTS
transfer directly — lesson data stays in frames, no conversion is applied.
Every lesson file header says this. Timing is the frames between a motion's
inputs, recovery the frames after it; a bracketed number is the whole-motion
window (the motion must be done within that many frames).

## How the guide's numbers were read

- Two numbers under a motion line: first = timing, second = recovery
  (e.g. `for, for+K` — `16 29` — timing 16, recovery 29).
- One number under a motion line: recovery (a single-motion move has no
  inter-input gap to time). E.g. Akira's elbow `for+P` shows only `25`,
  read as recovery 25, damage 19.
- A bracketed number is the whole-motion window (e.g. Yoho `(28)`),
  never a startup.
- A trailing `F` on recovery means a feet-position change; a trailing `D`
  means the character ends lying on the ground. The suffix is stripped from
  the `recovery` key and stated in the briefing prose instead.
- Where the guide gives no timing/recovery, the key is omitted — frame
  data and damage are never invented.
- `damage` holds a single number or a `lo-hi` range only. Multi-hit sums
  (`10+30`, `20+10+10`) cannot fit the key, so the key is omitted and the
  per-hit damage is stated in the briefing prose.
- `level` holds one of `H|M|L|G|n` only. Multi-hit level strings (`HH`,
  `HM`, `OL`) cannot fit the key, so it is omitted for strings.
- Notation mapped to parser tokens: for→`f`, back→`b`, down→`d`, up→`u`,
  `D` (defend)→`G`, `P`/`K` as-is, diagonals (`DOWN/FOR`)→`d+f`,
  `All` (all three buttons)→`P+K+G`. Rolls (`SCR`/`QCR`) are the literal
  stick path in direction steps (e.g. back→for half-circle is
  `b b+d d d+f f`). A single-step held direction (e.g. `BACK+P`) is the
  plain token (`b+P`): the parser judges the press, not the hold length.
- Briefings are authored teaching prose. No FAQ prose was pasted into any
  lesson file; only structured data (move name, level, damage, frames)
  comes from the guide.

## Moves extracted per fighter

Counted from the guide's per-character tables: every listed motion entry
across basics, hopping attacks, distance jumping attacks, turning attacks,
special moves and combos, reversal attacks, and throws. The common-moves
section (rising attacks, pounces) is shared, not per-fighter.

| Fighter | Guide moves listed | Lessons written | Phase 1 | Phase 2 |
|---|---|---|---|---|
| Akira Yuki | 49 | 12 (enriched, pre-existing set) | 3 | 9 |
| Pai Chan | 51 | 12 | 3 | 9 |
| Lau Chan | 54 | 12 | 3 | 9 |
| Wolf Hawkfield | 54 | 12 | 3 | 9 |
| Jeffry McWild | 58 | 11 | 3 | 8 |
| Kage-Maru | 69 | 12 | 3 | 9 |
| Sarah Bryant | 61 | 12 | 3 | 9 |
| Jacky Bryant | 71 | 12 | 3 | 9 |
| Shun Di | 60 | 11 | 3 | 8 |
| Lion Rafale | 60 | 12 | 3 | 9 |
| **Total** | **587** | **118** | **30** | **88** |

Each new file runs basics → specials → combos → throws, in the guide's own
order where sensible, and adds the universal basics (jab `P`, low jab `d+P`,
`P,K` string, throw `P+G`) where the fighter's own section lists them — all
ten fighters list all four, so no gap-filling was needed. This guide records
no opponent-specific combos (unlike the Gamest Combo FAQ behind Akira
lessons 11–12, which keep their "recorded against Akira" notes), so no
weight-class notes were needed on the nine new files.

## Akira discrepancies — draft vs guide, resolved in favour of the guide

The draft is `assets/tutorial/akira.txt` as written plus
`research/akira-lessons.md` in vf2-p2-tutorial (read-only reference).

| Move | Draft said | Guide says | Resolved as |
|---|---|---|---|
| Dashing elbow (lesson 6) | `akira.txt` sequence `f f f+P`, titled "Dashing elbow" (the research doc said `f,f+P`) | Dashing elbow is `for, for+P`; `for, for, for+P` is the Super dashing elbow. Damage 20-40, timing 16, recovery 23 | Sequence changed to `f f+P`; title kept; move "Dashing elbow strike", damage 20-40, timing 16, recovery 23. The draft was internally inconsistent; the guide settles it. |
| Single palm (lesson 9) | Level M (research doc table) | Level `n`, named "Dashing palm strike", recovery 26, damage 20-65 | Level `n`; move key uses the guide name "Dashing palm strike"; lesson title kept as "Single palm". |
| Body check (lesson 12 ender) | 20-80 (research doc table) | "Dashing body check", damage 20-28, window (28), recovery 42 | Guide wins: 20-28. No damage key on the combo lesson (multi-move); noted here for the playtest pass. |
| Throw (lesson 10) | 40, single value (Toshin Sotai) | "Trip and 2 punches", 20+10+10, recovery 113 | Agrees as a total (40). Damage key "20+10+10" (per-hit sum, as the guide prints it); move key uses the guide name; recovery 113 added. |
| Knee (lesson 7) | `K+G`, release G within 1 frame, 30, mid | `K+D, D`, timing 01, recovery 29F, damage 30, level M | Agrees. Recovery 29 added (feet change noted in briefing). The knee stays playable: the judge checks the `K+G` press and the one-frame release is on the player's honour until the RAM recon lands (briefing says so); it was briefly marked data-only during integration and reverted. Lesson 12 (knee into body check) likewise stays playable with the same caveat. |
| Yoho (lesson 8) | `d/f, d/f+P`, 50 | "Power uppercut", window (28), recovery 24, damage 50, level M | Agrees. Window 28 and recovery 24 added. |
| Elbow (lesson 5) | 19, mid | 19, level M, recovery 25 | Agrees. Recovery 25 added. |
| Jab / low jab / P,K / P,P | 10 / 10 / 10+30 / 10+12 | 10 / 10 / 10+30 / 10+12 | Agrees. P,K timing 20 recovery 22; P,P timing 20 recovery 18F (feet change noted in briefing). |

No briefing stated a wrong damage figure, so no briefing text needed a
damage correction beyond the lesson 6 sequence/briefing rewrite above.

## Data-only lessons and why

| File | Lesson | Move | Reason |
|---|---|---|---|
| pai.txt | 11 Ground punch | Punch fallen opponent | Needs a downed dummy; no P2 downed behaviour, so the hit cannot be judged. |
| pai.txt | 12 Reversal: grab and throw | Grab and throw | Reversal needs an incoming high attack; no P2 attack behaviour. (Guide recovery is also ambiguous: 66 or 70, so no `recovery` key.) |
| jeffry.txt | 11 Toe kick of doom | Toe kick of doom | Charge hold: hold DOWN, then quarter-circle roll to FOR+All — parser has no hold duration. |
| kage.txt | 12 Reversal: grab incoming fist | Grab incoming fist/palm | Reversal needs an incoming fist/palm attack; no P2 attack behaviour. |
| sarah.txt | 12 Ground kick | Kick fallen opponent | Needs a downed dummy; no P2 downed behaviour. |
| jacky.txt | 12 Ground kick | Kick fallen opponent | Needs a downed dummy; no P2 downed behaviour. |
| shun.txt | 11 Short range sweep | Single short range sweep | Needs Shun to have drunk once; parser has no drink state. |
| wolf.txt | 12 Ground elbow drop | Elbow drop on fallen opponent | Needs a downed dummy; no P2 downed behaviour. |

No phase-1 lesson is data-only. Lau and Lion have no data-only lessons:
every move placed for them is expressible with the current parser.

## Moves not placed in a lesson, and why

- **Hopping, distance-jumping and turning attacks (all fighters):** the
  guide lists them for everyone (e.g. hopping jab, overhead hammer,
  distance drop kick, turning punch), but v1 judging is input-only with no
  airborne or back-turned state, so a lesson could not verify the move was
  actually performed in context. Left out as a class, not per move.
- **Common moves (all fighters):** rising attacks (rising heel kick,
  rising sweep, roll-and-rise) and pounces (`up+P` / `UP+P`) need a
  rising or downed state the P2 behaviours do not provide. Unplaced.
- **Reversals (Wolf, Akira):** Wolf's "grab side kicks" and Akira's three
  reversals need an incoming attack; same reason as the data-only
  reversals above, but not even given data-only lessons — Akira's set was
  kept at its 12 lessons, Wolf's at 12 with the ground move taking the
  data-only slot.
- **Ground attacks (Lau, Kage, Jeffry, Shun, Lion):** Lau's foot stamp,
  Kage's heel smash, Jeffry's foot stomp, Lion's none listed, Shun's none
  listed — same downed-dummy reason as the data-only ground lessons;
  only one ground lesson per file was kept to hold the 8–12 lesson cap.
- **Everything else** is the 12-lesson cap: each fighter's table has
  49–71 moves and 11–12 lessons were written, so most specials, throws
  and strings are unplaced by design. Notable named ones left out:
  Akira's stun palm / Stun Palm of Doom routes, double palm, close-in
  ram; Pai's scissors kicks, kickflips, falling DDT; Lau's dashing knife
  hand; Wolf's Frankensteiner, Ghostbuster, Tombstone; Jeffry's triple
  headbutt, powerbomb; Kage's flying kick, flying corkscrew kick,
  double-roll routes; Sarah's tornado kick, shadow kicks; Jacky's
  lightning kicks, spinning mid-kick; Shun's handstand/bicycle kicks,
  breakdance sweep; Lion's spinning side attack, low wind-up attacks.
  The placed lessons favour the guide's basics, the signature mid
  (elbow/knee/uppercut), one throw, and one multi-hit string per fighter.

## Judgement calls worth knowing about

- Jacky's `P, K` appears twice in the guide: a close-range punch and
  side kick (`HM`, timing 20, recovery 19, 12+19) and a punch and
  crescent (`HH`, timing 20, recovery 18, no damage given). Lesson 3
  uses the close-range entry and says so in the briefing.
- Jacky's "Beat knuckle AKA bitch slap" is filed under the move name
  "Beat knuckle" (the guide's second half of the name is left out of
  the lesson file).
- Kage's roll-forward-and-sweep and Wolf's twirl-and-hurl / Lion's
  frontal piggyback use the literal stick path for `SCR` as the task
  specifies; whether discrete direction steps actually produce a roll
  in the recomp is a playtest question, flagged in each briefing by
  spelling the roll out.
- Shun's drink-gated moves (double/triple sweep, grab-and-fall drink
  note) are represented only by the single short range sweep lesson;
  the double and triple sweeps need two and three drinks and are
  unplaced.

## Self-check

`/tmp/check_lessons.py` (stdlib only) run over all 10 files: every key in
the allowed set; every `sequence` token splits on `+` into parts in
`{P,K,G,f,b,d,u}`; every lesson has title/briefing/objective/sequence/
repeat; lesson numbers unique per file; phase-1 lessons never data-only;
damage matches `^\d+(-\d+)?$`; timing/recovery/window are non-negative
ints; `next` chains forward with the last lesson pointing at itself.
Result: passed, 118 lessons total (30 phase 1, 88 phase 2, 8 data-only).

A follow-up pass filled the `level`/`damage` keys the first pass omitted on
multi-hit single moves (level strings like `HH`/`HM` and per-hit damage sums
like `10+30`, copied verbatim from the guide); the C++ parser accepts both
forms. One value is genuinely absent from the guide and stays absent: Lau
lesson 9 (Knife hand, punch and straight kick) has no damage line in the
guide (motion `down/for+P, P, K`, level `MHn`, timing `37 25 26`, then a
blank line where neighbouring moves print damage) — the test exempts that
one lesson by name rather than inventing a number. Timing is the frames
between a motion's inputs, not a startup, so no ordering holds against
recovery (the guide lists P,P as timing 20, recovery 18); the C++ test
checks a window only on a multi-step sequence instead.

Note: the in-tree C++ parser (`src/host/tutorial.cpp`) now knows the new keys
(`move`, `level`, `damage`, `timing`, `recovery`, `window`, `data-only`) and
`tutorial_test.cpp` checks all ten files — the C++ suite is the gate, not
the Python check above.
