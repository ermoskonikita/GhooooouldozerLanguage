#include "Virtual_Machine.h"
#include "OpCode.h"
#include "MethodID.h"
#include <iostream>
#include <stdexcept>
#include <type_traits>
#include <cstring>
#include <cmath>
#include <cctype>
#include <sstream>
#include <algorithm>

namespace {
	template <typename T>
	decltype(auto) to_arith(const T& v) {
		if constexpr (std::is_same_v<T, char>) {
			return static_cast<int32_t>(static_cast<unsigned char>(v));
		}
		else {
			return v;
		}
	}
}

Virtual_Machine::Virtual_Machine(std::vector<uint8_t> bc) : bytecode(std::move(bc)), variables(1024, Value{ 0 }) {}

int32_t Virtual_Machine::read_int32() {
	uint32_t arg = 0;
	for (int i = 0; i < 4; i++) {
		arg |= static_cast<uint32_t>(bytecode[ip++]) << (8 * i);
	}

	return static_cast<int32_t>(arg);
}

uint16_t Virtual_Machine::read_uint16() {
	uint16_t arg = 0;
	for (int i = 0; i < 2; i++) {
		arg |= static_cast<uint16_t>(bytecode[ip++]) << (8 * i);
	}

	return arg;
}

double Virtual_Machine::read_double() {
	uint64_t arg = 0;
	for (int i = 0; i < 8; i++) {
		arg |= static_cast<uint64_t>(bytecode[ip++]) << (8 * i);
	}

	double val = 0;
	std::memcpy(&val, &arg, sizeof(uint64_t));
	if (!std::isfinite(val)) {
		throw std::runtime_error("Floating-point overflow!");
	}

	return val;
}

char Virtual_Machine::read_char() {
	return static_cast<char>(bytecode[ip++]);
}

int32_t Virtual_Machine::pop_int(const char* error_msg) {
	const int32_t* ptr = std::get_if<int32_t>(&stack.back());
	if (!ptr) {
		throw std::runtime_error(error_msg);
	}

	int32_t val = *ptr;
	stack.pop_back();
	return val;

}

void Virtual_Machine::pop_two(Value& right, Value& left) {
	right = std::move(stack.back());
	stack.pop_back();
	left = std::move(stack.back());
	stack.pop_back();
}

Value Virtual_Machine::input_num(const Value& prnt_val) {
	Value val;

	std::string str;
	do {
		print_value(prnt_val);

		if (!std::getline(std::cin, str)) {
			throw std::runtime_error("Unexpected end of input!");
		}

		if (str.empty()) {
			std::cout << "Error input! Try again!\n";
			continue;
		}

	
		while (!str.empty() && std::isspace(static_cast<unsigned char>(str.back()))) str.pop_back();
		size_t s = str.size();
		size_t start_i = 0;
		while (start_i < s && std::isspace(static_cast<unsigned char>(str[start_i]))) start_i++;

		if (str.substr(start_i, s - start_i) == "true") {
			return int32_t{1};
		}
		else if (str.substr(start_i, s - start_i) == "false") {
			return int32_t{0};
		}

		size_t i = start_i;
		if (i < s && 
			(str[i] == '+' || str[i] == '-')) {
			i++;
		}

		if (i == s || !std::isdigit(static_cast<unsigned char>(str[i]))) {
			std::cout << "Error input! Try again!\n";
			continue;
		}

		while (i < s && std::isdigit(static_cast<unsigned char>(str[i]))) i++;

		bool is_double = false;
		if (i < s && str[i] == '.') {
			is_double = true;
			if (++i == s || !std::isdigit(static_cast<unsigned char>(str[i]))) {
				std::cout << "Error input! Try again!\n";
				continue;
			}
			while (i < s && std::isdigit(static_cast<unsigned char>(str[i]))) i++;
		}
		size_t end_i = i;

		if (i != s) {
			std::cout << "Error input! Try again!\n";
			continue;
		}

		if (!is_double) {
			try {
				val = static_cast<int32_t>(std::stoi(str.substr(start_i,end_i - start_i)));
			}
			catch (...) {
				std::cout << "Error input! Try again!\n";
				continue;
			}
		}
		else {
			try {
				val = std::stod(str.substr(start_i, end_i - start_i));
			}
			catch (...) {
				std::cout << "Error input! Try again!\n";
				continue;
			}
		}
		break;

	} while(true);

	return val;
}

char Virtual_Machine::input_char(const Value& prnt_val) {
	std::string ch;
	do {
		print_value(prnt_val);

		if (!std::getline(std::cin, ch)) {
			throw std::runtime_error("Unexpected end of input!");
		}
		if (ch.size() != 1) {
			std::cout << "Error input! Try again!\n";
			continue;
		}
		break;
	} while (1);

	return ch[0];
}

std::string Virtual_Machine::input_str(const Value& prnt_val) {
	std::string str;
	print_value(prnt_val);
	if (!std::getline(std::cin, str)) {
		throw std::runtime_error("Unexpected end of input!");
	}
	return str;
}

Value& Virtual_Machine::get_var_slot(int32_t adr, bool is_local) {
	if (is_local) {
		if (adr < 0 || static_cast<size_t>(fp + adr) >= locals_stack.size()) {
			throw std::runtime_error("Local variable address out of bounds!");
		}
		return locals_stack[fp + static_cast<size_t>(adr)];
	}
	else {
		if (adr < 0 || static_cast<size_t>(adr) >= variables.size()) {
			throw std::runtime_error("Variable address out of bounds!");
		}
		return variables[static_cast<size_t>(adr)];
	}
}

