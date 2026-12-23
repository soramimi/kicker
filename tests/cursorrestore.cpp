#include "../kickerdll/CursorRestore.h"
#include <cstdlib>

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (false)

int main()
{
	CursorRestore cursor = {-120, 340, true};
	int attempts = 0;
	auto setPosition = [&](int x, int y) {
		++attempts;
		return attempts == 2 && x == -120 && y == 340;
	};

	CHECK(!cursor.restore(setPosition));
	CHECK(cursor.pending && attempts == 1);
	CHECK(cursor.restore(setPosition));
	CHECK(!cursor.pending && attempts == 2);
	CHECK(cursor.restore(setPosition));
	CHECK(attempts == 2);
	return EXIT_SUCCESS;
}
