#ifndef KICKER_KEYINPUT_H
#define KICKER_KEYINPUT_H

// WM_KICKER_INPUTKEY: wParam = normalized VK, lParam = these flags.
// Shift is sampled for each source key-down (including autorepeat).
enum InputKeyFlags {
	INPUTKEY_SHIFT = 1,
	INPUTKEY_REPEAT = 2
};

// Separate Kicker-generated SendInput events from source events. Require
// LLKHF_INJECTED as well as this marker when bypassing conversion.
constexpr unsigned long KICKER_INPUT_TAG = 0x4b49434bUL;

namespace KeyInput {

// Scan code + extended flag identifies a physical key across layout changes.
// Use a separate VK-based range for injected or scan-code-less input.
constexpr unsigned KeyCount = 1536;
inline unsigned keyId(unsigned vk, unsigned scan, bool extended, bool injected)
{
	const unsigned ext = extended ? 256 : 0;
	if (!injected && scan > 0 && scan < 256) return ext + scan;
	return (injected ? 1024 : 512) + ext + (vk & 255);
}

enum class Route { Pass, Suppress, Prefix, Translate, TranslateOnce, Function };

struct Mapping {
	Route route;
	unsigned vk;
};

struct Event {
	unsigned id;
	bool down;
	bool shift;
	bool armPrefix;
	bool cancelPrefixOnUp;
	bool shortcut;
	bool priorityShortcut;
	Mapping conversion;
};

struct Decision {
	Route route;
	unsigned vk;
	unsigned flags;
	bool down;
};

class State {
	struct Held {
		bool down = false;
		Mapping mapping = {Route::Pass, 0};
	};
	Held held_[KeyCount] = {};
	bool special_ = false;
	unsigned convertedKey_ = KeyCount; // no active conversion

	static Decision output(Mapping mapping, const Event &e, bool repeat)
	{
		if (mapping.route == Route::Function)
			return {Route::Function, mapping.vk, 0, e.down};
		if (mapping.route == Route::Translate || mapping.route == Route::TranslateOnce) {
			if (e.down && (!repeat || mapping.route == Route::Translate))
				return {Route::Translate, mapping.vk,
					(e.shift ? unsigned(INPUTKEY_SHIFT) : 0u) |
					(repeat ? unsigned(INPUTKEY_REPEAT) : 0u), true};
			return {Route::Suppress, 0, 0, e.down};
		}
		return {mapping.route == Route::Pass ? Route::Pass : Route::Suppress, 0, 0, e.down};
	}

public:
	template<class Shortcut>
	Decision process(const Event &e, Shortcut shortcut)
	{
		Held &held = held_[e.id];
		if (!e.down) {
			Mapping mapping = held.mapping;
			held = {};
			if (e.id == convertedKey_) convertedKey_ = KeyCount;
			if (mapping.route == Route::Prefix ||
				(mapping.route == Route::Pass && e.cancelPrefixOnUp))
				special_ = false;
			return output(mapping, e, false);
		}
		if (held.down) {
			// JIS Eisu may omit key-up. Accept another prefix down once
			// the converted key is up, ignoring repeats during the chord.
			if (held.mapping.route == Route::Prefix && e.armPrefix && convertedKey_ == KeyCount)
				special_ = true;
			return output(held.mapping, e, true);
		}

		held.down = true;
		// Choose the route only on the initial down. Even a passed key
		// cannot turn into a conversion or shortcut midway through a hold.
		if (e.priorityShortcut && shortcut()) {
			held.mapping = {Route::Suppress, 0};
		} else if (e.armPrefix) {
			special_ = true;
			held.mapping = {Route::Prefix, 0};
		} else if (special_ && e.conversion.route != Route::Pass) {
			special_ = false;
			convertedKey_ = e.id;
			held.mapping = e.conversion;
		} else if (e.shortcut && !e.priorityShortcut && shortcut()) {
			held.mapping = {Route::Suppress, 0};
		}
		return output(held.mapping, e, false);
	}

	template<class Release>
	void reset(Release release)
	{
		special_ = false;
		convertedKey_ = KeyCount;
		for (auto &held : held_) {
			if (held.mapping.route == Route::Function) release(held.mapping.vk);
			held = {};
		}
	}
};

} // namespace KeyInput
#endif
