// tutorialtest: the tutorial mode's core (src/host/tutorial.cpp) on its own:
// the lesson parser, the judging state machine, the P2 driver and the frame
// timing. No SDL, no ROM, no window: `make tutorialtest` builds it,
// `make test` runs it with the repo's lesson file.
#include "../src/host/tutorial.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace {

int checks = 0, failures = 0;
void check(bool ok, const char *what)
{
	checks++;
	if (!ok) {
		failures++;
		fprintf(stderr, "FAIL: %s\n", what);
	}
}

// Work RAM as the game lays it out: a vector big enough for the fighter
// blocks (0x510980 / 0x512980), with a versus fight on.
struct fake_ram
{
	std::vector<uint8_t> ram = std::vector<uint8_t>(0x20000, 0);
	fake_ram()
	{
		ram[0x2b] = 9;   // game mode: a fight
		ram[0x56] = 1;   // versus: a 2P select
		ram[0x30] = 9;   // the round is on
		put32(0x804, 0x510980);   // P1's fighter block
		put32(0x808, 0x512980);   // P2's fighter block
		put16(0x12980 + 0x1ac, 200);   // P2's energy
		put16(0x10980 + 0x1ac, 200);   // P1's energy
	}
	void put16(size_t off, uint16_t v) { ram[off] = uint8_t(v); ram[off + 1] = uint8_t(v >> 8); }
	void put32(size_t off, uint32_t v)
	{
		for (int i = 0; i < 4; i++) ram[off + i] = uint8_t(v >> (8 * i));
	}
	void set_p2_energy(int e) { put16(0x12980 + 0x1ac, uint16_t(e)); }
	int p2_energy() const { return ram[0x12980 + 0x1ac] | (ram[0x12980 + 0x1ac + 1] << 8); }
};

const char *LESSONS =
    "lesson 1\n"
    "phase 1\n"
    "fighter akira\n"
    "dummy akira\n"
    "title The jab\n"
    "briefing Press P three times and land them.\n"
    "objective Land 3 jabs\n"
    "p2 standing\n"
    "sequence P\n"
    "repeat 3\n"
    "success Done.\n"
    "next 2\n"
    "\n"
    "lesson 2\n"
    "phase 1\n"
    "fighter akira\n"
    "title Punch-kick\n"
    "briefing Punch, then kick.\n"
    "objective Complete P, K twice\n"
    "p2 block\n"
    "sequence P K\n"
    "repeat 2\n"
    "success Done.\n";

std::string read_file(const std::string &path)
{
	std::ifstream in(path);
	if (!in) return {};
	std::stringstream ss;
	ss << in.rdbuf();
	return ss.str();
}

// Press a button for one frame, then let go (returns the frame's step result).
tutorial::frame_out tap(tutorial::engine &e, fake_ram &ram, uint8_t bits, uint64_t &frame)
{
	auto out = e.step(ram.ram.data(), ram.ram.size(), bits, frame++);
	e.step(ram.ram.data(), ram.ram.size(), 0, frame++);
	return out;
}

