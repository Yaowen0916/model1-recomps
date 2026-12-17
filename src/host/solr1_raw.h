// Thrustmaster SOL-R1 (original / Viper grip) as a raw SDL joystick.
//
// Upstream reads pads only through SDL Gamepad, whose mapping database has no
// SOL-R1 entry, so the stick is invisible to Star Wars Arcade / Wing War.
// This adds the raw path: the 7 flight semantics are mapped
// (Pitch, Roll, Throttle, Trigger1, Trigger2, Hat1, Hat2), plus the
// cabinet's Coin/Start on the base's square buttons 5/7 and 6/8, plus
// Wing War's Smoke on joy.cpl 28 (Viper grip) --
// without them a stick-only player cannot start a game. The rest of
// base 1-23 is not mapped.
//
// Numbering is joy.cpl's, used directly: SDL button index = joy.cpl - 1.
// Axes X/Y/Z are SDL axes 0/1/2. The two trigger stages are the first two
// grip buttons (joy.cpl 24/25); if a grip reports them elsewhere, change
// the two constants below -- everything else is in one place too.
#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace solr1 {

inline constexpr int AXIS_ROLL = 0;      // X
inline constexpr int AXIS_PITCH = 1;     // Y (forward = negative = dive)
inline constexpr int AXIS_THROTTLE = 2;  // Z
inline constexpr int BTN_TRIGGER1 = 24 - 1;  // joy.cpl 24
inline constexpr int BTN_TRIGGER2 = 25 - 1;  // joy.cpl 25
// Wing War's Smoke (countermeasure) on the Viper grip: joy.cpl 28, away
// from the gun/missile buttons so it is not hit by accident (Chang).
inline constexpr int BTN_SMOKE = 28 - 1;  // joy.cpl 28
// Base square buttons (Chang: 5 6 7 8 all suit Coin/Start): left column
// coins, right column starts, both rows work.
inline constexpr int BTN_COIN_A = 5 - 1;   // joy.cpl 5
inline constexpr int BTN_START_A = 6 - 1;  // joy.cpl 6
inline constexpr int BTN_COIN_B = 7 - 1;   // joy.cpl 7
inline constexpr int BTN_START_B = 8 - 1;  // joy.cpl 8
inline constexpr int HAT1 = 0;
inline constexpr int HAT2 = 1;
inline constexpr double DEADZONE = 0.04;        // radial, pitch/roll
inline constexpr double THROTTLE_ENDPOINT = 0.01;
inline constexpr bool THROTTLE_INVERT = false;  // flip if full throttle reads low

inline bool name_is_solr1(const char *name)
{
	if (!name) return false;
	std::string n(name);
	for (char &c : n) c = char(std::tolower((unsigned char)c));
	if (n.find("sol-r") != std::string::npos || n.find("sol r") != std::string::npos ||
	    n.find("solr") != std::string::npos)
		return true;
	// joy.cpl / SDL names seen in the wild: "Sol-R [R] Flightstick",
	// "Thrustmaster Sol-R [R] Viper". A Thrustmaster flight stick with a
	// Viper grip may drop the Sol-R part, so accept those too.
	return n.find("thrustmaster") != std::string::npos &&
	       (n.find("flightstick") != std::string::npos || n.find("viper") != std::string::npos);
}
inline bool name_is_viper(const char *name)
{
	if (!name) return false;
	std::string n(name);
	for (char &c : n) c = char(std::tolower((unsigned char)c));
	return n.find("viper") != std::string::npos;
}

// Radial deadzone with rescale, no smoothing (flight input must not lag).
inline void apply_deadzone(int &x, int &y)
{
	const double dx = x / 32767.0, dy = y / 32767.0;
	const double mag = std::sqrt(dx * dx + dy * dy);
	if (mag <= DEADZONE) { x = y = 0; return; }
	const double scale = std::min(1.0, (mag - DEADZONE) / (1.0 - DEADZONE)) / mag;
	x = int(std::clamp(dx * scale, -1.0, 1.0) * 32767);
	y = int(std::clamp(dy * scale, -1.0, 1.0) * 32767);
}

// Throttle Z -> 0..32767 (32767 = full), 1% endpoints trimmed.
inline int throttle_norm(int z)
{
	double t = (std::clamp(z, -32768, 32767) + 32768) / 65535.0;
	if (THROTTLE_INVERT) t = 1.0 - t;
	t = std::clamp((t - THROTTLE_ENDPOINT) / (1.0 - 2 * THROTTLE_ENDPOINT), 0.0, 1.0);
	return int(t * 32767);
}

