#include "Assembler.h"
#include <stdexcept>
#include <cstring>
#include <cmath>

static const std::unordered_map<std::string_view, OpCode> SimpleOps = {
		{ "POP", OpCode::POP },{ "DUP", OpCode::DUP },{ "DUP2", OpCode::DUP2 },
		{ "ADD", OpCode::ADD },{ "SUB", OpCode::SUB },{ "MUL", OpCode::MUL },
		{ "DIV", OpCode::DIV },{ "MOD", OpCode::MOD },{ "NEG", OpCode::NEG },
		{ "INC", OpCode::INC },{ "DEC", OpCode::DEC },
		{ "BAND", OpCode::BAND },{ "BOR", OpCode::BOR },{ "BXOR", OpCode::BXOR },
		{ "BNOT", OpCode::BNOT },{ "SHL", OpCode::SHL },{ "SHR", OpCode::SHR },
		{ "LT", OpCode::LT },{ "LE", OpCode::LE },{ "GT", OpCode::GT },
		{ "GE", OpCode::GE },{ "EQ", OpCode::EQ },{ "NE", OpCode::NE },
		{ "AND", OpCode::AND },{ "OR", OpCode::OR },{ "NOT", OpCode::NOT },
		{ "PRINT", OpCode::PRINT },{ "INPUT", OpCode::INPUT },{ "INPUT_CHAR", OpCode::INPUT_CHAR },{ "INPUT_STR", OpCode::INPUT_STR },
		{ "LEN", OpCode::LEN },{ "COPY", OpCode::COPY },{ "DEEP_COPY", OpCode::DEEP_COPY }, { "RET", OpCode::RET },
		{ "ENTER", OpCode::ENTER },{ "LOAD", OpCode::LOAD },{ "STORE", OpCode::STORE },
		{ "LOAD_LOCAL", OpCode::LOAD_LOCAL },{ "STORE_LOCAL", OpCode::STORE_LOCAL },
		{ "GET_INDEX", OpCode::GET_INDEX },{ "SET_INDEX", OpCode::SET_INDEX },
		{ "GET_FIELD", OpCode::GET_FIELD },{ "SET_FIELD", OpCode::SET_FIELD },
		{ "TO_INT", OpCode::TO_INT },{ "TO_DOUBLE", OpCode::TO_DOUBLE },{ "TO_CHAR", OpCode::TO_CHAR },
		{ "TO_STR", OpCode::TO_STR },{ "TO_BOOL", OpCode::TO_BOOL },
		{ "SWAP", OpCode::SWAP },{ "SWAP3", OpCode::SWAP3 },{ "HALT", OpCode::HALT }
};

void Assembler::PushCaseArg(std::vector<uint8_t>& bytecode, std::unordered_map<std::string, size_t>::iterator it, size_t position) {
	int64_t offset = static_cast<int64_t>(it->second) - (static_cast<int64_t>(position) + 1);
	if (offset < INT32_MIN || offset > INT32_MAX) {
		throw std::runtime_error("Assembler: Jump offset out of 32-bit range!");
	}

	uint32_t arg = static_cast<uint32_t>(offset);
	for (int k = 0; k < 4; k++) {
		bytecode.push_back(static_cast<uint8_t>(arg));
		arg >>= 8;
	}
}

void Assembler::PushArg(std::vector<uint8_t>& bytecode, size_t& i) {
	uint32_t arg;
	try {
		size_t index = 0;
		arg = std::stoi(op_vector[i],&index);
		if (index != op_vector[i].size()) {
			throw std::runtime_error("Assembler: Fatal error!");
		}
	}
	catch (...) {
		throw std::runtime_error("Assembler: Fatal error!");
	}

	for (int k = 0; k < 4; k++) {
		bytecode.push_back(static_cast<uint8_t>(arg));
		arg >>= 8;
	}
}

void Assembler::PushDoubleArg(std::vector<uint8_t>& bytecode, size_t& i) {
	double arg;
	try {
		size_t index = 0;
		arg = std::stod(op_vector[i],&index);
		if(index != op_vector[i].size()) {
			throw std::runtime_error("Assembler: Fatal error!");
		}
		if (!std::isfinite(arg)) {
			throw std::runtime_error("Assembler: Fatal error!");
		}
	}
	catch (...) {
		throw std::runtime_error("Assembler: Fatal error!");
	}

	uint64_t bits = 0;
	std::memcpy(&bits, &arg, sizeof(uint64_t));

	for (int k = 0; k < 8; k++) {
		bytecode.push_back(static_cast<uint8_t>(bits));
		bits >>= 8;
	}
}

void Assembler::PushCharArg(std::vector<uint8_t>& bytecode, size_t& i) {
	const std::string& char_s = op_vector[i];
	if (char_s.size() != 1) {
		throw std::runtime_error("Assembler: Size of char must be 1!");
	}
	bytecode.push_back(static_cast<uint8_t>(char_s[0]));
}