void test_parser()
{
	std::vector<tutorial::lesson> lessons;
	std::string err;
	check(tutorial::parse_lessons(LESSONS, lessons, err), "the test lessons parse");
	check(err.empty(), "no parse error on the test lessons");
	check(lessons.size() == 2, "two lessons parsed");
	if (lessons.size() != 2) return;
	check(lessons[0].number == 1 && lessons[0].phase == 1, "lesson 1's number and phase");
	check(lessons[0].title == "The jab", "lesson 1's title");
	check(lessons[0].briefing == "Press P three times and land them.", "lesson 1's briefing");
	check(lessons[0].objective == "Land 3 jabs", "lesson 1's objective");
	check(lessons[0].p2 == tutorial::behaviour::standing, "lesson 1's P2 stands");
	check(lessons[0].sequence.size() == 1 && lessons[0].sequence[0].mask == tutorial::PUNCH, "lesson 1's sequence is P");
	check(lessons[0].repeat == 3, "lesson 1 repeats 3 times");
	check(lessons[0].next == 2, "lesson 1's next is 2");
	check(lessons[1].p2 == tutorial::behaviour::block, "lesson 2's P2 blocks");
	check(lessons[1].sequence.size() == 2 && lessons[1].sequence[0].mask == tutorial::PUNCH &&
	      lessons[1].sequence[1].mask == tutorial::KICK, "lesson 2's sequence is P, K");
	check(lessons[1].next == 3, "lesson 2's next defaults to number + 1");

	// Continuation lines join the previous key's value.
	std::vector<tutorial::lesson> l2;
	check(tutorial::parse_lessons("lesson 1\ntitle The jab\nbriefing one\n two\n three\nobjective x\np2 standing\nsequence P\n", l2, err),
	      "a briefing over three lines parses");
	check(l2.size() == 1 && l2[0].briefing == "one two three", "continuation lines join with a space");

	// Errors fail loudly.
	std::vector<tutorial::lesson> bad;
	check(!tutorial::parse_lessons("lesson 1\ntitle x\nbriefing y\nobjective z\np2 dancing\nsequence P\n", bad, err) && !err.empty(),
	      "an unknown P2 behaviour is an error");
	check(!tutorial::parse_lessons("lesson 1\ntitle x\nbriefing y\nobjective z\np2 standing\nsequence P\nlesson 1\ntitle x\nbriefing y\nobjective z\np2 standing\nsequence P\n", bad, err),
	      "a lesson listed twice is an error");
	check(!tutorial::parse_lessons("lesson 1\ntitle x\nbriefing y\nobjective z\np2 standing\nsequence Q\n", bad, err),
	      "an unknown step button is an error");
	check(!tutorial::parse_lessons("lesson 1\ntitle x\nbriefing y\nobjective z\np2 standing\n", bad, err),
	      "a lesson with no sequence is an error");
	check(!tutorial::parse_lessons("title x\n", bad, err), "a key before any lesson is an error");

	// Steps: diagonals and simultaneous buttons.
	uint8_t mask = 0;
	check(tutorial::parse_mask("d+P", mask) && mask == (tutorial::DOWN | tutorial::PUNCH), "d+P is down plus punch");
	check(tutorial::parse_mask("f+P", mask) && mask == (tutorial::RIGHT | tutorial::PUNCH), "f+P is forward plus punch");
	check(tutorial::parse_mask("d+f+P", mask) && mask == (tutorial::DOWN | tutorial::RIGHT | tutorial::PUNCH), "d+f+P is a diagonal plus punch");
	check(tutorial::parse_mask("P+G", mask) && mask == (tutorial::PUNCH | tutorial::GUARD), "P+G is punch plus guard");
	check(!tutorial::parse_mask("Q", mask), "Q is not a button");

	// The move's data, from the guide: move, level, damage, timing, recovery, window, data-only.
	std::vector<tutorial::lesson> l3;
	check(tutorial::parse_lessons("lesson 1\ntitle Elbow\nbriefing b\nobjective o\np2 standing\nsequence f+P\nmove Elbow\nlevel M\ndamage 19\ntiming 16\nrecovery 29\n", l3, err),
	      "a lesson with move data parses");
	check(l3.size() == 1 && l3[0].move == "Elbow" && l3[0].level == "M" && l3[0].damage == "19" &&
	      l3[0].timing == 16 && l3[0].recovery == 29, "the move data lands on the lesson");
	check(l3[0].window == -1 && l3[0].data_only.empty(), "no window or data-only when absent");
	std::vector<tutorial::lesson> l4;
	check(tutorial::parse_lessons("lesson 1\ntitle Body check\nbriefing b\nobjective o\np2 standing\nsequence b f f+P+K\nmove Dashing body check\nlevel n\ndamage 20-28\nwindow 28\nrecovery 42\n", l4, err),
	      "a damage range and a whole-motion window parse");
	check(l4.size() == 1 && l4[0].damage == "20-28" && l4[0].window == 28 && l4[0].recovery == 42 && l4[0].timing == -1,
	      "the range and window land, timing stays absent");
	std::vector<tutorial::lesson> l5;
	check(tutorial::parse_lessons("lesson 1\ntitle Charged\nbriefing b\nobjective o\np2 standing\nsequence b f+P\ndata-only charge hold: hold BACK, then FOR+P — parser has no hold duration\n", l5, err),
	      "a data-only lesson parses");
	check(l5.size() == 1 && !l5[0].data_only.empty(), "the data-only reason lands");
	check(!tutorial::parse_lessons("lesson 1\ntitle x\nbriefing y\nobjective z\np2 standing\nsequence P\ndamage abc\n", bad, err),
	      "damage that is not points is an error");
	check(!tutorial::parse_lessons("lesson 1\ntitle x\nbriefing y\nobjective z\np2 standing\nsequence P\ndamage 30-\n", bad, err),
	      "a half-written damage range is an error");
	check(!tutorial::parse_lessons("lesson 1\ntitle x\nbriefing y\nobjective z\np2 standing\nsequence P\ntiming -1\n", bad, err),
	      "a negative timing is an error");
	check(!tutorial::parse_lessons("lesson 1\ntitle x\nbriefing y\nobjective z\np2 standing\nsequence P\ndata-only\n", bad, err),
	      "a data-only with no reason is an error");
}

