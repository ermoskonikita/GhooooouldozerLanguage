#pragma once
#include <vector>
#include <unordered_map>
#include <string>
#include <cstdint>
#include "OpCode.h"

class Assembler {
private:
	std::vector<std::string> op_vector;

	void PushCaseArg(std::vector<uint8_t>& bytecode, std::unordered_map<std::string, size_t>::iterator it, size_t position);
	void PushArg(std::vector<uint8_t>& bytecode, size_t& i);
	void PushDoubleArg(std::vector<uint8_t>& bytecode, size_t& i);
	void PushCharArg(std::vector<uint8_t>& bytecode, size_t& i);
	void PushStr(std::vector<uint8_t>& bytecode, size_t& i, size_t& position);
	void PushUint16Arg(std::vector<uint8_t>& bytecode, size_t& i);
	void PushUint8Arg(std::vector<uint8_t>& bytecode, size_t& i);
public:
	Assembler(const std::vector<std::string>& str_vec);
	std::vector<uint8_t> Compile();
};