void Assembler::PushStr(std::vector<uint8_t>& bytecode, size_t& i, size_t& position) {
	int32_t raw_len;
	try {
		raw_len = std::stoi(op_vector[i++]);
	}
	catch (...) {
		throw std::runtime_error("Assembler: Fatal error!");
	}

	if (raw_len < 0 ||  raw_len > MAX_STRING_SIZE) {
		throw std::runtime_error("Assembler: resulting string is too large!");
	}

	if (i >= op_vector.size() || static_cast<size_t>(raw_len) != op_vector[i].size()) {
		throw std::runtime_error("Assembler: Fatal error!");
	}

	position += raw_len;
	uint32_t len = static_cast<uint32_t>(raw_len);
	for (int k = 0; k < 4; k++) {
		bytecode.push_back(static_cast<uint8_t>(len));
		len >>= 8;
	}

	for (char c : op_vector[i]) {
		bytecode.push_back(static_cast<uint8_t>(c));
	}
}

void Assembler::PushUint16Arg(std::vector<uint8_t>& bytecode, size_t& i) {
	int32_t raw_arg32;
	try {
		size_t index = 0;
		raw_arg32 = std::stoi(op_vector[i], &index);
		if (index != op_vector[i].size() || raw_arg32 > UINT16_MAX || raw_arg32 < 0) {
			throw std::runtime_error("Assembler: Fatal error!");
		}
	}
	catch (...) {
		throw std::runtime_error("Assembler: Fatal error!");
	}

	uint16_t arg = static_cast<uint16_t>(raw_arg32);
	for (int k = 0; k < 2; k++) {
		bytecode.push_back(static_cast<uint8_t>(arg));
		arg >>= 8;
	}
}

void Assembler::PushUint8Arg(std::vector<uint8_t>& bytecode, size_t& i) {
	int32_t raw_arg32;
	try {
		size_t index = 0;
		raw_arg32 = std::stoi(op_vector[i], &index);
		if (index != op_vector[i].size() || raw_arg32 > UINT8_MAX || raw_arg32 < 0) {
			throw std::runtime_error("Assembler: Fatal error!");
		}
	}
	catch (...) {
		throw std::runtime_error("Assembler: Fatal error!");
	}

	uint8_t arg = static_cast<uint8_t>(raw_arg32);
	bytecode.push_back(arg);
}

Assembler::Assembler(const std::vector<std::string>& str_vec) {
	for (const std::string& line : str_vec) {
		size_t first_space = line.find(' ');
		if (first_space == std::string::npos) {
			op_vector.push_back(line);
			continue;
		}

		std::string op_str = line.substr(0, first_space);
		std::string rest_str = line.substr(first_space + 1);
		if (op_str == "PUSH_STR" || op_str == "CALL_METHOD") {
			op_vector.push_back(std::move(op_str));
			size_t second_space = rest_str.find(' ');
			if (second_space == std::string::npos) {
				throw std::runtime_error("Assembler: Fatal error!");
			}
			else {
				op_vector.push_back(rest_str.substr(0,second_space));
				op_vector.push_back(rest_str.substr(second_space + 1));
			}
		}
		else {
			op_vector.push_back(std::move(op_str));
			op_vector.push_back(std::move(rest_str));
		}
	}
}