void test_fighters()
{
	// Two fighters in one engine: lesson numbers repeat across fighters, never within one.
	tutorial::engine e;
	std::string err;
	check(e.load(LESSONS, err), "the engine loads Akira's test lessons");
	const char *pai =
	    "lesson 1\ntitle Swallow kick\nbriefing b\nobjective o\nfighter pai\np2 standing\nsequence u+K\n"
	    "lesson 2\ntitle Charged\nbriefing b\nobjective o\nfighter pai\np2 standing\nsequence b f+P\n"
	    "data-only charge hold: hold BACK, then FOR+P — parser has no hold duration\n";
	check(e.append(pai, err), "Pai's lessons append");
	check(!e.append(pai, err), "appending the same fighter twice is an error");
	const auto fighters = e.fighters();
	check(fighters.size() == 2 && fighters[0] == "akira" && fighters[1] == "pai", "fighters() lists both, in load order");
	check(e.lessons_for("akira").size() == 2 && e.lessons_for("pai").size() == 2, "lessons_for() per fighter");
	check(e.lessons_for("lion").empty(), "lessons_for() an unloaded fighter is empty");
	check(e.fighter() == "akira", "the first file's fighter is active after load");
	check(e.find(1) != nullptr && e.find(1)->title == "The jab", "find(1) is Akira's lesson 1");
	e.set_fighter("pai");
	check(e.fighter() == "pai" && e.find(1) != nullptr && e.find(1)->title == "Swallow kick",
	      "set_fighter scopes find() to Pai");
	check(!e.arm(2), "arming a data-only lesson fails");
	check(e.arm(1), "arming Pai's playable lesson works");
	e.set_fighter("akira");
	check(e.find(1) != nullptr && e.find(1)->title == "The jab", "back to Akira: find(1) again");
	check(tutorial::fighter_index("akira") == 0 && tutorial::fighter_index("lion") == 9 &&
	      tutorial::fighter_index("dural") == -1, "fighter_index() for the ten and an unknown");
	check(std::string(tutorial::fighter_display("shun")) == "Shun Di" &&
	      std::string(tutorial::fighter_display("kage")) == "Kage-Maru", "fighter_display() names");
	check(tutorial::kFighterCount == 10, "ten fighters");
}

void test_timing()
{
	// 115 frames at 57.52 Hz is 2.0 seconds (never 120: that is 60 fps).
	check(std::fabs(115.0 / tutorial::FRAME_HZ - 2.0) < 0.01, "115 frames is 2.0 s at 57.52 Hz");
	check(std::fabs(tutorial::FRAME_HZ - 57.524160) < 0.001, "FRAME_HZ is 57.524160");
}

