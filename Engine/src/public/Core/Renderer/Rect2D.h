#pragma once
#include <cstdint>

struct Offset2D {
	u32 x;
	u32 y;
};

struct Extent2D {
	u32 width;
	u32 height;
};

struct Rect2D {
	Offset2D offset;
	Extent2D extent;
};