bool Virtual_Machine::is_truthy(const Value& val) const {
	
	return std::visit([&](auto&& v) -> bool {
		using V = std::decay_t<decltype(v)>;

		if constexpr(std::is_same_v<V, int32_t>) {
			return v != 0;
		}
		else if constexpr (std::is_same_v<V, double>) {
			return v != 0.0;
		}
		else if constexpr (std::is_same_v<V, char>) {
			return v != '\0';
		}
		else if constexpr (std::is_same_v<V, std::string>) {
			return !v.empty();
		}
		else if constexpr (std::is_same_v<V, ArrayRef>) {
			return true;
		}
		}, val);
}

void Virtual_Machine::print_value(const Value& val) const {
	std::visit([&](auto&& v) {
		using V = std::decay_t<decltype(v)>;

		if constexpr (std::is_same_v<V, int32_t> || std::is_same_v<V, double> ||
			std::is_same_v<V, char> || std::is_same_v<V, std::string>) {
			std::cout << v;
		}
		else if constexpr (std::is_same_v<V, ArrayRef>) {
			if (v.arr_ptr >= heap.size()) {
				throw std::runtime_error("Invalid array pointer on PRINT!");
			}

			size_t s = heap[v.arr_ptr].size();
			std::cout << '[';
			for (size_t i = 0; i < s; i++) {
				print_value(heap[v.arr_ptr][i]);
				if (i + 1 != s) std::cout << ", ";
			}
			std::cout << ']';
		}
		else {
			static_assert(sizeof(V) == 0, "Unhandled type in print_value!");
		}
		}, val);
}

void Virtual_Machine::exec_method(uint16_t method_id, uint8_t argc) {
	if (stack.size() < static_cast<size_t>(argc) + 1) {
		throw std::runtime_error("Stack underflow on CALL_METHOD!");
	}

	size_t receiver_idx = stack.size() - 1 - argc;

	MethodID method = static_cast<MethodID>(method_id);

	if (ArrayRef* arr = std::get_if<ArrayRef>(&stack[receiver_idx])) {

		if (arr->arr_ptr >= heap.size()) {
			throw std::runtime_error("Invalid array pointer on CALL_METHOD!");
		}

		std::deque<Value>& heap_arr = heap[arr->arr_ptr];
		if (method == MethodID::PUSH_BACK) {
			if (argc != 1) {
				throw std::runtime_error("Invalid argument count on push_back!");
			}

			if (heap_arr.size() >= MAX_ARRAY_SIZE) {
				throw std::runtime_error("Array size limit exceeded on push_back!");
			}

			heap_arr.push_back(std::move(stack.back()));
			stack.pop_back();
		}
		else if (method == MethodID::POP_BACK) {
			if (argc != 0) {
				throw std::runtime_error("Invalid argument count on pop_back!");
			}

			if (heap_arr.empty()) {
				throw std::runtime_error("Array underflow on pop_back!");
			}

			stack[receiver_idx] = std::move(heap_arr.back());
			heap_arr.pop_back();
		}
		else if (method == MethodID::PUSH_FRONT) {
			if (argc != 1) {
				throw std::runtime_error("Invalid argument count on push_front!");
			}

			if (heap_arr.size() >= MAX_ARRAY_SIZE) {
				throw std::runtime_error("Array size limit exceeded on push_front!");
			}

			heap_arr.push_front(std::move(stack.back()));
			stack.pop_back();
		}
		else if (method == MethodID::POP_FRONT) {
			if (argc != 0) {
				throw std::runtime_error("Invalid argument count on pop_front!");
			}

			if (heap_arr.empty()) {
				throw std::runtime_error("Array underflow on pop_front!");
			}

			stack[receiver_idx] = std::move(heap_arr.front());
			heap_arr.pop_front();
		}
		else if (method == MethodID::INSERT) {
			if (argc != 2) {
				throw std::runtime_error("Invalid argument count on insert!");
			}

			if (heap_arr.size() >= MAX_ARRAY_SIZE) {
				throw std::runtime_error("Array size limit exceeded on insert!");
			}

			const int32_t* index_ptr = std::get_if<int32_t>(&stack[receiver_idx + 1]);
			if (!index_ptr) {
				throw std::runtime_error("Index must be an integer on insert!");
			}
			int32_t idx = *index_ptr;
			if (idx < 0 || static_cast<size_t>(idx) > heap_arr.size()) {
				throw std::runtime_error("Array index out of bounds on insert!");
			}

			heap_arr.insert(heap_arr.begin() + idx, std::move(stack.back()));
			stack.pop_back(); 
			stack.pop_back(); 
		}
		else if (method == MethodID::ERASE) {
			if (argc != 1) {
				throw std::runtime_error("Invalid argument count on erase!");
			}

			if (heap_arr.empty()) {
				throw std::runtime_error("Array underflow on erase!");
			}

			const int32_t* index_ptr = std::get_if<int32_t>(&stack.back());
			if (!index_ptr) {
				throw std::runtime_error("Index must be an integer on erase!");
			}
			int32_t idx = *index_ptr;
			if (idx < 0 || static_cast<size_t>(idx) >= heap_arr.size()) {
				throw std::runtime_error("Array index out of bounds on erase!");
			}

			stack[receiver_idx] = std::move(heap_arr[idx]);
			heap_arr.erase(heap_arr.begin() + idx);
			stack.pop_back();
		}
		else if (method == MethodID::CLEAR) {
			if (argc != 0) {
				throw std::runtime_error("Invalid argument count on clear!");
			}
			heap_arr.clear();
		}
		else if (method == MethodID::RESIZE) {
			if (argc != 1) {
				throw std::runtime_error("Invalid argument count on resize!");
			}

			const int32_t* size_ptr = std::get_if<int32_t>(&stack.back());
			if (!size_ptr) {
				throw std::runtime_error("Size must be an integer on resize!");
			}
			int32_t size = *size_ptr;
			if (size < 0 || static_cast<size_t>(size) > MAX_ARRAY_SIZE) {
				throw std::runtime_error("Size out of bounds on resize!");
			}

			heap_arr.resize(size, Value{0});
			stack.pop_back();
		}
		else if (method == MethodID::SIZE) {
			if (argc != 0) {
				throw std::runtime_error("Invalid argument count on size!");
			}
			stack.back() = static_cast<int32_t>(heap_arr.size());
		}
		else if (method == MethodID::EMPTY) {
			if (argc != 0) {
				throw std::runtime_error("Invalid argument count on empty!");
			}
			stack.back() = static_cast<int32_t>(heap_arr.empty());
		}
		else if (method == MethodID::FRONT) {
			if (argc != 0) {
				throw std::runtime_error("Invalid argument count on front!");
			}

			if (heap_arr.empty()) {
				throw std::runtime_error("Array underflow on front!");
			}

			stack.back() = heap_arr.front();
		}
		else if (method == MethodID::BACK) {
			if (argc != 0) {
				throw std::runtime_error("Invalid argument count on back!");
			}

			if (heap_arr.empty()) {
				throw std::runtime_error("Array underflow on back!");
			}

			stack.back() = heap_arr.back();
		}
		else if (method == MethodID::FIND) {
			if (argc != 1) {
				throw std::runtime_error("Invalid argument count on find!");
			}

			auto it = std::find(heap_arr.begin(),heap_arr.end(),stack.back());
			stack.pop_back();
			int32_t find_idx = it == heap_arr.end() ? -1 : static_cast<int32_t>(it - heap_arr.begin());
			stack.back() = find_idx;
		}
		else {
			throw std::runtime_error("Unsupported method for array!");
		}
	}
	else {
		throw std::runtime_error("Cannot call method on primitive type!");
	}
}