void test_judge()
{
	tutorial::engine e;
	std::string err;
	check(e.load(LESSONS, err), "the engine loads the test lessons");
	check(e.find(1) != nullptr && e.find(3) == nullptr, "find() by number");
	check(!e.arm(3), "arming a lesson that isn't there fails");
	check(e.arm(1), "lesson 1 arms");
	check(e.current_state() == tutorial::state::armed, "armed, not yet running");
	check(e.hud().find("versus") != std::string::npos, "the armed HUD asks for a versus match");

	fake_ram ram;
	uint64_t frame = 1000;
	// Not in a fight yet (the attract): P2 untouched, the lesson waits.
	ram.ram[0x2b] = 3;
	auto out = e.step(ram.ram.data(), ram.ram.size(), 0, frame++);
	check(out.p2 == 0 && e.current_state() == tutorial::state::armed, "armed but no fight: P2 untouched");
	// The fight is on: the lesson starts, P2 stands.
	ram.ram[0x2b] = 9;
	out = e.step(ram.ram.data(), ram.ram.size(), 0, frame++);
	check(e.current_state() == tutorial::state::running, "the lesson runs once the fight is on");
	check(out.p2 == 0, "the standing dummy presses nothing");
	check(e.hud().find("0/3") != std::string::npos, "the HUD shows 0/3");

	// Land three jabs: press P, let the hit land (P2's energy drops), repeat.
	for (int rep = 0; rep < 3; rep++) {
		out = tap(e, ram, tutorial::PUNCH, frame);
		check(!out.passed || rep == 2, "no pass before the third jab");
		ram.set_p2_energy(200 - 10 * (rep + 1));
		out = e.step(ram.ram.data(), ram.ram.size(), 0, frame++);
		if (rep < 2) check(!out.passed && e.reps_done() == rep + 1, "a landed jab counts");
	}
	check(out.passed, "the third landed jab passes the lesson");
	check(e.current_state() == tutorial::state::passed, "the state is passed");
	check(e.hud().find("passed") != std::string::npos, "the HUD says passed");
	// After the pass, P2 stands and nothing more is judged.
	out = e.step(ram.ram.data(), ram.ram.size(), tutorial::PUNCH, frame++);
	check(out.p2 == 0 && !out.passed, "after the pass, P2 stands");

	// A sequence entered but never landing does not count: lesson 2 (P, K).
	check(e.arm(2), "lesson 2 arms");
	frame += 100;
	out = e.step(ram.ram.data(), ram.ram.size(), 0, frame++);   // (the fight is on: runs at once)
	check(e.current_state() == tutorial::state::running, "lesson 2 runs");
	out = tap(e, ram, tutorial::PUNCH, frame);   // P
	out = tap(e, ram, tutorial::KICK, frame);    // K: the sequence is complete
	check(!out.passed && e.reps_done() == 0, "P, K with no hit yet: nothing counted");
	for (int i = 0; i < 70; i++) e.step(ram.ram.data(), ram.ram.size(), 0, frame++);   // past the 60-frame hit window
	check(e.reps_done() == 0, "no hit inside the window: the repetition is not counted");
	// And now it does land: P, K again, then the energy drops.
	out = tap(e, ram, tutorial::PUNCH, frame);
	out = tap(e, ram, tutorial::KICK, frame);
	ram.set_p2_energy(150);
	out = e.step(ram.ram.data(), ram.ram.size(), 0, frame++);
	check(e.reps_done() == 1, "P, K with a hit counts once");
	// A stalled string resets: P, then nothing for over 2 s, then K alone.
	out = tap(e, ram, tutorial::PUNCH, frame);
	for (int i = 0; i < 130; i++) e.step(ram.ram.data(), ram.ram.size(), 0, frame++);
	out = tap(e, ram, tutorial::KICK, frame);   // K without a fresh P: not a string
	check(e.reps_done() == 1, "a stalled string resets: K alone is not P, K");
	// Holding P is not pressing it: no edge, no step.
	e.step(ram.ram.data(), ram.ram.size(), tutorial::PUNCH, frame++);
	out = e.step(ram.ram.data(), ram.ram.size(), tutorial::PUNCH, frame++);
	check(e.reps_done() == 1, "holding P is not a new press");
	// The fight ends: the lesson waits, armed, for the next fight.
	ram.ram[0x30] = 0;   // the round is over
	out = e.step(ram.ram.data(), ram.ram.size(), 0, frame++);
	check(e.current_state() == tutorial::state::armed && e.reps_done() == 0, "the fight ends: the lesson waits, progress reset");
	e.disarm();
	check(e.current_state() == tutorial::state::idle && e.hud().empty(), "disarmed: idle, no HUD");
}

