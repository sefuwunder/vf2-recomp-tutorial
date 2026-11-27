#include "tutorial.h"
#include <cctype>

namespace tutorial {

namespace {

// ---- text helpers ----
std::string trim(const std::string &s)
{
	size_t b = 0;
	while (b < s.size() && isspace(uint8_t(s[b]))) b++;
	size_t e = s.size();
	while (e > b && isspace(uint8_t(s[e - 1]))) e--;
	return s.substr(b, e - b);
}

bool parse_int(const std::string &s, int &out)
{
	if (s.empty()) return false;
	size_t i = 0;
	if (s[0] == '-') i = 1;
	if (i == s.size()) return false;
	int v = 0;
	for (; i < s.size(); i++) {
		if (!isdigit(uint8_t(s[i]))) return false;
		v = v * 10 + (s[i] - '0');
		if (v > 1000000) return false;
	}
	out = s[0] == '-' ? -v : v;
	return true;
}

// Damage points as the guide lists them: a number, a range ("20-28"), or a
// per-hit sum ("10+30").
bool valid_damage(const std::string &s)
{
	if (s.empty()) return false;
	size_t i = 0;
	while (i < s.size() && isdigit(uint8_t(s[i]))) i++;
	if (i == 0) return false;
	while (i < s.size()) {
		if (s[i] != '-' && s[i] != '+') return false;
		i++;
		size_t j = i;
		while (j < s.size() && isdigit(uint8_t(s[j]))) j++;
		if (j == i) return false;
		i = j;
	}
	return true;
}

uint8_t ram_u8(const uint8_t *ram, size_t len, uint32_t addr)
{
	if (!ram || addr < RAM_BASE) return 0;
	const size_t off = addr - RAM_BASE;
	return off < len ? ram[off] : 0;
}

uint16_t ram_u16(const uint8_t *ram, size_t len, uint32_t addr)
{
	return uint16_t(ram_u8(ram, len, addr) | (ram_u8(ram, len, addr + 1) << 8));
}

uint32_t ram_u32(const uint8_t *ram, size_t len, uint32_t addr)
{
	return uint32_t(ram_u8(ram, len, addr)) | (uint32_t(ram_u8(ram, len, addr + 1)) << 8) |
	       (uint32_t(ram_u8(ram, len, addr + 2)) << 16) | (uint32_t(ram_u8(ram, len, addr + 3)) << 24);
}

// A fighter's block address (the pointer at 0x500804 / 0x500808), or 0.
uint32_t fighter_block(const uint8_t *ram, size_t len, int player)
{
	const uint32_t ptr = ram_u32(ram, len, RAM_BASE + (player ? RAM_FIGHTER_P2 : RAM_FIGHTER_P1));
	if (!ptr || ptr < RAM_BASE) return 0;
	// (the block's known fields run to +0x1b4: it must lie inside work RAM)
	if (ptr - RAM_BASE + 0x1b4 > len) return 0;
	return ptr;
}

} // namespace

bool parse_behaviour(const std::string &name, behaviour &out)
{
	if (name == "standing") out = behaviour::standing;
	else if (name == "block") out = behaviour::block;
	else if (name == "walk-in") out = behaviour::walk_in;
	else if (name == "metronome") out = behaviour::metronome;
	else if (name == "low-attack") out = behaviour::low_attack;
	else if (name == "thrower") out = behaviour::thrower;
	else return false;
	return true;
}

// One step's token: buttons and directions joined by '+', e.g. "P", "d+P",
// "P+G", "f+P", "d+f+P". Directions are P1's, facing right.
bool parse_mask(const std::string &token, uint8_t &out)
{
	if (token.empty()) return false;
	uint8_t mask = 0;
	size_t at = 0;
	while (at <= token.size()) {
		const size_t plus = token.find('+', at);
		const std::string part = token.substr(at, plus == std::string::npos ? std::string::npos : plus - at);
		if (part == "P") mask |= PUNCH;
		else if (part == "K") mask |= KICK;
		else if (part == "G") mask |= GUARD;
		else if (part == "f") mask |= RIGHT;
		else if (part == "b") mask |= LEFT;
		else if (part == "d") mask |= DOWN;
		else if (part == "u") mask |= UP;
		else return false;
		if (plus == std::string::npos) break;
		at = plus + 1;
	}
	if (!mask) return false;
	out = mask;
	return true;
}

bool parse_lessons(const std::string &text, std::vector<lesson> &out, std::string &error)
{
	out.clear();
	lesson cur;
	bool have_cur = false;
	std::string *cont = nullptr;   // the last key's value, for continuation lines
	auto fail = [&](int line, const std::string &what) {
		error = "lesson file line " + std::to_string(line) + ": " + what;
		return false;
	};
	auto finish = [&](int line) -> bool {
		// (the lesson just read: what it must have)
		if (cur.number <= 0) return fail(line, "a lesson needs a number");
		if (cur.title.empty()) return fail(line, "lesson " + std::to_string(cur.number) + " needs a title");
		if (cur.briefing.empty()) return fail(line, "lesson " + std::to_string(cur.number) + " needs a briefing");
		if (cur.objective.empty()) return fail(line, "lesson " + std::to_string(cur.number) + " needs an objective");
		if (cur.sequence.empty()) return fail(line, "lesson " + std::to_string(cur.number) + " needs a sequence");
		if (cur.repeat < 1) return fail(line, "lesson " + std::to_string(cur.number) + " needs repeat >= 1");
		if (cur.next == 0) cur.next = cur.number + 1;
		for (const auto &l : out)
			if (l.number == cur.number) return fail(line, "lesson " + std::to_string(cur.number) + " is listed twice");
		out.push_back(cur);
		return true;
	};

	int line_no = 0;
	size_t at = 0;
	while (at <= text.size()) {
		const size_t nl = text.find('\n', at);
		std::string line = text.substr(at, nl == std::string::npos ? std::string::npos : nl - at);
		at = nl == std::string::npos ? text.size() + 1 : nl + 1;
		line_no++;
		if (!line.empty() && line.back() == '\r') line.pop_back();
		if (trim(line).empty() || trim(line)[0] == '#') continue;
		// A line starting with whitespace continues the previous key's value.
		if (isspace(uint8_t(line[0]))) {
			if (!cont) return fail(line_no, "a continuation line with nothing to continue");
			*cont += " " + trim(line);
			continue;
		}
		const size_t sp = line.find_first_of(" \t");
		const std::string key = sp == std::string::npos ? line : line.substr(0, sp);
		const std::string value = trim(sp == std::string::npos ? std::string() : line.substr(sp + 1));
		cont = nullptr;
		if (key == "lesson") {
			if (have_cur && !finish(line_no)) return false;
			cur = lesson();
			have_cur = true;
			int n = 0;
			if (!parse_int(value, n) || n <= 0) return fail(line_no, "lesson needs a number");
			cur.number = n;
		} else if (!have_cur) {
			return fail(line_no, "'" + key + "' before any lesson");
		} else if (key == "phase") {
			int v = 0;
			if (!parse_int(value, v) || (v != 1 && v != 2)) return fail(line_no, "phase is 1 or 2");
			cur.phase = v;
		} else if (key == "fighter") {
			if (value.empty()) return fail(line_no, "fighter needs a name");
			cur.fighter = value;
			cont = &cur.fighter;
		} else if (key == "dummy") {
			if (value.empty()) return fail(line_no, "dummy needs a name");
			cur.dummy = value;
			cont = &cur.dummy;
		} else if (key == "title") {
			if (value.empty()) return fail(line_no, "title needs text");
			cur.title = value;
			cont = &cur.title;
		} else if (key == "briefing") {
			if (value.empty()) return fail(line_no, "briefing needs text");
			cur.briefing = value;
			cont = &cur.briefing;
		} else if (key == "objective") {
			if (value.empty()) return fail(line_no, "objective needs text");
			cur.objective = value;
			cont = &cur.objective;
		} else if (key == "success") {
			cur.success = value;
			cont = &cur.success;
		} else if (key == "fail") {
			cur.fail = value;
			cont = &cur.fail;
		} else if (key == "p2") {
			if (!parse_behaviour(value, cur.p2)) return fail(line_no, "unknown P2 behaviour '" + value + "'");
		} else if (key == "sequence") {
			if (value.empty()) return fail(line_no, "sequence needs at least one step");
			size_t s = 0;
			while (s < value.size()) {
				const size_t sp2 = value.find(' ', s);
				const std::string tok = value.substr(s, sp2 == std::string::npos ? std::string::npos : sp2 - s);
				uint8_t mask = 0;
				if (!parse_mask(tok, mask)) return fail(line_no, "bad step '" + tok + "' in the sequence");
				cur.sequence.push_back({ mask });
				if (sp2 == std::string::npos) break;
				s = sp2 + 1;
				while (s < value.size() && value[s] == ' ') s++;
			}
		} else if (key == "repeat") {
			int v = 0;
			if (!parse_int(value, v) || v < 1) return fail(line_no, "repeat is 1 or more");
			cur.repeat = v;
		} else if (key == "next") {
			int v = 0;
			if (!parse_int(value, v) || v < 0) return fail(line_no, "next needs a lesson number");
			cur.next = v;
		} else if (key == "move") {
			if (value.empty()) return fail(line_no, "move needs a name");
			cur.move = value;
			cont = &cur.move;
		} else if (key == "level") {
			if (value.empty()) return fail(line_no, "level needs a value");
			cur.level = value;
			cont = &cur.level;
		} else if (key == "damage") {
			if (!valid_damage(value)) return fail(line_no, "damage is points, e.g. 30, 20-28 or 10+30");
			cur.damage = value;
			cont = &cur.damage;
		} else if (key == "timing" || key == "recovery" || key == "window") {
			int v = 0;
			if (!parse_int(value, v) || v < 0) return fail(line_no, key + " is frames, 0 or more");
			if (key == "timing") cur.timing = v;
			else if (key == "recovery") cur.recovery = v;
			else cur.window = v;
		} else if (key == "data-only") {
			if (value.empty()) return fail(line_no, "data-only needs a reason");
			cur.data_only = value;
			cont = &cur.data_only;
		} else {
			return fail(line_no, "unknown key '" + key + "'");
		}
	}
	if (have_cur && !finish(line_no)) return false;
	if (out.empty()) { error = "lesson file: no lessons in it"; return false; }
	return true;
}

// ---- engine ----

bool engine::load(const std::string &text, std::string &error)
{
	std::vector<lesson> parsed;
	if (!parse_lessons(text, parsed, error)) return false;
	m_lessons = std::move(parsed);
	if (!m_lessons.empty()) m_fighter = m_lessons[0].fighter;
	m_current = nullptr;
	m_state = state::idle;
	reset_judge();
	return true;
}

bool engine::append(const std::string &text, std::string &error)
{
	std::vector<lesson> parsed;
	if (!parse_lessons(text, parsed, error)) return false;
	for (const auto &l : parsed)
		for (const auto &m : m_lessons)
			if (m.fighter == l.fighter && m.number == l.number) {
				error = "lesson " + std::to_string(l.number) + " of " + l.fighter + " is listed twice";
				return false;
			}
	for (auto &l : parsed) m_lessons.push_back(std::move(l));
	return true;
}

std::vector<std::string> engine::fighters() const
{
	std::vector<std::string> out;
	for (const auto &l : m_lessons) {
		bool seen = false;
		for (const auto &f : out) seen |= f == l.fighter;
		if (!seen) out.push_back(l.fighter);
	}
	return out;
}

std::vector<const lesson *> engine::lessons_for(const std::string &fighter) const
{
	std::vector<const lesson *> out;
	for (const auto &l : m_lessons)
		if (l.fighter == fighter) out.push_back(&l);
	return out;
}

void engine::set_fighter(const std::string &fighter)
{
	disarm();
	m_fighter = fighter;
}

const lesson *engine::find(int number) const
{
	for (const auto &l : m_lessons)
		if (l.fighter == m_fighter && l.number == number) return &l;
	return nullptr;
}

bool engine::arm(int number)
{
	const lesson *l = find(number);
	if (!l || !l->data_only.empty()) return false;   // (data-only: not playable yet)
	m_current = l;
	m_state = state::armed;
	reset_judge();
	return true;
}

void engine::disarm()
{
	m_current = nullptr;
	m_state = state::idle;
	reset_judge();
}

void engine::reset_judge()
{
	m_seq_pos = 0;
	m_reps_done = 0;
	m_waiting_hit = false;
	m_energy_base = -1;
	m_last_step_frame = 0;
	m_prev_p1 = 0;
	m_first_frame = false;
}

int engine::ram_energy(const uint8_t *ram, size_t len, int player)
{
	const uint32_t block = fighter_block(ram, len, player);
	if (!block) return -1;
	// (as fight_cheats reads it: a 16-bit little-endian value)
	return int16_t(ram_u16(ram, len, block + FIGHTER_ENERGY));
}

int engine::ram_fighter(const uint8_t *ram, size_t len, int player)
{
	const uint32_t block = fighter_block(ram, len, player);
	if (!block) return -1;
	return ram_u8(ram, len, block + FIGHTER_NUMBER);
}

bool engine::ram_in_fight(const uint8_t *ram, size_t len)
{
	return ram_u8(ram, len, RAM_BASE + RAM_GAME_MODE) == 9 &&
	       ram_u8(ram, len, RAM_BASE + RAM_VERSUS) == 1 &&
	       ram_u8(ram, len, RAM_BASE + RAM_ROUND_STAGE) == 9;
}

int engine::ram_current_move(const uint8_t *ram, size_t len, int player)
{
	// TODO(ram-recon): CURRENT_MOVE_OFFSET is -1 until the recon finds the
	// field (docs/tutorial-ram-recon.md). When it is found, this reads the
	// move's number from the fighter's block, as ram_energy does.
	if (CURRENT_MOVE_OFFSET < 0) return -1;
	const uint32_t block = fighter_block(ram, len, player);
	if (!block) return -1;
	return ram_u16(ram, len, block + uint32_t(CURRENT_MOVE_OFFSET));
}

uint8_t engine::p2_bits(uint64_t rel) const
{
	// P2 is on the right, facing left: LEFT walks toward P1. All cycles run
	// from the lesson's start frame, in frames at 57.52 Hz.
	switch (m_current->p2) {
	case behaviour::standing: return 0;
	case behaviour::block: return GUARD;
	case behaviour::walk_in: {   // toward P1 in bursts: 120 frames on, 60 off
		return rel % 180 < 120 ? LEFT : 0;
	}
	case behaviour::metronome: {   // a punch every 2 s (115 frames), held 4
		return rel % 115 < 4 ? PUNCH : 0;
	}
	case behaviour::low_attack: {   // crouched, a low kick every 2 s
		return uint8_t(DOWN | (rel % 115 < 4 ? KICK : 0));
	}
	case behaviour::thrower: {   // walk in 90, throw, wait 120 (a 214-frame cycle)
		const uint64_t c = rel % 214;
		if (c < 90) return LEFT;
		if (c < 94) return uint8_t(GUARD | PUNCH);
		return 0;
	}
	}
	return 0;
}

bool engine::read_step(uint8_t p1, uint64_t frame, const uint8_t *ram, size_t len)
{
	if (m_waiting_hit) return false;   // the sequence is done: a hit may land now
	if (m_seq_pos >= int(m_current->sequence.size())) return false;
	const uint8_t want = m_current->sequence[m_seq_pos].mask;
	if ((p1 & want) != want) return false;   // the step's buttons aren't all down
	m_seq_pos++;
	m_last_step_frame = frame;
	if (m_seq_pos == int(m_current->sequence.size())) {
		// The sequence is complete: a hit must land within the window.
		m_waiting_hit = true;
		m_hit_deadline = frame + HIT_WINDOW_FRAMES;
		m_energy_base = ram_energy(ram, len, 1);
	}
	return true;
}

bool engine::count_rep()
{
	m_reps_done++;
	m_waiting_hit = false;
	m_seq_pos = 0;
	if (m_reps_done >= m_current->repeat) {
		m_state = state::passed;
		return true;
	}
	return false;
}

frame_out engine::step(const uint8_t *ram, size_t len, uint8_t p1, uint64_t frame)
{
	frame_out out;
	if (m_state == state::idle || !m_current) return out;
	if (m_state == state::armed) {
		if (!ram_in_fight(ram, len)) return out;   // not in a fight yet: P2 untouched
		m_state = state::running;
		m_start_frame = frame;
		reset_judge();
		m_first_frame = true;
	}
	if (m_state == state::passed) return out;   // the lesson is over: P2 stands
	// Running: the fight must still be on.
	if (!ram_in_fight(ram, len)) {
		m_state = state::armed;   // the fight ended: the lesson waits for the next
		reset_judge();
		return out;
	}
	if (m_first_frame) {
		// (no edges on the first frame: a button already held isn't a press)
		m_prev_p1 = p1;
		m_first_frame = false;
	} else {
		const uint8_t edges = uint8_t(p1 & ~m_prev_p1);
		m_prev_p1 = p1;
		if (edges) read_step(p1, frame, ram, len);
		if (m_seq_pos > 0 && frame - m_last_step_frame > STEP_TIMEOUT_FRAMES) {
			m_seq_pos = 0;   // the string stalled: start it over
			m_waiting_hit = false;
		}
		if (m_waiting_hit) {
			const int e = ram_energy(ram, len, 1);
			if (e < 0) {
				// (P2's energy isn't readable: count on the input alone)
				if (count_rep()) out.passed = true;
			} else if (e < m_energy_base) {
				if (count_rep()) out.passed = true;
			} else if (frame >= m_hit_deadline) {
				m_waiting_hit = false;   // the hit never landed: start over
				m_seq_pos = 0;
			}
		}
	}
	out.p2 = p2_bits(frame - m_start_frame);
	if (m_state == state::passed) out.passed = true;
	return out;
}

std::string engine::hud() const
{
	if (m_state == state::idle || !m_current) return {};
	const std::string n = "Lesson " + std::to_string(m_current->number) + " " + m_current->title;
	if (m_state == state::armed) return n + " - start a versus match (P2 is the dummy)";
	if (m_state == state::passed) return n + " - passed!";
	return n + " - " + m_current->objective + " (" + std::to_string(m_reps_done) + "/" +
	       std::to_string(m_current->repeat) + ")";
}

} // namespace tutorial