struct snapshot {
	bool active = false;
	bool viper = false;
	int roll = 0, pitch = 0;   // deadzoned int16 range
	int throttle = 0;          // 0..32767, full = 32767
	bool trigger1 = false, trigger2 = false;
	bool coin = false, start = false;  // base 5/7, 6/8
	bool smoke = false;  // joy.cpl 28 (Wing War countermeasure, Viper grip)
	Uint8 hat1 = SDL_HAT_CENTERED, hat2 = SDL_HAT_CENTERED;
};

struct device {
	SDL_Joystick *joy = nullptr;
	SDL_JoystickID id = 0;
	bool viper = false;
	std::string name;
	uint64_t last_refresh = 0;

	bool connected() { refresh(); return joy && SDL_JoystickConnected(joy); }
	// What the Pad menu shows: the raw stick is not an SDL Gamepad, so the
	// menu must ask here or it wrongly says "none connected".
	std::string display_name()
	{
		if (!connected()) return "";
		return "SOL-R1 raw: " + (name.empty() ? std::string("Thrustmaster SOL-R1") : name) +
		       (viper ? " (Viper grip)" : " (original grip)");
	}

	// (Re)open the first SOL-R1 found; called on the pad-scan cadence.
	void refresh(bool force = false)
	{
		const uint64_t now = SDL_GetTicks();
		if (!force && joy && now - last_refresh < 500) return;
		last_refresh = now;
		int count = 0;
		SDL_JoystickID *ids = SDL_GetJoysticks(&count);
		if (!ids) return;
		SDL_JoystickID found = 0;
		bool found_viper = false;
		for (int i = 0; i < count; i++) {
			const char *name = SDL_GetJoystickNameForID(ids[i]);
			if (name_is_solr1(name)) { found = ids[i]; found_viper = name_is_viper(name); break; }
		}
		SDL_free(ids);
		if (found == id && joy) return;
		if (joy) { SDL_CloseJoystick(joy); joy = nullptr; id = 0; name.clear(); }
		if (found) {
			joy = SDL_OpenJoystick(found);
			if (joy) {
				id = found;
				viper = found_viper;
				const char *nm = SDL_GetJoystickName(joy);
				name = nm ? nm : "";
				fprintf(stderr, "SOL-R1 raw joystick: %s (%s grip), %d axes, %d buttons, %d hats\n",
					SDL_GetJoystickName(joy), viper ? "Viper" : "original",
					SDL_GetNumJoystickAxes(joy), SDL_GetNumJoystickButtons(joy),
					SDL_GetNumJoystickHats(joy));
			}
		}
	}

	snapshot poll()
	{
		snapshot s;
		if (!joy) return s;
		if (!SDL_JoystickConnected(joy)) { SDL_CloseJoystick(joy); joy = nullptr; id = 0; name.clear(); return s; }
		s.active = true;
		s.viper = viper;
		s.roll = SDL_GetJoystickAxis(joy, AXIS_ROLL);
		s.pitch = SDL_GetJoystickAxis(joy, AXIS_PITCH);
		apply_deadzone(s.roll, s.pitch);
		s.throttle = throttle_norm(SDL_GetJoystickAxis(joy, AXIS_THROTTLE));
		s.trigger1 = SDL_GetJoystickButton(joy, BTN_TRIGGER1);
		s.trigger2 = SDL_GetJoystickButton(joy, BTN_TRIGGER2);
		s.smoke = SDL_GetJoystickButton(joy, BTN_SMOKE);
		s.coin = SDL_GetJoystickButton(joy, BTN_COIN_A) || SDL_GetJoystickButton(joy, BTN_COIN_B);
		s.start = SDL_GetJoystickButton(joy, BTN_START_A) || SDL_GetJoystickButton(joy, BTN_START_B);
		if (SDL_GetNumJoystickHats(joy) > HAT1) s.hat1 = SDL_GetJoystickHat(joy, HAT1);
		if (SDL_GetNumJoystickHats(joy) > HAT2) s.hat2 = SDL_GetJoystickHat(joy, HAT2);
		return s;
	}
};

// One shared device: read_inputs polls it, the Pad menu names it.
inline device &shared()
{
	static device d;
	return d;
}
inline std::string display_name() { return shared().display_name(); }
inline bool connected() { return shared().connected(); }

}  // namespace solr1