void test_p2_driver()
{
	tutorial::engine e;
	std::string err;
	check(e.load(LESSONS, err), "the engine loads for the P2 driver test");
	fake_ram ram;
	uint64_t frame = 5000;
	// Block: guard held every frame.
	check(e.arm(2), "lesson 2 (block) arms");
	e.step(ram.ram.data(), ram.ram.size(), 0, frame++);
	for (int i = 0; i < 10; i++) {
		auto out = e.step(ram.ram.data(), ram.ram.size(), 0, frame++);
		check(out.p2 == tutorial::GUARD, "block holds guard");
	}
	// The walk-in, metronome, low-attack and thrower cycles, via the lesson
	// file's own behaviours: drive them through a synthetic lesson each.
	const char *tmpl =
	    "lesson 1\ntitle t\nbriefing b\nobjective o\np2 %s\nsequence P\n";
	for (const auto &[name, want] : std::vector<std::pair<const char *, uint8_t>>{
	         { "walk-in", tutorial::LEFT }, { "metronome", tutorial::PUNCH } }) {
		char buf[512];
		snprintf(buf, sizeof buf, tmpl, name);
		check(e.load(buf, err), "a synthetic lesson parses");
		check(e.arm(1), "it arms");
		uint64_t f = 10000;
		e.step(ram.ram.data(), ram.ram.size(), 0, f++);
		auto first = e.step(ram.ram.data(), ram.ram.size(), 0, f++);
		check(first.p2 == want, "the behaviour presses on its first frame");
	}
	// The metronome's beat: a punch on frames 0-3 of each 115-frame period.
	{
		char buf[512];
		snprintf(buf, sizeof buf, tmpl, "metronome");
		check(e.load(buf, err), "the metronome lesson parses");
		check(e.arm(1), "it arms");
		uint64_t f = 20000;
		e.step(ram.ram.data(), ram.ram.size(), 0, f++);   // (activates: rel 0)
		bool beat = false, quiet = false;
		for (int i = 0; i < 115; i++) {
			auto out = e.step(ram.ram.data(), ram.ram.size(), 0, f++);
			if (i < 3) beat |= out.p2 == tutorial::PUNCH;
			else if (i < 114) quiet |= out.p2 == 0;
		}
		auto next = e.step(ram.ram.data(), ram.ram.size(), 0, f++);
		check(beat && quiet && next.p2 == tutorial::PUNCH, "the metronome punches every 115 frames");
	}
}

void test_ram_hooks()
{
	fake_ram ram;
	check(tutorial::engine::ram_in_fight(ram.ram.data(), ram.ram.size()), "the fake RAM is a versus fight");
	check(tutorial::engine::ram_energy(ram.ram.data(), ram.ram.size(), 1) == 200, "P2's energy reads 200");
	check(tutorial::engine::ram_energy(ram.ram.data(), ram.ram.size(), 0) == 200, "P1's energy reads 200");
	ram.ram[0x56] = 0;   // a 1P game, not versus
	check(!tutorial::engine::ram_in_fight(ram.ram.data(), ram.ram.size()), "a 1P game is not a lesson fight");
	ram.ram[0x56] = 1;
	ram.ram[0x2b] = 3;   // attract mode
	check(!tutorial::engine::ram_in_fight(ram.ram.data(), ram.ram.size()), "the attract is not a lesson fight");
	ram.ram[0x2b] = 9;
	check(tutorial::engine::ram_current_move(ram.ram.data(), ram.ram.size(), 0) == -1,
	      "the current-move field is TBD: ram_current_move returns -1");
	check(tutorial::engine::ram_energy(nullptr, 0, 1) == -1, "no RAM: energy unknown");
	check(!tutorial::engine::ram_in_fight(nullptr, 0), "no RAM: not in a fight");
}

