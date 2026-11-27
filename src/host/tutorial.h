// The in-game tutorial mode (Phase 1): lessons with a scripted second player,
// judged from the player's inputs and the game's work RAM.
//
// The core here is deliberately free of SDL and RmlUi: it takes the game's work
// RAM and P1's pressed bits each frame and returns P2's pressed bits, so the
// lesson parser, the judging state machine and the P2 driver are all
// unit-testable without the game (tools/tutorial_test.cpp). The host
// (src/host/main.cpp) owns the menu, the settings and the HUD; it calls
// engine::step() next to the fight-cheats call, offline only.
//
// Judging in v1 is input-only plus a RAM outcome check: the player's input
// sequence must match the lesson's, and P2's energy must drop after it (the
// hit landed). The current-move RAM field is not known yet, so there is a
// hook for it (CURRENT_MOVE_OFFSET) and no more: see docs/tutorial-ram-recon.md
// for the experiment that finds it.
//
// All timings are in frames at 57.52 Hz (FRAME_HZ) — never 60 fps.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace tutorial {

// 57.52 Hz: the Model 2 board's frame rate (main.cpp's FRAME_HZ). A 2-second
// beat is 115 frames, not 120.
constexpr double FRAME_HZ = 16000000.0 / (656.0 * 424.0);

// The ten fighters with lesson files (assets/tutorial/<name>.txt), in the
// guide's order. The host loads this explicit list (no directory listing:
// on Android the assets live inside the APK).
constexpr const char *kFighters[] = { "akira", "pai", "lau", "wolf", "jeffry",
	"kage", "sarah", "jacky", "shun", "lion" };
constexpr int kFighterCount = 10;
// The fighter's index in kFighters, or -1 when it isn't one.
inline int fighter_index(const char *name)
{
	for (int i = 0; i < kFighterCount; i++)
		if (!strcmp(name, kFighters[i])) return i;
	return -1;
}
// The fighter's display name (as the guide lists them).
inline const char *fighter_display(const char *name)
{
	if (!strcmp(name, "akira")) return "Akira Yuki";
	if (!strcmp(name, "pai")) return "Pai Chan";
	if (!strcmp(name, "lau")) return "Lau Chan";
	if (!strcmp(name, "wolf")) return "Wolf Hawkfield";
	if (!strcmp(name, "jeffry")) return "Jeffry McWild";
	if (!strcmp(name, "kage")) return "Kage-Maru";
	if (!strcmp(name, "sarah")) return "Sarah Bryant";
	if (!strcmp(name, "jacky")) return "Jacky Bryant";
	if (!strcmp(name, "shun")) return "Shun Di";
	if (!strcmp(name, "lion")) return "Lion Rafale";
	return name;
}

// The players' port bits, as input_script.cpp's button table: punch 0x01, kick
// 0x02, guard 0x04, down 0x10, up 0x20, right 0x40, left 0x80. The same bits
// for P1 (IN1) and P2 (IN2). These are pressed bits (set = pressed), as
// read_inputs() returns them — the board itself is active low, the merge in
// main.cpp takes care of that.
constexpr uint8_t PUNCH = 0x01, KICK = 0x02, GUARD = 0x04;
constexpr uint8_t DOWN = 0x10, UP = 0x20, RIGHT = 0x40, LEFT = 0x80;

// Work RAM as the host reads it (model2a.cpp:383): an address A is at
// ram[A - 0x500000].
constexpr uint32_t RAM_BASE = 0x500000;
constexpr uint32_t RAM_GAME_MODE = 0x2b;    // 9 in a fight (model2a::game_mode)
constexpr uint32_t RAM_ROUND_STAGE = 0x30;  // 9 while the round is on
constexpr uint32_t RAM_VERSUS = 0x56;       // 1 in a 2P select, 0 in a 1P game
constexpr uint32_t RAM_FIGHTER_P1 = 0x804;  // pointer to P1's fighter block
constexpr uint32_t RAM_FIGHTER_P2 = 0x808;  // pointer to P2's fighter block
constexpr int FIGHTER_ENERGY = 0x1ac;       // 16-bit, at the fighter's block
constexpr int FIGHTER_NUMBER = 0x1b0;       // Akira 0, Jacky 1, ... Lion 10

// TODO(ram-recon): the current-move field in the fighter's block — the offset
// is not known yet (docs/tutorial-ram-recon.md: the experiment that finds it
// with tools/vf2detect and the player's own ROM). While it is -1,
// ram_current_move() returns -1 and v1 judging is input-only; when the recon
// finds the field, set this to the offset and the judge can require the
// performed move's number as well as the input sequence.
constexpr int CURRENT_MOVE_OFFSET = -1;

// How long a lesson's input sequence may stall between steps (2 s), and how
// long after the last step a hit may land and still count (about 1 s).
constexpr uint64_t STEP_TIMEOUT_FRAMES = 115;
constexpr uint64_t HIT_WINDOW_FRAMES = 60;

// P2's behaviour during a lesson (the six from the external tutorial script,
// made reactive: they run from the lesson's start frame, not from the boot).
enum class behaviour { standing, block, walk_in, metronome, low_attack, thrower };

// One step of a lesson's input sequence: the buttons pressed together
// (e.g. P, d+P, P+G, f+P). Directions assume P1 on the left, facing right.
struct step { uint8_t mask = 0; };

