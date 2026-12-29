#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

enum class TypeKind : uint8_t {
	Struct,
	Class
};

struct TypeInfo {
	std::string name;
	TypeKind kind = TypeKind::Struct;
	std::unordered_map<uint16_t, uint16_t> name_to_slots;
	std::vector<std::string> names;
};