void test_real_file(const char *path, const char *fighter)
{
	const std::string text = read_file(path);
	if (text.empty()) {
		fprintf(stderr, "SKIP: the lesson file %s is not there\n", path);
		check(false, std::string("the lesson file ").append(path).append(" exists").c_str());
		return;
	}
	std::vector<tutorial::lesson> lessons;
	std::string err;
	check(tutorial::parse_lessons(text, lessons, err), std::string("the real ").append(fighter).append(".txt parses").c_str());
	if (lessons.empty()) return;
	// Every lesson belongs to the file's fighter, has its text and its move,
	// and a damaging move carries its damage; frame data, where present, is
	// consistent (timing before recovery).
	int phase1 = 0, with_frames = 0, data_only = 0;
	for (const auto &l : lessons) {
		check(l.fighter == fighter, std::string(fighter).append(": a lesson names another fighter").c_str());
		check(!l.title.empty() && !l.briefing.empty() && !l.objective.empty() && !l.success.empty(),
		      std::string(fighter).append(": every lesson has text").c_str());
		check(!l.move.empty(), std::string(fighter).append(": every lesson names its move").c_str());
		// (a "Combo:" / "Juggle:" / "First combo:" lesson spans several guide moves, so no
		// single level or damage belongs to it; a single move's lesson carries both)
		const bool combo = l.title.rfind("Combo:", 0) == 0 || l.title.rfind("Juggle:", 0) == 0 ||
		                   l.title.rfind("First combo:", 0) == 0;
		if (!combo) {
			check(!l.level.empty(), std::string(fighter).append(": every single-move lesson names its level").c_str());
			bool attacks = false;
			for (const auto &s : l.sequence) attacks |= (s.mask & (tutorial::PUNCH | tutorial::KICK)) != 0;
			// (one documented exception: Lau lesson 9's move has no damage line in the
			// guide at all — motion, level MHn and timing 37 25 26, then a blank line
			// where neighbouring moves print damage. Left absent, never invented.)
			const bool no_damage_in_guide = std::string(fighter) == "lau" && l.number == 9;
			if (attacks && !no_damage_in_guide)
				check(!l.damage.empty(), std::string(fighter).append(": a damaging move carries its damage").c_str());
		}
		// (timing is the frames BETWEEN the motion's inputs, recovery the frames after it —
		// no ordering holds between them: the guide lists P,P as timing 20, recovery 18. A
		// whole-motion window only makes sense on a multi-step move.)
		if (l.window >= 0)
			check(l.sequence.size() >= 2, std::string(fighter).append(": a windowed move has more than one step").c_str());
		if (l.timing >= 0 || l.recovery >= 0) with_frames++;
		if (l.phase == 1) {
			phase1++;
			check(l.data_only.empty(), std::string(fighter).append(": a Phase 1 lesson is playable").c_str());
		} else if (!l.data_only.empty()) {
			data_only++;
		}
	}
	check(phase1 == 3, std::string(fighter).append(": three Phase 1 lessons").c_str());
	fprintf(stderr, "note: %s.txt has %zu lessons (%d Phase 1), %d with frame data, %d data-only\n",
	        fighter, lessons.size(), phase1, with_frames, data_only);
	if (!strcmp(fighter, "akira")) {
		// The enrichment: all 12 Akira lessons carry the guide's move data.
		check(lessons.size() == 12, "akira.txt has 12 lessons");
		if (lessons.size() != 12) return;
		check(lessons[0].number == 1 && lessons[0].phase == 1 && lessons[0].title == "The jab", "akira.txt lesson 1");
		check(lessons[1].sequence.size() == 1 && lessons[1].sequence[0].mask == (tutorial::DOWN | tutorial::PUNCH),
		      "akira.txt lesson 2 is d+P");
		check(lessons[2].sequence.size() == 2 && lessons[2].repeat == 2, "akira.txt lesson 3 is P, K twice");
		check(lessons[3].phase == 2, "akira.txt lesson 4 is Phase 2");
		check(lessons[11].sequence.size() == 4, "akira.txt lesson 12 has 4 steps");
		check(lessons[6].briefing.find("RAM recon") != std::string::npos, "the knee lesson carries its judging caveat");
		// The enrichment: the four lessons whose moves carry timing/recovery in
		// the guide have the guide's numbers (P,K 20/22; P,P 20/18; dashing
		// elbow 16/23; knee 1/29 — the F suffix means a feet-position change).
		check(lessons[2].timing == 20 && lessons[2].recovery == 22, "akira.txt lesson 3 (P,K) has the guide's frames");
		check(lessons[3].timing == 20 && lessons[3].recovery == 18, "akira.txt lesson 4 (P,P) has the guide's frames");
		check(lessons[5].timing == 16 && lessons[5].recovery == 23, "akira.txt lesson 6 (dashing elbow) has the guide's frames");
		check(lessons[6].timing == 1 && lessons[6].recovery == 29, "akira.txt lesson 7 (knee) has the guide's frames");
	}
}

} // namespace

int main(int argc, char **argv)
{
	test_parser();
	test_timing();
	test_judge();
	test_p2_driver();
	test_ram_hooks();
	test_fighters();
	// The lesson files, one per fighter: `make test` passes all ten.
	static const char *files[] = { "akira", "pai", "lau", "wolf", "jeffry", "kage", "sarah", "jacky", "shun", "lion" };
	if (argc > 1) {
		for (int i = 1; i < argc; i++) {
			// (an argument is a path: its fighter is the file's own name)
			const std::string p = argv[i];
			const size_t slash = p.rfind('/');
			const std::string base = slash == std::string::npos ? p : p.substr(slash + 1);
			const std::string fighter = base.substr(0, base.rfind('.'));
			test_real_file(argv[i], fighter.c_str());
		}
	} else {
		for (const char *f : files)
			test_real_file((std::string("assets/tutorial/") + f + ".txt").c_str(), f);
	}
	fprintf(stderr, "tutorialtest: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
