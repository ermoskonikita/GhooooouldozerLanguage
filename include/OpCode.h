#pragma once
#include <cstdint>
#include <cstddef>

inline constexpr size_t MAX_ARRAY_SIZE = 10'000'000;
inline constexpr size_t MAX_STRING_SIZE = 10'000'000;
inline constexpr size_t MAX_HEAP_SIZE = 10'000'000;

enum class OpCode : uint8_t {
	// Stack manipulation & Literals
	PUSH = 0x01,
	PUSH_DOUBLE = 0x02,
	PUSH_CHAR = 0x03,
	PUSH_STR = 0x04,
	POP = 0x05,
	DUP = 0x06,
	DUP2 = 0x07,
	SWAP = 0x08,
	SWAP3 = 0x09,

	// Arithmetic
	ADD = 0x0A,
	SUB = 0x0B,
	MUL = 0x0C,
	DIV = 0x0D,
	MOD = 0x0E,
	NEG = 0x0F,

	// Increment & Decrement
	INC = 0x10,
	DEC = 0x11,

	// Comparison & Logic
	LT = 0x12,
	LE = 0x13,
	GT = 0x14,
	GE = 0x15,
	EQ = 0x16,
	NE = 0x17,
	AND = 0x18,
	OR = 0x19,
	NOT = 0x1A,

	// Bitwise
	BAND = 0x1B,
	BOR = 0x1C,
	BXOR = 0x1D,
	BNOT = 0x1E,
	SHL = 0x1F,
	SHR = 0x20,

	// Control flow & Functions
	JMP = 0x21,
	JZ = 0x22,
	JNZ = 0x23,
	CALL = 0x24,
	RET = 0x25,

	// Global memory & Heap
	LOAD = 0x26,
	STORE = 0x27,
	GET_INDEX = 0x28,
	SET_INDEX = 0x29,
	BUILD_ARRAY = 0x2A,

	// Local frame memory
	ENTER = 0x2B,
	LOAD_LOCAL = 0x2C,
	STORE_LOCAL = 0x2D,

	// I/O
	PRINT = 0x2E,
	INPUT = 0x2F,
	INPUT_STR = 0x30,
	INPUT_CHAR = 0x31,

	// Built-in operations
	LEN = 0x32,
	COPY = 0x33,
	DEEP_COPY = 0x34,

	// Type conversions
	TO_INT = 0x35,
	TO_DOUBLE = 0x36,
	TO_CHAR = 0x37,
	TO_STR = 0x38,
	TO_BOOL = 0x39,

	// Methods
	CALL_METHOD = 0x3A,

	// Objects
	NEW_OBJ = 0x3B,
	GET_FIELD = 0x3C,
	SET_FIELD = 0x3D,

	// System
	HALT = 0xFF
};