#pragma once

namespace movement_keys {

bool Install();
void SettingsChanged();
void Reset();
void Uninstall();

enum Direction { Forward, Back, Left, Right, Count };

// Track the two physical bindings per action that Source accepts. An unnumbered
// press uses -1. An unnumbered release clears both keys, including impulse-down.
struct Button {
	int keys[2] = {};
	bool muted = false;
	bool Held() const { return keys[0] || keys[1]; }

	bool Press(int key)
	{
		if (!key) key = -1;
		if (keys[0] == key || keys[1] == key || (keys[0] && keys[1])) return false;
		keys[keys[0] ? 1 : 0] = key;
		return true;
	}

	void Release(int key)
	{
		for (int& k : keys) if (!key || k == key) k = 0;
	}
};

struct State {
	Button buttons[Count];
	int last[2] = { Forward, Left };

	// send(direction, down, key) goes straight to the original command callback.
	template<class Send>
	void Sync(int axis, bool nulls, Send send)
	{
		for (int d = axis * 2; d < axis * 2 + 2; ++d) {
			Button& b = buttons[d];
			const bool mute = nulls && b.Held() && buttons[d ^ 1].Held() && last[axis] != d;
			if (mute == b.muted) continue;
			b.muted = mute;
			if (mute) send(d, false, 0);
			else for (int key : b.keys) if (key) send(d, true, key);
		}
	}

	template<class Send>
	void Move(int d, bool down, int key, bool nulls, Send send)
	{
		Button& b = buttons[d];
		if (down) {
			if (b.Press(key)) {
				last[d / 2] = d;
				const bool replay = b.muted;
				Sync(d / 2, nulls, send);
				if (replay) return; // Sync already restored both bindings.
			}
			if (!b.muted) send(d, true, key);
		} else {
			b.Release(key);
			// A numbered release preserves impulse-down for one tick on a tap.
			// Clear it when switching straight back to the held opposite.
			const bool restore = !b.Held() && buttons[d ^ 1].muted;
			if (!b.muted) send(d, false, restore ? 0 : key);
			Sync(d / 2, nulls, send);
		}
	}

	template<class Send>
	void Jump(bool nulls, Send send)
	{
		// Forget even a suppressed forward key so releasing back cannot revive it.
		if (buttons[Forward].Held()) Move(Forward, false, 0, nulls, send);
	}
};

}