struct lesson
{
	int number = 0, phase = 1;
	std::string fighter = "akira", dummy = "akira";
	std::string title, briefing, objective, success, fail;
	behaviour p2 = behaviour::standing;
	std::vector<step> sequence;   // in order; one entry per input step
	int repeat = 1;               // times the sequence must complete (each confirmed by a hit)
	int next = 0;                 // 0: number + 1
	// The move taught, from the CNgee guide (docs/moveset-integration.md):
	// its name, attack level (H/M/L/G/n as the guide lists it), damage
	// points ("30", a range "20-28", or a per-hit sum "10+30"), and timing/recovery frames where
	// the guide gives them (-1: not available — never invented). `window`
	// is the guide's bracketed whole-motion window. Frame counts transfer
	// directly from the arcade's 60 fps to the recomp's 57.52 Hz.
	// `data_only` is non-empty when the lesson is data only, not playable:
	// the reason says what parser support its input needs (a charge hold,
	// a one-frame release). The menu never lists it and arm() refuses it.
	std::string move, level, damage, data_only;
	int timing = -1, recovery = -1, window = -1;
};

enum class state { idle, armed, running, passed };

struct frame_out
{
	uint8_t p2 = 0;      // P2's pressed bits this frame (0 when no lesson runs)
	bool passed = false; // true on the frame the lesson is passed
};

class engine
{
public:
	// Parses the lesson file's text (assets/tutorial/<fighter>.txt). On
	// error, returns false with the line in `error`.
	bool load(const std::string &text, std::string &error);
	// Parses another fighter's file and appends its lessons (a lesson number
	// may repeat across fighters, never within one). False on a parse error
	// or a (fighter, number) already loaded.
	bool append(const std::string &text, std::string &error);
	const std::vector<lesson> &lessons() const { return m_lessons; }
	// The loaded fighters, in load order; the lessons of one fighter.
	std::vector<std::string> fighters() const;
	std::vector<const lesson *> lessons_for(const std::string &fighter) const;
	// The fighter the menu is showing (default akira): find() and arm()
	// work within it. Setting it disarms the current lesson.
	void set_fighter(const std::string &fighter);
	const std::string &fighter() const { return m_fighter; }
	const lesson *find(int number) const;

	bool arm(int number);   // false if there is no such lesson (or it is data-only)
	void disarm();
	state current_state() const { return m_state; }
	const lesson *current() const { return m_current; }
	// (for the host: the current lesson's number and title, 0 / "" when none)
	int current_number() const { return m_current ? m_current->number : 0; }
	std::string current_title() const { return m_current ? m_current->title : std::string(); }
	// A lesson is armed (picked in the menu) or running (in a fight).
	bool armed() const { return m_state != state::idle; }
	// A lesson is running in a fight now (P2 driven, P1 judged).
	bool active() const { return m_state == state::running; }

	// One frame of the lesson: ram is the game's work RAM as of the last
	// frame, p1 is P1's pressed bits for the frame about to run. The P2 bits
	// returned are pressed bits, to be merged as the live inputs are
	// (m.m_in2 &= ~out.p2).
	frame_out step(const uint8_t *ram, size_t len, uint8_t p1, uint64_t frame);
	// The one-line HUD (empty when idle): the objective and progress, or that
	// the lesson is armed and a versus match is needed.
	std::string hud() const;
	int reps_done() const { return m_reps_done; }

	// Work RAM reads (public for the host's menu: the dummy's fighter check).
	// -1 when the pointers aren't set (no fight on).
	static int ram_energy(const uint8_t *ram, size_t len, int player);
	static int ram_fighter(const uint8_t *ram, size_t len, int player);
	// A versus fight is on now: mode 9, a 2P select, the round running.
	static bool ram_in_fight(const uint8_t *ram, size_t len);
	// The current move's number, when the recon finds the field; -1 until then.
	static int ram_current_move(const uint8_t *ram, size_t len, int player);

private:
	uint8_t p2_bits(uint64_t rel) const;   // P2's bits, rel frames into the lesson
	void reset_judge();
	bool read_step(uint8_t p1, uint64_t frame, const uint8_t *ram, size_t len);   // a sequence step matched this frame
	bool count_rep();   // a repetition counted (a hit landed): true if the lesson just passed

	std::vector<lesson> m_lessons;
	std::string m_fighter = "akira";   // the fighter the menu is showing
	const lesson *m_current = nullptr;
	state m_state = state::idle;
	uint64_t m_start_frame = 0;   // the frame the lesson's fight started
	uint8_t m_prev_p1 = 0;        // P1's pressed bits last frame (edge detection)
	bool m_first_frame = false;   // (the first frame after activation: no edges yet)
	int m_seq_pos = 0;            // the next step of the sequence
	uint64_t m_last_step_frame = 0;
	int m_reps_done = 0;
	bool m_waiting_hit = false;   // the sequence finished: a hit may land now
	uint64_t m_hit_deadline = 0;
	int m_energy_base = -1;       // P2's energy when the sequence finished
};

// The lesson file's grammar (assets/tutorial/akira.txt), one `key value` per
// line, `#` comments, blank lines ignored; a line starting with whitespace
// continues the previous key's value. `lesson N` starts a lesson.
//   lesson 1 | phase 1 | fighter akira | dummy akira | title ... | briefing ...
//   objective ... | p2 standing | sequence P K | repeat 2 | success ... |
//   fail ... | next 2
//   move Elbow | level M | damage 19 | timing 16 | recovery 29 | window 28 |
//   data-only <reason>
// sequence: steps separated by spaces, `+` joining buttons pressed together;
// a step is P/K/G and/or f/b/d/u (f = forward, P1 facing right). `move`,
// `level`, `damage`, `timing`, `recovery` and `window` are the taught move's
// data from the CNgee guide (see the lesson struct); `data-only` marks a
// lesson as data only, with the reason it cannot be played yet.
bool parse_lessons(const std::string &text, std::vector<lesson> &out, std::string &error);
bool parse_behaviour(const std::string &name, behaviour &out);
bool parse_mask(const std::string &token, uint8_t &out);   // one step's token

} // namespace tutorial
