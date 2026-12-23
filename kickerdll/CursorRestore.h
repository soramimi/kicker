#pragma once

// Keep this state trivially initialized for the shared DLL data segment.
struct CursorRestore {
	int x;
	int y;
	bool pending;

	template<class SetPosition>
	bool restore(SetPosition setPosition)
	{
		if (!pending) return true;
		if (!setPosition(x, y)) return false;
		pending = false;
		return true;
	}
};
