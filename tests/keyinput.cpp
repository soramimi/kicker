#include "../keyinput.h"
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace KeyInput;
#define CHECK(expr) do { if (!(expr)) { std::cerr << __LINE__ << ": " #expr "\n"; return EXIT_FAILURE; } } while (false)

struct Harness {
	State state;
	int shortcutCalls = 0;
	bool shortcutHandled = true;
	Decision operator()(unsigned id, bool down, Mapping mapping = {Route::Pass, 0},
						bool shift = false, bool arm = false, bool shortcut = false,
						bool priority = false, bool cancel = false)
	{
		return state.process({id, down, shift, arm, cancel, shortcut, priority, mapping},
			[this] { ++shortcutCalls; return shortcutHandled; });
	}
};

int main()
{
	Harness send;
	auto &state = send.state;
	auto &shortcutCalls = send.shortcutCalls;
	auto &shortcutHandled = send.shortcutHandled;
	const auto prefix = keyId(0xf0, 0x3a, false, false);
	const auto a = keyId('A', 0x1e, false, false);
	const auto enter = keyId(0x0d, 0x1c, false, false);
	const auto keypadEnter = keyId(0x0d, 0x1c, true, false);
	const Mapping character = {Route::Translate, 'A'};
	const Mapping once = {Route::TranslateOnce, 0x0d};
	const Mapping f1 = {Route::Function, 0x70};
	const Mapping f2 = {Route::Function, 0x71};
	auto arm = [&] { return send(prefix, true, {Route::Pass, 0}, false, true); };

	// JIS Eisu can arrive without a matching key-up. Only a new prefix
	// down after the converted key is released should arm the next chord.
	for (int i = 0; i < 3; ++i) {
		CHECK(arm().route == Route::Suppress);
		auto result = send(a, true, character);
		CHECK(result.route == Route::Translate && result.flags == 0);
		CHECK(arm().route == Route::Suppress); // repeat while A is held
		CHECK(send(a, false).route == Route::Suppress);
		CHECK(send(a, true, character).route == Route::Pass);
		CHECK(send(a, false).route == Route::Pass);
	}
	CHECK(send(prefix, false).route == Route::Suppress);

	// Prefix is one-shot. Character repeats use the retained conversion
	// and each event carries its own Shift snapshot.
	CHECK(arm().route == Route::Suppress);
	const auto first = send(a, true, character);
	CHECK(first.route == Route::Translate && first.vk == 'A' && first.flags == 0);
	CHECK(send(prefix, true, {Route::Pass, 0}, false, true).route == Route::Suppress);
	const auto repeatShift = send(a, true, character, true);
	const auto repeatPlain = send(a, true, character);
	CHECK(repeatShift.route == Route::Translate && repeatShift.flags == (INPUTKEY_SHIFT | INPUTKEY_REPEAT));
	CHECK(repeatPlain.route == Route::Translate && repeatPlain.flags == INPUTKEY_REPEAT);
	CHECK(send(enter, true, once).route == Route::Pass); // prefix repeat did not rearm
	CHECK(send(enter, false, once).route == Route::Pass);
	CHECK(send(prefix, false).route == Route::Suppress);
	CHECK(send(a, true, {Route::Pass, 0}).route == Route::Translate); // layout/modifier/prefix change
	CHECK(send(a, false).route == Route::Suppress);
	CHECK(send(a, true, character).route == Route::Pass);
	CHECK(send(a, false, character).route == Route::Pass);

	// Physical main Enter and keypad Enter are separate. The execution
	// dialog (and other one-shot actions) must not receive repeat or up.
	CHECK(enter != keypadEnter);
	CHECK(arm().route == Route::Suppress);
	CHECK(send(enter, true, once).route == Route::Translate);
	CHECK(send(enter, true, once).route == Route::Suppress);
	CHECK(send(keypadEnter, true, once).route == Route::Pass);
	CHECK(send(keypadEnter, false, once).route == Route::Pass);
	CHECK(send(enter, false, once).route == Route::Suppress);
	CHECK(send(prefix, false).route == Route::Suppress);

	// Prefix release without a conversion cancels the pending prefix.
	CHECK(arm().route == Route::Suppress);
	CHECK(send(prefix, false).route == Route::Suppress);
	CHECK(send(a, true, character).route == Route::Pass);
	CHECK(arm().route == Route::Suppress);
	CHECK(send(a, true, character).route == Route::Pass); // held before prefix
	CHECK(send(a, false, character).route == Route::Pass);
	CHECK(send(a, true, character).route == Route::Translate);
	CHECK(send(a, false, character).route == Route::Suppress);
	CHECK(send(prefix, false).route == Route::Suppress);

	// Multiple simultaneous F-keys: retained destination, independent ups.
	CHECK(arm().route == Route::Suppress);
	auto d = send(a, true, f1);
	CHECK(d.route == Route::Function && d.vk == f1.vk && d.down);
	CHECK(send(prefix, false).route == Route::Suppress);
	CHECK(arm().route == Route::Suppress);
	d = send(enter, true, f2);
	CHECK(d.route == Route::Function && d.vk == f2.vk && d.down);
	d = send(a, true, f2, true); // ignored changed mapping and Shift
	CHECK(d.route == Route::Function && d.vk == f1.vk && d.down);
	d = send(a, false);
	CHECK(d.route == Route::Function && d.vk == f1.vk && !d.down);
	CHECK(send(a, false).route == Route::Pass);
	CHECK(send(prefix, false).route == Route::Suppress);
	std::vector<unsigned> released;
	state.reset([&](unsigned vk) { released.push_back(vk); });
	CHECK(released.size() == 1 && released[0] == f2.vk);
	CHECK(send(enter, false).route == Route::Pass);
	CHECK(send(a, true, character).route == Route::Pass);
	CHECK(send(a, false).route == Route::Pass);

	// Handled shortcuts are one-shot, including release after Ctrl/Alt up.
	CHECK(send(a, true, character, false, false, true).route == Route::Suppress);
	CHECK(send(a, true, character, false, false, true).route == Route::Suppress);
	CHECK(send(a, true, character).route == Route::Suppress);
	CHECK(send(a, false).route == Route::Suppress);
	CHECK(shortcutCalls == 1);
	shortcutHandled = false;
	CHECK(send(a, true, character, false, false, true).route == Route::Pass);
	CHECK(send(a, true, character, false, false, true).route == Route::Pass);
	CHECK(send(a, false).route == Route::Pass);
	CHECK(shortcutCalls == 2);
	shortcutHandled = true;
	CHECK(arm().route == Route::Suppress);
	CHECK(send(a, true, character, false, false, true, true).route == Route::Suppress);
	CHECK(send(a, true, character, false, false, true, true).route == Route::Suppress);
	CHECK(send(a, false).route == Route::Suppress);
	CHECK(shortcutCalls == 3);
	CHECK(send(prefix, false).route == Route::Suppress);

	// Unmodified source vs injected input and scan-code-less input.
	CHECK(keyId('A', 0x1e, false, false) == keyId('Q', 0x1e, false, false));
	CHECK(a != keyId('A', 0x1e, false, true));
	CHECK(a != keyId('A', 0, false, false));
	CHECK(keyId(255, 0, true, true) < KeyCount);

	// Reset also clears an unconsumed prefix.
	CHECK(arm().route == Route::Suppress);
	state.reset([&](unsigned vk) { released.push_back(vk); });
	CHECK(released.size() == 1);
	CHECK(send(a, true, character).route == Route::Pass);
	std::cout << "keyinput: all checks passed\n";
	return EXIT_SUCCESS;
}
