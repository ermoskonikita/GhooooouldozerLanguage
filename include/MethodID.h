#pragma once
#include <cstdint>

enum class MethodID : uint16_t {
	PUSH_BACK = 0x0001,
	POP_BACK = 0x0002,
	PUSH_FRONT = 0x0003,
	POP_FRONT = 0x0004,
	INSERT = 0x0005,
	ERASE = 0x0006,
	CLEAR = 0x0007,
	RESIZE = 0x0008,
	SIZE = 0x0009,
	EMPTY = 0x000A,
	FRONT = 0x000B,
	BACK = 0x000C,
	FIND = 0x000D
};