std::vector<uint8_t> Assembler::Compile() {
	std::vector<uint8_t> bytecode;
	std::unordered_map<std::string, size_t> cases;

	size_t size = op_vector.size();
	size_t position = 0;

	for (size_t i = 0; i < size; i++) {
		const std::string& str = op_vector[i];
		if (str == "PUSH" || str == "BUILD_ARRAY" || str == "JMP" || str == "JZ" || str == "JNZ" || str == "CALL") {
			position += 5;
			i++;
		}
		else if (str == "PUSH_DOUBLE") {
			position += 9;
			i++;
		}
		else if (str == "PUSH_CHAR") {
			position += 2;
			i++;
		}
		else if (str == "PUSH_STR") {
			if (++i < size) {
				position += 5;

				int32_t len = 0;
				try { len = std::stoi(op_vector[i]); }
				catch (...) {
					throw std::runtime_error("Assembler: Fatal error!");
				}

				if (len < 0 || len > MAX_STRING_SIZE) {
					throw std::runtime_error("Assembler: resulting string is too large!");
				}
				position += len;
				i++;
			}
			else {
				throw std::runtime_error("Assembler: Fatal error!");
			}
		}
		else if (str == "CALL_METHOD") {
			position += 4;
			i += 2;
		}
		else if (str == "NEW_OBJ") {
			position += 3;
			i++;
		}
		else if (auto it = SimpleOps.find(op_vector[i]); it != SimpleOps.end()) position++;
		else if (!op_vector[i].empty() && op_vector[i].back() == ':') {
			std::string c{ op_vector[i].begin(),op_vector[i].end() - 1 };
			if (cases.count(c)) {
				throw std::runtime_error("Assembler: Fatal error! Repeating label!");
			}
			cases.emplace(c, position);
		}
		else throw std::runtime_error("Assembler: Fatal error! Unknown operation!");
	}

	if (position > static_cast<size_t>(INT32_MAX)) {
		throw std::runtime_error("Assembler: Bytecode size exceeds 2GB limit!");
	}
	bytecode.reserve(position);
	position = 0;
	for (size_t i = 0; i < size; i++) {
		const std::string& str = op_vector[i];

		if (str == "PUSH") {
			if (++i == size) {
				throw std::runtime_error("Assembler: Fatal error!");
			}
			bytecode.push_back(static_cast<uint8_t>(OpCode::PUSH));
			PushArg(bytecode, i);
			position += 5;
		}
		else if (str == "PUSH_DOUBLE") {
			if (++i == size) {
				throw std::runtime_error("Assembler: Fatal error!");
			}
			bytecode.push_back(static_cast<uint8_t>(OpCode::PUSH_DOUBLE));
			PushDoubleArg(bytecode, i);
			position += 9;
		}
		else if (str == "PUSH_CHAR") {
			if (++i == size) {
				throw std::runtime_error("Assembler: Fatal error!");
			}
			bytecode.push_back(static_cast<uint8_t>(OpCode::PUSH_CHAR));
			PushCharArg(bytecode, i);
			position += 2;
		}
		else if (str == "PUSH_STR") {
			if (++i == size) {
				throw std::runtime_error("Assembler: Fatal error!");
			}
			position += 5;

			bytecode.push_back(static_cast<uint8_t>(OpCode::PUSH_STR));
			PushStr(bytecode, i, position);
		}
		else if (str == "BUILD_ARRAY") {
			if (++i == size) {
				throw std::runtime_error("Assembler: Fatal error!");
			}
			bytecode.push_back(static_cast<uint8_t>(OpCode::BUILD_ARRAY));
			PushArg(bytecode, i);
			position += 5;
		}
		else if (str == "CALL_METHOD") {
			if (++i == size) {
				throw std::runtime_error("Assembler: Fatal error!");
			}

			bytecode.push_back(static_cast<uint8_t>(OpCode::CALL_METHOD));
			PushUint16Arg(bytecode, i);

			if (++i == size) {
				throw std::runtime_error("Assembler: Fatal error!");
			}
			PushUint8Arg(bytecode, i);
			position += 4;
		}
		else if (str == "JMP") {
			if (++i == size) {
				throw std::runtime_error("Assembler: Fatal error!");
			}
			bytecode.push_back(static_cast<uint8_t>(OpCode::JMP));
			if (auto it = cases.find(op_vector[i]); it != cases.end()) {
				PushCaseArg(bytecode, it, position);
			}
			else PushArg(bytecode, i);
			
			position += 5;
		}
		else if (str == "JZ") {
			if (++i == size) {
				throw std::runtime_error("Assembler: Fatal error!");
			}
			bytecode.push_back(static_cast<uint8_t>(OpCode::JZ));
			if (auto it = cases.find(op_vector[i]); it != cases.end()) {
				PushCaseArg(bytecode, it, position);
			}
			else PushArg(bytecode, i);

			position += 5;
		}
		else if (str == "JNZ") {
			if (++i == size) {
				throw std::runtime_error("Assembler: Fatal error!");
			}
			bytecode.push_back(static_cast<uint8_t>(OpCode::JNZ));
			if (auto it = cases.find(op_vector[i]); it != cases.end()) {
				PushCaseArg(bytecode, it, position);
			}
			else PushArg(bytecode, i);

			position += 5;
		}
		else if (str == "CALL") {
			if (++i == size) {
				throw std::runtime_error("Assembler: Fatal error! Undeclared function!");
			}
			bytecode.push_back(static_cast<uint8_t>(OpCode::CALL));
			if (auto it = cases.find(op_vector[i]); it != cases.end()) {
				PushCaseArg(bytecode, it, position);
				position += 5;
			}
			else {
				throw std::runtime_error("Assembler: Fatal error! Undeclared function!");
			}
		}
		else if (str == "NEW_OBJ"){
			if (++i == size) {
				throw std::runtime_error("Assembler: Fatal error!");
			}

			bytecode.push_back(static_cast<uint8_t>(OpCode::NEW_OBJ));
			PushUint16Arg(bytecode, i);
			position += 3;
		}
		else if (auto it = SimpleOps.find(op_vector[i]); it != SimpleOps.end()) {
			bytecode.push_back(static_cast<uint8_t>(it->second));
			position++;
		}
		else if (str.back() == ':') continue;
		else {
			throw std::runtime_error("Assembler: Fatal error! Unknown operation!");
		}
	}

	return bytecode;
}