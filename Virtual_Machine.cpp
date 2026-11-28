#include "Virtual_Machine.h"
#include "OpCode.h"
#include <iostream>
#include <stdexcept>
#include <limits>
#include <type_traits>

Virtual_Machine::Virtual_Machine(std::vector<uint8_t> bc) : bytecode(std::move(bc)), variables(1024, Value{ 0 }) {}

int32_t Virtual_Machine::read_int32() {
	uint32_t arg = 0;
	for (int i = 0; i < 4; i++) {
		arg |= static_cast<uint32_t>(bytecode[ip++]) << (8 * i);
	}

	return static_cast<int32_t>(arg);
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

int32_t Virtual_Machine::input_num() {
	int32_t val;

	do {
		if (!(std::cin >> val)) {
			if (std::cin.eof()) {
				throw std::runtime_error("Unexpected end of input!");
			}
			std::cin.clear();
			std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
			std::cout << "Error input! Try again!\n";
		}
		else {
			while (std::cin.peek() == ' ' || std::cin.peek() == '\t') {
				std::cin.get();
			}
			if (std::cin.peek() != '\n' && std::cin.peek() != std::char_traits<char>::eof()) {
				std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
				std::cout << "Error input! Try again!\n";
				continue;
			}
			std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
			break;
		}
	} while (1);

	return val;
}

std::string Virtual_Machine::input_str() {
	std::string str;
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

		if constexpr (std::is_same_v<V, int32_t> || std::is_same_v<V, std::string>) {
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
		case OpCode::PUSH_STR:
		{
			if (ip + 4 > bytecode.size()) {
				throw std::runtime_error("Unexpected end of bytecode while reading operand!");
			}

			int32_t len = read_int32();
			if (len < 0 || static_cast<size_t>(len) > bytecode.size() - ip) {
				throw std::runtime_error("Unexpected end of bytecode while reading operand!");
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

			std::visit([&](auto&& l,auto&& r) {
				using L = std::decay_t<decltype(l)>;
				using R = std::decay_t<decltype(r)>;

				if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, int32_t>) {
					int64_t sum = static_cast<int64_t>(l) + r;
					if (sum > INT32_MAX || sum < INT32_MIN) {
						throw std::runtime_error("Overflow on ADD!");
					}
					stack.push_back(static_cast<int32_t>(sum));
				}
				else if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, std::string>) {
					stack.push_back(std::to_string(l) + r);
				}
				else if constexpr (std::is_same_v<L, std::string> && std::is_same_v<R, int32_t>) {
					l += std::to_string(r);
					stack.push_back(std::move(l));
				}
				else if constexpr (std::is_same_v<L, std::string> && std::is_same_v<R, std::string>) {
					l += r;
					stack.push_back(std::move(l));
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

				if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, int32_t>) {
					int64_t sub = static_cast<int64_t>(l) - r;
					if (sub > INT32_MAX || sub < INT32_MIN) {
						throw std::runtime_error("Overflow on SUB!");
					}
					stack.push_back(static_cast<int32_t>(sub));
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
				stack.back() = -*num;
			}
			else {
				throw std::runtime_error("Invalid operand types on NEG!");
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
				stack.back() = ~*num;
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
					if (code == OpCode::LT) res = l < r;
					else if (code == OpCode::LE) res = l <= r;
					else if (code == OpCode::GT) res = l > r;
					else if (code == OpCode::GE) res = l >= r;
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
					return static_cast<double>(l) == static_cast<double>(r);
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
		{
			stack.push_back(input_num());
			break;
		}
		case OpCode::INPUT_STR:
		{
			stack.push_back(input_str());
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
				stack.push_back(std::string(1,(*str)[static_cast<size_t>(index)]));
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

				if (const std::string* load_str = std::get_if<std::string>(&load_val);load_str && load_str->size() == 1) {
					(*str)[static_cast<size_t>(index)] = (*load_str)[0];
					break;
				}
				if (const int32_t* load_num = std::get_if<int32_t>(&load_val)) {
					if (*load_num < 0 || *load_num > 255) {
						throw std::runtime_error("Character code out of bounds on STORE_INDEX!");
					}

					(*str)[static_cast<size_t>(index)] = static_cast<unsigned char>(*load_num);
					break;
				}
				throw std::runtime_error("Invalid variable type on STORE_INDEX!");
			}
			throw std::runtime_error("Invalid variable type on STORE_INDEX!");

			break;
		}
		case OpCode::ALLOC:
		case OpCode::ALLOC_LOCAL:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on ALLOC!");
			}

			int32_t adr = pop_int("Invalid variable type on ALLOC!");
			Value& slot = get_var_slot(adr, code == OpCode::ALLOC_LOCAL);

			int32_t size = pop_int("Invalid variable type on ALLOC!");
			if (size < 0 || size > 10'000'000) {
				throw std::runtime_error("Invalid array size on ALLOC!");
			}

			size_t heap_index = heap.size();
			if (heap_index > INT32_MAX) {
				throw std::runtime_error("Heap overflow on ALLOC!");
			}

			heap.emplace_back(static_cast<size_t>(size), Value{ 0 });
			slot = ArrayRef{ heap_index };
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