void Virtual_Machine::run() {
	while (running && ip < bytecode.size()) {
		OpCode code = static_cast<OpCode>(bytecode[ip++]);
		switch (code) {
		case OpCode::PUSH:
		{
			if (ip + 4 > bytecode.size()) {
				throw std::runtime_error("Unexpected end of bytecode while reading operand!");
			}

			int32_t arg = read_int32();
			stack.push_back(arg);
			break;
		}
		case OpCode::PUSH_DOUBLE:
		{
			if (ip + 8 > bytecode.size()) {
				throw std::runtime_error("Unexpected end of bytecode while reading operand!");
			}

			double arg = read_double();
			stack.push_back(arg);
			break;
		}
		case OpCode::PUSH_CHAR:
		{
			if (ip + 1 > bytecode.size()) {
				throw std::runtime_error("Unexpected end of bytecode while reading operand!");
			}

			char arg = read_char();
			stack.push_back(arg);
			break;
		}
		case OpCode::PUSH_STR:
		{
			if (ip + 4 > bytecode.size()) {
				throw std::runtime_error("Unexpected end of bytecode while reading operand!");
			}

			int32_t len = read_int32();
			if (len < 0 || static_cast<size_t>(len) > bytecode.size() - ip) {
				throw std::runtime_error("Unexpected end of bytecode while reading operand!");
			}
			if (len > 10'000'000) {
				throw std::runtime_error("String operand exceeds maximum allowed length!");
			}

			std::string str(reinterpret_cast<const char*>(bytecode.data() + ip), static_cast<size_t>(len));
			ip += static_cast<size_t>(len);
			stack.push_back(std::move(str));
			break;
		}
		case OpCode::POP:
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow!");
			}

			stack.pop_back();
			break;
		case OpCode::DUP:
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow!");
			}

			stack.push_back(stack.back());
			break;
		case OpCode::ADD:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on ADD!");
			}

			Value right, left;
			pop_two(right, left);

			std::visit([&](auto&& l, auto&& r) {
				using L = std::decay_t<decltype(l)>;
				using R = std::decay_t<decltype(r)>;

				if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, int32_t>) {
					int64_t sum = static_cast<int64_t>(l) + r;
					if (sum > INT32_MAX || sum < INT32_MIN) {
						throw std::runtime_error("Overflow on ADD!");
					}
					stack.emplace_back(static_cast<int32_t>(sum));
				}
				else if constexpr (std::is_same_v<L, char> && std::is_same_v<R, char>) {
					stack.emplace_back(to_arith(l) + to_arith(r));
				}
				else if constexpr (
					(std::is_same_v<L, int32_t> && std::is_same_v<R, char>) || 
					(std::is_same_v<L, char> && std::is_same_v<R, int32_t>)
					) {
					int64_t sum = static_cast<int64_t>(to_arith(l)) + to_arith(r);
					if (sum > 255 || sum < 0) {
						throw std::runtime_error("Overflow on ADD!");
					}
					stack.emplace_back(static_cast<char>(sum));
				}
				else if constexpr (std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) {
					double res = static_cast<double>(to_arith(l)) + to_arith(r);
					if (!std::isfinite(res)) {
						throw std::runtime_error("Floating-point overflow on ADD!");
					}
					stack.emplace_back(res);
				}
				else if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, std::string>) {
					stack.emplace_back(std::to_string(l) + r);
				}
				else if constexpr (std::is_same_v<L, std::string> && std::is_same_v<R, int32_t>) {
					l += std::to_string(r);
					stack.emplace_back(std::move(l));
				}
				else if constexpr (
					(std::is_same_v<L, std::string> && std::is_same_v<R, double>) ||
					(std::is_same_v<L, double> && std::is_same_v<R, std::string>)
					) {
					std::ostringstream oss;
					oss << l << r;
					stack.emplace_back(std::move(oss).str());
				}
				else if constexpr (std::is_same_v<L, std::string> && std::is_same_v<R, char>) {
					l.push_back(r);
					stack.emplace_back(std::move(l));
				}
				else if constexpr (std::is_same_v<L, char> && std::is_same_v<R, std::string>) {
					r.insert(0,1,l);
					stack.emplace_back(std::move(r));
				}
				else if constexpr (std::is_same_v<L, std::string> && std::is_same_v<R, std::string>) {
					l += r;
					stack.emplace_back(std::move(l));
				}
				else {
					throw std::runtime_error("Invalid operand types on ADD!");
				}
				}, left, right);

			break;
		}
		case OpCode::SUB:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on SUB!");
			}

			Value right, left;
			pop_two(right, left);

			std::visit([&](auto&& l, auto&& r) {
				using L = std::decay_t<decltype(l)>;
				using R = std::decay_t<decltype(r)>;

				if constexpr (
					(std::is_same_v<L, int32_t> && std::is_same_v<R, int32_t>) ||
					(std::is_same_v<L, int32_t> && std::is_same_v<R, char>)
					) {
					int64_t sub = static_cast<int64_t>(l) - to_arith(r);
					if (sub > INT32_MAX || sub < INT32_MIN) {
						throw std::runtime_error("Overflow on SUB!");
					}
					stack.push_back(static_cast<int32_t>(sub));
				}
				else if constexpr (std::is_same_v<L, char> && std::is_same_v<R, char>) {
					stack.push_back(to_arith(l) - to_arith(r));
				}
				else if constexpr (std::is_same_v<L, char> && std::is_same_v<R, int32_t>)
				{
					int64_t sub = to_arith(l) - static_cast<int64_t>(r);
					if (sub > 255 || sub < 0) {
						throw std::runtime_error("Overflow on SUB!");
					}
					stack.push_back(static_cast<char>(sub));
				}
				else if constexpr (std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) {
					double res = static_cast<double>(to_arith(l)) - to_arith(r);
					if (!std::isfinite(res)) {
						throw std::runtime_error("Floating-point overflow on SUB!");
					}
					stack.push_back(res);
				}
				else {
					throw std::runtime_error("Invalid operand types on SUB!");
				}
				}, left, right);

			break;
		}
		case OpCode::MUL:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on MUL!");
			}

			Value right, left;
			pop_two(right, left);

			std::visit([&](auto&& l, auto&& r) {
				using L = std::decay_t<decltype(l)>;
				using R = std::decay_t<decltype(r)>;

				if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, int32_t>) {
					int64_t mul = static_cast<int64_t>(l) * r;
					if (mul > INT32_MAX || mul < INT32_MIN) {
						throw std::runtime_error("Overflow on MUL!");
					}
					stack.push_back(static_cast<int32_t>(mul));
				}
				else if constexpr (std::is_same_v<L, char> && std::is_same_v<R, int32_t>) {
					if (r > 10'000'000) {
						throw std::runtime_error("Resulting string is too large on MUL!");
					}
					if (r < 0) {
						throw std::runtime_error("Invalid operand on MUL!");
					}
					stack.push_back(std::string(r, l));
				}
				else if constexpr ( std::is_same_v<L, int32_t> && std::is_same_v<R, char>) {
					if (l > 10'000'000) {
						throw std::runtime_error("Resulting string is too large on MUL!");
					}
					if (l < 0) {
						throw std::runtime_error("Invalid operand on MUL!");
					}
					stack.push_back(std::string(l,r));
				}
				else if constexpr (std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) {
					double res = static_cast<double>(to_arith(l)) * to_arith(r);
					if (!std::isfinite(res)) {
						throw std::runtime_error("Floating-point overflow on MUL!");
					}
					stack.push_back(res);
				}
				else if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, std::string>) {
					if (l < 0 || l > 10000 || static_cast<uint64_t>(l) * r.size() > 10'000'000) {
						throw std::runtime_error("Resulting string is too large on MUL!");
					}

					if (l == 0) {
						stack.push_back(std::string(""));
						return;
					}
					r.reserve(static_cast<size_t>(l)* r.size());

					std::string str = r;
					for (int32_t i = 1; i < l; i++) r += str;
					stack.push_back(std::move(r));
				}
				else if constexpr (std::is_same_v<L, std::string> && std::is_same_v<R, int32_t>) {
					if (r < 0 || r > 10000 || static_cast<uint64_t>(r) * l.size() > 10'000'000) {
						throw std::runtime_error("Resulting string is too large on MUL!");
					}

					if (r == 0) {
						stack.push_back(std::string(""));
						return;
					}
					l.reserve(static_cast<size_t>(r) * l.size());

					std::string str = l;
					for (int32_t i = 1; i < r; i++) l += str;
					stack.push_back(std::move(l));
				}
				else {
					throw std::runtime_error("Invalid operand types on MUL!");
				}
				}, left, right);

			break;
		}
		case OpCode::DIV:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on DIV!");
			}
			
			Value right, left;
			pop_two(right, left);

			std::visit([&](auto&& l, auto&& r) {
				using L = std::decay_t<decltype(l)>;
				using R = std::decay_t<decltype(r)>;

				if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, int32_t>) {
					if (r == 0) {
						throw std::runtime_error("Division by zero!");
					}
					if (l == INT32_MIN && r == -1) {
						throw std::runtime_error("Overflow on DIV!");
					}

					stack.push_back(l / r);
				}
				else if constexpr (std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) {
					if (to_arith(r) == 0) {
						throw std::runtime_error("Division by zero!");
					}

					double res = static_cast<double>(to_arith(l)) / to_arith(r);
					if (!std::isfinite(res)) {
						throw std::runtime_error("Floating-point overflow on DIV!");
					}
					stack.push_back(res);
				}
				else {
					throw std::runtime_error("Invalid operand types on DIV!");
				}
				}, left, right);

			break;
		}
		case OpCode::MOD:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on MOD!");
			}

			int32_t right, left;
			right = pop_int("Invalid operand types on MOD!");
			left = pop_int("Invalid operand types on MOD!");

			if (right == 0) {
				throw std::runtime_error("Division by zero!");
			}
			if (left == INT32_MIN && right == -1) {
				throw std::runtime_error("Overflow on MOD!");
			}

			stack.push_back(left % right);
			break;
		}
		case OpCode::NEG:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on NEG!");
			}

			if (int32_t* num = std::get_if<int32_t>(&stack.back())) {
				if (*num == INT32_MIN) {
					throw std::runtime_error("Overflow on NEG!");
				}
				*num = -*num;
			}
			else if (double* dbl_num = std::get_if<double>(&stack.back())) {
				*dbl_num = -*dbl_num;
			}
			else {
				throw std::runtime_error("Invalid operand types on NEG!");
			}

			break;
		}
		case OpCode::INC:
		case OpCode::DEC:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on increment/decrement!");
			}

			if (int32_t* num = std::get_if<int32_t>(&stack.back())) {
				if ((*num == INT32_MIN && code == OpCode::DEC) ||
					(*num == INT32_MAX && code == OpCode::INC)) {
					throw std::runtime_error("Overflow on increment/decrement!");
				}
				if (code == OpCode::INC) ++(*num);
				else --(*num);
			}
			else if (double* dbl_num = std::get_if<double>(&stack.back())) {
				if (code == OpCode::INC) ++(*dbl_num);
				else --(*dbl_num);
				if (!std::isfinite(*dbl_num)) {
					throw std::runtime_error("Floating-point overflow on increment/decrement!");
				}
			}
			else if (char* ch = std::get_if<char>(&stack.back())) {
				if ((to_arith(*ch) == 0 && code == OpCode::DEC) ||
					(to_arith(*ch) == 255 && code == OpCode::INC)) {
					throw std::runtime_error("Overflow on increment/decrement!");
				}
				if (code == OpCode::INC) ++(*ch);
				else --(*ch);
			}
			else {
				throw std::runtime_error("Invalid operand type on increment/decrement!");
			}

			break;
		}
		case OpCode::BAND:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on BAND!");
			}

			int32_t right, left;
			right = pop_int("Invalid operand types on BAND!");
			left = pop_int("Invalid operand types on BAND!");

			stack.push_back(left & right);
			break;
		}
		case OpCode::BOR:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on BOR!");
			}

			int32_t right, left;
			right = pop_int("Invalid operand types on BOR!");
			left = pop_int("Invalid operand types on BOR!");

			stack.push_back(left | right);
			break;
		}
		case OpCode::BXOR:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on BXOR!");
			}

			int32_t right, left;
			right = pop_int("Invalid operand types on BXOR!");
			left = pop_int("Invalid operand types on BXOR!");

			stack.push_back(left ^ right);
			break;
		}
		case OpCode::BNOT:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on BNOT!");
			}

			if (int32_t* num = std::get_if<int32_t>(&stack.back())) {
				*num = ~*num;
			}
			else {
				throw std::runtime_error("Invalid operand types on BNOT!");
			}

			break;
		}
		case OpCode::SHL:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on SHL!");
			}

			int32_t right, left;
			right = pop_int("Invalid operand types on SHL!");
			left = pop_int("Invalid operand types on SHL!");

			if (right < 0 || right >= 32) {
				throw std::runtime_error("Shift count out of bounds on SHL!");
			}

			stack.push_back(static_cast<int32_t>(static_cast<uint32_t>(left) << right));
			break;
		}
		case OpCode::SHR:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on SHR!");
			}

			int32_t right, left;
			right = pop_int("Invalid operand types on SHR!");
			left = pop_int("Invalid operand types on SHR!");

			if (right < 0 || right >= 32) {
				throw std::runtime_error("Shift count out of bounds on SHR!");
			}

			stack.push_back(left >> right);
			break;
		}
		case OpCode::LT:
		case OpCode::LE:
		case OpCode::GT:
		case OpCode::GE:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on comparison!");
			}

			Value right, left;
			pop_two(right, left);

			std::visit([&](auto&& l, auto&& r) {
				using L = std::decay_t<decltype(l)>;
				using R = std::decay_t<decltype(r)>;

				if constexpr ((std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) ||
					(std::is_same_v<L, std::string> && std::is_same_v<R, std::string>)) {
					bool res = false;
					if (code == OpCode::LT) res = to_arith(l) < to_arith(r);
					else if (code == OpCode::LE) res = to_arith(l) <= to_arith(r);
					else if (code == OpCode::GT) res = to_arith(l) > to_arith(r);
					else if (code == OpCode::GE) res = to_arith(l) >= to_arith(r);
					stack.push_back(static_cast<int32_t>(res));
				}
				else {
					throw std::runtime_error("Invalid operand types on comparison!");
				}
				}, left, right);

			break;
		}
		case OpCode::EQ:
		case OpCode::NE:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on comparison!");
			}

			Value right, left;
			pop_two(right, left);

			bool res = std::visit([&](auto&& l, auto&& r) -> bool {
				using L = std::decay_t<decltype(l)>;
				using R = std::decay_t<decltype(r)>;

				if constexpr ((std::is_same_v<L, R>)) {
					return l == r;
				}
				else if constexpr (std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) {
					return static_cast<double>(to_arith(l)) == to_arith(r);
				}
				else {
					return false;
				}
				}, left, right);

			if (code == OpCode::NE) res = !res;
			stack.push_back(static_cast<int32_t>(res));
			break;
		}
		case OpCode::AND:
		case OpCode::OR:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on comparison or logical operation!");
			}

			Value right, left;
			pop_two(right, left);

			bool res = false;
			bool left_to_bool = is_truthy(left);
			bool right_to_bool = is_truthy(right);

			if (code == OpCode::AND) res = left_to_bool && right_to_bool;
			if (code == OpCode::OR) res = left_to_bool || right_to_bool;
			stack.push_back(static_cast<int32_t>(res));

			break;
		}
		case OpCode::NOT:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on NOT!");
			}

			stack.back() = static_cast<int32_t>(!is_truthy(stack.back()));
			break;
		}
		case OpCode::JMP:
		{
			if (ip + 4 > bytecode.size()) {
				throw std::runtime_error("Unexpected end of bytecode while reading operand!");
			}

			int64_t pointer = ip;
			pointer += read_int32();

			if (pointer >= static_cast<int64_t>(bytecode.size()) || pointer < 0) {
				throw std::runtime_error("Jump target out of bytecode bounds!");
			}

			ip = pointer;
			break;
		}
		case OpCode::JZ:
		case OpCode::JNZ:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow!");
			}

			if (ip + 4 > bytecode.size()) {
				throw std::runtime_error("Unexpected end of bytecode while reading operand!");
			}

			int64_t pointer = ip;
			pointer += read_int32();
			if (pointer >= static_cast<int64_t>(bytecode.size()) || pointer < 0) {
				throw std::runtime_error("Jump target out of bytecode bounds!");
			}

			bool cond = is_truthy(stack.back());
			stack.pop_back();

			if (cond && code == OpCode::JZ) break;
			if (!cond && code == OpCode::JNZ) break;

			ip = pointer;
			break;
		}
		case OpCode::PRINT:
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on PRINT!");
			}
			print_value(stack.back());
			stack.pop_back();
			break;
		case OpCode::INPUT:
		case OpCode::INPUT_CHAR:
		case OpCode::INPUT_STR:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on INPUT!");
			}

			Value val = std::move(stack.back());
			stack.pop_back();

			if(code == OpCode::INPUT) stack.push_back(input_num(val));
			else if (code == OpCode::INPUT_CHAR) stack.push_back(input_char(val));
			else stack.push_back(input_str(val));
			break;
		}
		case OpCode::TO_INT:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on CAST_TO_INT!");
			}

			Value val = std::move(stack.back());
			stack.pop_back();

			if (std::holds_alternative<int32_t>(val)) {
				stack.push_back(std::move(val));
			}
			else if (const double* dbl_num = std::get_if <double> (&val)) {
				if (!std::isfinite(*dbl_num)) {
					throw std::runtime_error("Floating-point overflow on CAST_TO_INT!");
				}
				if (*dbl_num >= static_cast<int64_t>(INT32_MAX) + 1 ||
					*dbl_num <= static_cast<int64_t>(INT32_MIN) - 1) {
					throw std::runtime_error("Overflow on CAST_TO_INT!");
				}
				stack.push_back(static_cast<int32_t>(*dbl_num));
			}
			else if (const char* ch = std::get_if<char>(&val)) {
				stack.push_back(to_arith(*ch));
			}
			else if (std::string* str = std::get_if<std::string>(&val)) {
				int32_t i_num = 0;
				try {
					size_t index = 0;
					while (!str->empty() && std::isspace(static_cast<unsigned char>(str->back()))) str->pop_back();

					i_num = std::stoi(*str, &index);
					if (index != str->size()) {
						throw std::runtime_error("Invalid operand on CAST_TO_INT!");
					}
				}
				catch (std::exception&) {
					throw std::runtime_error("Invalid operand on CAST_TO_INT!");
				}
				stack.push_back(i_num);
			}
			else {
				throw std::runtime_error("Invalid operand type on CAST_TO_INT!");
			}

			break;
		}
		case OpCode::TO_DOUBLE:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on CAST_TO_DOUBLE!");
			}

			Value val = std::move(stack.back());
			stack.pop_back();

			if (const int32_t* num = std::get_if<int32_t>(&val)) {
				stack.push_back(static_cast<double>(*num));
			}
			else if (std::holds_alternative<double>(val)) {
				stack.push_back(std::move(val));
			}
			else if (const char* ch = std::get_if<char>(&val)) {
				stack.push_back(static_cast<double>(to_arith(*ch)));
			}
			else if (std::string* str = std::get_if<std::string>(&val)) {
				double d_num = 0;
				try {
					size_t index = 0;
					while (!str->empty() && std::isspace(static_cast<unsigned char>(str->back()))) str->pop_back();

					d_num = std::stod(*str, &index);
					if (!std::isfinite(d_num)) {
						throw std::runtime_error("Floating-point overflow on CAST_TO_DOUBLE!");
					}
					if (index != str->size()) {
						throw std::runtime_error("Invalid operand on CAST_TO_DOUBLE!");
					}
				}
				catch (std::exception&) {
					throw std::runtime_error("Invalid operand on CAST_TO_DOUBLE!");
				}
				stack.push_back(d_num);
			}
			else {
				throw std::runtime_error("Invalid operand type on CAST_TO_DOUBLE!");
			}

			break;
		}
		case OpCode::TO_CHAR:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on CAST_TO_CHAR!");
			}

			Value val = std::move(stack.back());
			stack.pop_back();

			if (const int32_t* num = std::get_if<int32_t>(&val)) {
				if (*num >= 256 || *num < 0) {
					throw std::runtime_error("Overflow on CAST_TO_CHAR!");
				}
				stack.push_back(static_cast<char>(static_cast<unsigned char>(*num)));
			}
			else if (const double* dbl_num = std::get_if <double>(&val)) {
				if (!std::isfinite(*dbl_num)) {
					throw std::runtime_error("Floating-point overflow on CAST_TO_CHAR!");
				}
				if (*dbl_num >= 256 || *dbl_num < 0) {
					throw std::runtime_error("Overflow on CAST_TO_CHAR!");
				}
				stack.push_back(static_cast<char>(static_cast<unsigned char>(*dbl_num)));
			}
			else if (std::holds_alternative<char>(val)) {
				stack.push_back(std::move(val));
			}
			else if (const std::string* str = std::get_if<std::string>(&val)) {
				if (str->size() != 1) {
					throw std::runtime_error("Invalid operand on CAST_TO_CHAR!");
				}
				stack.push_back((*str)[0]);
			}
			else {
				throw std::runtime_error("Invalid operand type on CAST_TO_CHAR!");
			}

			break;
		}
		case OpCode::TO_STR:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on CAST_TO_STR!");
			}

			Value val = std::move(stack.back());
			stack.pop_back();

			if (const int32_t* num = std::get_if<int32_t>(&val)) {
				stack.push_back(std::to_string(*num));
			}
			else if (const double* dbl_num = std::get_if <double>(&val)) {
				std::ostringstream os;
				os << *dbl_num;
				stack.push_back(os.str());
			}
			else if (const char* ch = std::get_if<char>(&val)) {
				stack.push_back(std::string(1,*ch));
			}
			else if (std::holds_alternative<std::string>(val)) {
				stack.push_back(std::move(val));
			}
			else {
				throw std::runtime_error("Invalid operand type on CAST_TO_STR!");
			}

			break;
		}
		case OpCode::TO_BOOL:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on CAST_TO_BOOL!");
			}

			stack.back() = static_cast<int32_t>(is_truthy(stack.back()));
			break;
		}
		case OpCode::LEN:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on LEN!");
			}

			size_t size = 0;
			if (const std::string* str = std::get_if<std::string>(&stack.back())) {
				size = str->size();
				if (size > INT32_MAX) {
					throw std::runtime_error("Overflow on LEN!");
				}
			}
			else if (const ArrayRef* arr = std::get_if<ArrayRef>(&stack.back())) {
				if (arr->arr_ptr >= heap.size()) {
					throw std::runtime_error("Invalid array pointer on LEN!");
				}
				size = heap[arr->arr_ptr].size();
				if (size > 10'000'000) {
					throw std::runtime_error("Overflow on LEN!");
				}
			}
			else throw std::runtime_error("Invalid variable type on LEN!");

			stack.pop_back();
			stack.push_back(static_cast<int32_t>(size));
			break;
		}
		case OpCode::COPY:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on COPY!");
			}

			if (const ArrayRef* arr = std::get_if<ArrayRef>(&stack.back())) {
				if (heap.size() >= static_cast<size_t>(INT32_MAX)) {
					throw std::runtime_error("Heap overflow on COPY!");
				}
				if (arr->arr_ptr >= heap.size()) {
					throw std::runtime_error("Invalid array pointer on COPY!");
				}
				if (heap[arr->arr_ptr].size() > MAX_ARRAY_SIZE) {
					throw std::runtime_error("Invalid array size on COPY!");
				}
				heap.push_back(heap[arr->arr_ptr]);
				stack.pop_back();
				stack.emplace_back(ArrayRef{ heap.size() - 1 });
			}

			break;
		}
		case OpCode::LOAD:
		case OpCode::LOAD_LOCAL:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on LOAD!");
			}

			int32_t adr = pop_int("Invalid variable type on LOAD!");
			Value& val = get_var_slot(adr, code == OpCode::LOAD_LOCAL);

			stack.push_back(val);
			break;
		}
		case OpCode::STORE:
		case OpCode::STORE_LOCAL:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on STORE!");
			}

			int32_t adr = pop_int("Invalid variable type on STORE!");
			Value& val = get_var_slot(adr, code == OpCode::STORE_LOCAL);

			val = std::move(stack.back());
			stack.pop_back();
			break;
		}
		case OpCode::LOAD_INDEX:
		case OpCode::LOAD_LOCAL_INDEX:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on LOAD_INDEX!");
			}

			int32_t adr = pop_int("Invalid variable type on LOAD_INDEX!");
			int32_t index = pop_int("Invalid variable type on LOAD_INDEX!");
			Value& val = get_var_slot(adr, code == OpCode::LOAD_LOCAL_INDEX);

			if (const ArrayRef* arr = std::get_if<ArrayRef>(&val)) {
				if (arr->arr_ptr >= heap.size()) {
					throw std::runtime_error("Invalid array pointer on LOAD_INDEX!");
				}
				size_t size = heap[arr->arr_ptr].size();
				if (index < 0 || static_cast<size_t>(index) >= size) {
					throw std::runtime_error("Array index out of bounds on LOAD_INDEX!");
				}
				stack.push_back(heap[arr->arr_ptr][static_cast<size_t>(index)]);
				break;
			}
			if (const std::string* str = std::get_if<std::string>(&val)) {
				if (index < 0 || static_cast<size_t>(index) >= str->size()) {
					throw std::runtime_error("String index out of bounds on LOAD_INDEX!");
				}
				stack.push_back((*str)[static_cast<size_t>(index)]);
				break;
			}
			throw std::runtime_error("Invalid variable type on LOAD_INDEX!");

			break;
		}
		case OpCode::STORE_INDEX:
		case OpCode::STORE_LOCAL_INDEX:
		{
			if (stack.size() < 3) {
				throw std::runtime_error("Stack underflow on STORE_INDEX!");
			}

			int32_t adr = pop_int("Invalid variable type on STORE_INDEX!");
			int32_t index = pop_int("Invalid variable type on STORE_INDEX!");

			Value& val = get_var_slot(adr, code == OpCode::STORE_LOCAL_INDEX);

			if (const ArrayRef* arr = std::get_if<ArrayRef>(&val)) {
				if (arr->arr_ptr >= heap.size()) {
					throw std::runtime_error("Invalid array pointer on STORE_INDEX!");
				}
				size_t size = heap[arr->arr_ptr].size();
				if (index < 0 || static_cast<size_t>(index) >= size) {
					throw std::runtime_error("Array index out of bounds on STORE_INDEX!");
				}
				heap[arr->arr_ptr][static_cast<size_t>(index)] = std::move(stack.back());
				stack.pop_back();
				break;
			}
			if (std::string* str = std::get_if<std::string>(&val)) {
				if (index < 0 || static_cast<size_t>(index) >= str->size()) {
					throw std::runtime_error("String index out of bounds on STORE_INDEX!");
				}

				Value load_val = std::move(stack.back());
				stack.pop_back();

				if (const char* load_char = std::get_if<char>(&load_val)) {
					(*str)[static_cast<size_t>(index)] = *load_char;
					break;
				}
				if (const int32_t* load_num = std::get_if<int32_t>(&load_val)) {
					if (*load_num < 0 || *load_num > 255) {
						throw std::runtime_error("Character code out of bounds on STORE_INDEX!");
					}

					(*str)[static_cast<size_t>(index)] = static_cast<char>(static_cast<unsigned char>(*load_num));
					break;
				}
				throw std::runtime_error("Invalid variable type on STORE_INDEX!");
			}
			throw std::runtime_error("Invalid variable type on STORE_INDEX!");

			break;
		}
		case OpCode::BUILD_ARRAY:
		{
			if (ip + 4 > bytecode.size()) {
				throw std::runtime_error("Unexpected end of bytecode while reading operand!");
			}

			int32_t size = read_int32();
			if (size < 0 || static_cast<size_t>(size) > MAX_ARRAY_SIZE) {
				throw std::runtime_error("Invalid array size on BUILD_ARR!");
			}

			size_t stack_size = stack.size();
			if (stack_size < static_cast<size_t>(size)) {
				throw std::runtime_error("Stack underflow on BUILD_ARR!");
			}

			size_t heap_index = heap.size();
			if (heap_index > INT32_MAX) {
				throw std::runtime_error("Heap overflow on BUILD_ARR!");
			}
			heap.emplace_back();
			for (size_t i = 0; i < static_cast<size_t>(size); i++) {
				heap.back().push_front(std::move(stack.back()));
				stack.pop_back();
			}

			stack.emplace_back(ArrayRef{ heap_index });
			break;
		}
		case OpCode::CALL_METHOD:
		{
			if (ip + 3 > bytecode.size()) {
				throw std::runtime_error("Unexpected end of bytecode while reading operand!");
			}

			uint16_t method_id = read_uint16();
			uint8_t argc = bytecode[ip++];
			exec_method(method_id, argc);

			break;
		}
		case OpCode::CALL:
		{
			if (ip + 4 > bytecode.size()) {
				throw std::runtime_error("Unexpected end of bytecode while reading operand!");
			}

			int64_t pointer = ip;
			int32_t jmp = read_int32();

			if (call_stack.size() >= 10000) {
				throw std::runtime_error("Call stack overflow!");
			}
			call_stack.push_back(CallFrame{ ip, fp });
			fp = locals_stack.size();

			pointer += jmp;
			if (pointer < 0 || pointer >= static_cast<int64_t>(bytecode.size())) {
				throw std::runtime_error("Jump target out of bytecode bounds!");
			}
			ip = pointer;

			break;
		}
		case OpCode::RET:
		{
			if (call_stack.empty()) {
				throw std::runtime_error("Call stack underflow on RET!");
			}

			CallFrame frame = call_stack.back();
			call_stack.pop_back();

			if (fp > locals_stack.size()) {
				throw std::runtime_error("Corrupted frame pointer on RET!");
			}
			locals_stack.resize(fp);

			ip = frame.return_ip;
			fp = frame.prev_fp;

			break;
		}
		case OpCode::ENTER:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on ENTER!");
			}

			int32_t l_counter = pop_int("Invalid variable type on ENTER!");
			if (l_counter < 0 || l_counter >= 10000) {
				throw std::runtime_error("Invalid number of local_variables!");
			}

			if (locals_stack.size() + static_cast<size_t>(l_counter) >= 10'000'000) {
				throw std::runtime_error("Locals stack overflow!");
			}
			locals_stack.resize(locals_stack.size() + static_cast<size_t>(l_counter), Value{ 0 });

			break;
		}
		case OpCode::SWAP:
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on SWAP!");
			}
			std::swap(stack.back(), *(stack.end() - 2));
			break;
		case OpCode::SWAP3:
			if (stack.size() < 3) {
				throw std::runtime_error("Stack underflow on SWAP3!");
			}
			std::swap(stack.back(), *(stack.end() - 3));
			break;
		case OpCode::HALT:
			running = false;
			break;
		default:
			throw std::runtime_error("Unknown instruction!");
		}
	}
}