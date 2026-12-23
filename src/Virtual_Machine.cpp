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
			return int32_t{ 1 };
		}
		else if (str.substr(start_i, s - start_i) == "false") {
			return int32_t{ 0 };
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
				val = static_cast<int32_t>(std::stoi(str.substr(start_i, end_i - start_i)));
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

	} while (true);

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

		if constexpr (std::is_same_v<V, int32_t>) {
			return v != 0;
		}
		else if constexpr (std::is_same_v<V, double>) {
			return v != 0.0;
		}
		else if constexpr (std::is_same_v<V, char>) {
			return v != '\0';
		}
		else if constexpr (std::is_same_v<V, ObjectRef>) {
			return std::visit([&](auto&& obj) -> bool {
				using Obj = std::decay_t<decltype(obj)>;
				if constexpr (std::is_same_v<Obj, std::string> || 
					std::is_same_v<Obj, std::deque<Value>>) {
					return !obj.empty();
				}
				else {
					return true;
				}
				},get_heap_obj(v));
		}
		else {
			static_assert(sizeof(V) == 0, "Unhandled type in is_truthy!");
		}
		}, val);
}

void Virtual_Machine::print_value(const Value& val) const {
	std::vector<size_t> active;
	print_value_impl(val, active);
}

void Virtual_Machine::print_value_impl(const Value& val,std::vector<size_t>& active) const {
	std::visit([&](auto&& v) {
		using V = std::decay_t<decltype(v)>;

		if constexpr (std::is_same_v<V, int32_t> || std::is_same_v<V, double> ||
			std::is_same_v<V, char>) {
			std::cout << v;
		}
		else if constexpr (std::is_same_v<V, ObjectRef>) {
			std::visit([&](auto&& obj) {
				using Obj = std::decay_t<decltype(obj)>;
				if constexpr (std::is_same_v<Obj, std::string>) {
					std::cout << obj;
				}
				else if constexpr (std::is_same_v<Obj, std::deque<Value>>) {
					if (std::find(active.begin(), active.end(), v.id) != active.end()) {
						std::cout << "[...]";
						return;
					}
					if (active.size() >= 100) {
						throw std::runtime_error("Max print depth exceeded!");
					}
					active.push_back(v.id);
					size_t s = obj.size();
					std::cout << '[';
					for (size_t i = 0; i < s; i++) {
						print_value_impl(obj[i],active);
						if (i + 1 != s) std::cout << ", ";
					}
					std::cout << ']';
					active.pop_back();
				}
				else {
					static_assert(sizeof(Obj) == 0, "Unhandled HeapObject type in print_value!");
				}
			}, get_heap_obj(v));
		}
		else {
			static_assert(sizeof(V) == 0, "Unhandled type in print_value!");
		}
		}, val);
}

bool Virtual_Machine::values_equal(const Value& left, const Value& right) const {
	return std::visit([&](auto&& l, auto&& r) -> bool {
		using L = std::decay_t<decltype(l)>;
		using R = std::decay_t<decltype(r)>;

		if constexpr (std::is_same_v<L, R>) {
			if constexpr (std::is_same_v<L, ObjectRef>) {
				const std::string* left_str_p = std::get_if<std::string>(&get_heap_obj(l));
				const std::string* right_str_p = std::get_if<std::string>(&get_heap_obj(r));
				if (left_str_p && right_str_p) {
					return *left_str_p == *right_str_p;
				}
				else if (!left_str_p && !right_str_p) return l == r;
				else return false;
			}
			else return l == r;
		}
		else if constexpr (std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) {
			return static_cast<double>(to_arith(l)) == to_arith(r);
		}
		else {
			return false;
		}
		}, left, right);
}

template<typename Container>
bool Virtual_Machine::try_container_method(const Container& cont, MethodID method, size_t receiver_idx, uint8_t argc) {
	if (method == MethodID::SIZE) {
		if (argc != 0) {
			throw std::runtime_error("Invalid argument count on size!");
		}
		stack[receiver_idx] = static_cast<int32_t>(cont.size());
		return true;
	}
	else if (method == MethodID::EMPTY) {
		if (argc != 0) {
			throw std::runtime_error("Invalid argument count on empty!");
		}
		stack[receiver_idx] = static_cast<int32_t>(cont.empty());
		return true;
	}
	else if (method == MethodID::FRONT) {
		if (argc != 0) {
			throw std::runtime_error("Invalid argument count on front!");
		}
		if (cont.empty()) {
			throw std::runtime_error("Container underflow on front!");
		}
		stack[receiver_idx] = cont.front();
		return true;
	}
	else if (method == MethodID::BACK) {
		if (argc != 0) {
			throw std::runtime_error("Invalid argument count on back!");
		}
		if (cont.empty()) {
			throw std::runtime_error("Container underflow on back!");
		}
		stack[receiver_idx] = cont.back();
		return true;
	}

	return false;
}

void Virtual_Machine::exec_method(uint16_t method_id, uint8_t argc) {
	if (stack.size() < static_cast<size_t>(argc) + 1) {
		throw std::runtime_error("Stack underflow on CALL_METHOD!");
	}

	size_t receiver_idx = stack.size() - 1 - argc;
	MethodID method = static_cast<MethodID>(method_id);

	if (ObjectRef* obj_r = std::get_if<ObjectRef>(&stack[receiver_idx])) {

		std::visit([&](auto&& obj) {
			using Obj = std::decay_t<decltype(obj)>;
			if constexpr (std::is_same_v<Obj, std::string>) {
				if (try_container_method(obj, method, receiver_idx, argc)) return;
				exec_string_method(obj, method, receiver_idx, argc);
			}
			else if constexpr (std::is_same_v<Obj, std::deque<Value>>) {
				if (try_container_method(obj, method, receiver_idx, argc)) return;
				exec_array_method(obj,method,receiver_idx,argc);
			}
			else {
				static_assert(sizeof(Obj) == 0, "Unhandled HeapObject type in exec_method!");
			}
			}, get_heap_obj(*obj_r));
	}
	else {
		throw std::runtime_error("Cannot call method on primitive type!");
	}
}

void Virtual_Machine::exec_array_method(std::deque<Value>& arr, MethodID method, size_t receiver_idx, uint8_t argc) {
	if (method == MethodID::PUSH_BACK) {
		if (argc != 1) {
			throw std::runtime_error("Invalid argument count on push_back!");
		}
		if (arr.size() >= MAX_ARRAY_SIZE) {
			throw std::runtime_error("Array size limit exceeded on push_back!");
		}
		arr.push_back(stack.back());
		stack.pop_back();
	}
	else if (method == MethodID::POP_BACK) {
		if (argc != 0) {
			throw std::runtime_error("Invalid argument count on pop_back!");
		}
		if (arr.empty()) {
			throw std::runtime_error("Array underflow on pop_back!");
		}
		stack[receiver_idx] = arr.back();
		arr.pop_back();
	}
	else if (method == MethodID::PUSH_FRONT) {
		if (argc != 1) {
			throw std::runtime_error("Invalid argument count on push_front!");
		}
		if (arr.size() >= MAX_ARRAY_SIZE) {
			throw std::runtime_error("Array size limit exceeded on push_front!");
		}
		arr.push_front(stack.back());
		stack.pop_back();
	}
	else if (method == MethodID::POP_FRONT) {
		if (argc != 0) {
			throw std::runtime_error("Invalid argument count on pop_front!");
		}
		if (arr.empty()) {
			throw std::runtime_error("Array underflow on pop_front!");
		}
		stack[receiver_idx] = arr.front();
		arr.pop_front();
	}
	else if (method == MethodID::INSERT) {
		if (argc != 2) {
			throw std::runtime_error("Invalid argument count on insert!");
		}
		if (arr.size() >= MAX_ARRAY_SIZE) {
			throw std::runtime_error("Array size limit exceeded on insert!");
		}

		const int32_t* index_ptr = std::get_if<int32_t>(&stack[receiver_idx + 1]);
		if (!index_ptr) {
			throw std::runtime_error("Index must be an integer on insert!");
		}
		int32_t idx = *index_ptr;
		if (idx < 0 || static_cast<size_t>(idx) > arr.size()) {
			throw std::runtime_error("Array index out of bounds on insert!");
		}

		arr.insert(arr.begin() + idx, stack.back());
		stack.pop_back();
		stack.pop_back();
	}
	else if (method == MethodID::ERASE) {
		if (argc != 1) {
			throw std::runtime_error("Invalid argument count on erase!");
		}
		if (arr.empty()) {
			throw std::runtime_error("Array underflow on erase!");
		}

		const int32_t* index_ptr = std::get_if<int32_t>(&stack.back());
		if (!index_ptr) {
			throw std::runtime_error("Index must be an integer on erase!");
		}
		int32_t idx = *index_ptr;
		if (idx < 0 || static_cast<size_t>(idx) >= arr.size()) {
			throw std::runtime_error("Array index out of bounds on erase!");
		}

		stack[receiver_idx] = arr[idx];
		arr.erase(arr.begin() + idx);
		stack.pop_back();
	}
	else if (method == MethodID::CLEAR) {
		if (argc != 0) {
			throw std::runtime_error("Invalid argument count on clear!");
		}
		arr.clear();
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

		arr.resize(size, Value{ 0 });
		stack.pop_back();
	}
	else if (method == MethodID::FIND) {
		if (argc != 1) {
			throw std::runtime_error("Invalid argument count on find!");
		}

		Value target = stack.back();
		auto it = std::find_if(arr.begin(), arr.end(), [&](const Value& val) -> bool {
			return values_equal(val, target);
			});
		stack.pop_back();
		int32_t find_idx = it == arr.end() ? -1 : static_cast<int32_t>(it - arr.begin());
		stack[receiver_idx] = find_idx;
	}
	else {
		throw std::runtime_error("Unsupported method for array!");
	}
}

void Virtual_Machine::exec_string_method(const std::string& str, MethodID method, size_t receiver_idx, uint8_t argc) {
	if (method == MethodID::FIND) {
		if (argc != 1) {
			throw std::runtime_error("Invalid argument count on find!");
		}

		Value arg = stack.back();
		stack.pop_back();

		size_t idx = std::visit([&](auto&& v) -> size_t {
			using V = std::decay_t<decltype(v)>;
			if constexpr (std::is_same_v<V, char>) {
				return str.find(v);
			}
			else if constexpr (std::is_same_v<V, ObjectRef>) {
				return std::visit([&](auto&& obj) -> size_t {
					using Obj = std::decay_t<decltype(obj)>;
					if constexpr (std::is_same_v<Obj, std::string>) {
						return str.find(obj);
					}
					else {
						throw std::runtime_error("Invalid argument on find!");
					}
					}, get_heap_obj(v));
			}
			else {
				throw std::runtime_error("Invalid argument on find!");
			}
		},arg);

		if (idx != std::string::npos && idx >= MAX_STRING_SIZE) {
			throw std::runtime_error("Index out of bounds on find!");
		}
		stack[receiver_idx] = (idx == std::string::npos ? -1 : static_cast<int32_t>(idx));
	}
	else {
		throw std::runtime_error("Unsupported method for string!");
	}
}

ObjectRef Virtual_Machine::alloc_string(std::string str) {
	//Check due to input_str
	if (str.size() > MAX_STRING_SIZE) {
		throw std::runtime_error("String operand exceeds maximum allowed length!");
	}
	size_t id = heap.size();
	if (id >= MAX_HEAP_SIZE) {
		throw std::runtime_error("Heap overflow!");
	}
	heap.emplace_back(std::move(str));
	return ObjectRef{ id };
}

ObjectRef  Virtual_Machine::alloc_array(std::deque<Value> arr) {
	size_t id = heap.size();
	if (id >= MAX_HEAP_SIZE) {
		throw std::runtime_error("Heap overflow!");
	}
	heap.emplace_back(std::move(arr));
	return ObjectRef{ id };
}

HeapObject& Virtual_Machine::get_heap_obj(ObjectRef ref) {
	return const_cast<HeapObject&>(static_cast<const Virtual_Machine&>(*this).get_heap_obj(ref));
}

const HeapObject& Virtual_Machine::get_heap_obj(ObjectRef ref) const {
	if (ref.id >= heap.size()) {
		throw std::runtime_error("Invalid object reference!");
	}
	return heap[ref.id];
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
			stack.emplace_back(arg);
			break;
		}
		case OpCode::PUSH_DOUBLE:
		{
			if (ip + 8 > bytecode.size()) {
				throw std::runtime_error("Unexpected end of bytecode while reading operand!");
			}

			double arg = read_double();
			stack.emplace_back(arg);
			break;
		}
		case OpCode::PUSH_CHAR:
		{
			if (ip + 1 > bytecode.size()) {
				throw std::runtime_error("Unexpected end of bytecode while reading operand!");
			}

			char arg = read_char();
			stack.emplace_back(arg);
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
			if (static_cast<size_t>(len) > MAX_STRING_SIZE) {
				throw std::runtime_error("String operand exceeds maximum allowed length!");
			}

			std::string str(reinterpret_cast<const char*>(bytecode.data() + ip), static_cast<size_t>(len));
			ip += static_cast<size_t>(len);
			stack.emplace_back(alloc_string(std::move(str)));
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
		case OpCode::DUP2:
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow!");
			}

			stack.push_back(stack[stack.size() - 2]);
			stack.push_back(stack[stack.size() - 2]);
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
				else if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, ObjectRef>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(r)))) {
						throw std::runtime_error("Invalid operand types on ADD!");
					}
					stack.emplace_back(alloc_string(std::to_string(l) + *str_p));
				}
				else if constexpr (std::is_same_v<L, ObjectRef> && std::is_same_v<R, int32_t>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(l)))) {
						throw std::runtime_error("Invalid operand types on ADD!");
					}
					stack.emplace_back(alloc_string(*str_p + std::to_string(r)));
				}
				else if constexpr (std::is_same_v<L, ObjectRef> && std::is_same_v<R, double>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(l)))) {
						throw std::runtime_error("Invalid operand types on ADD!");
					}
					std::ostringstream oss;
					oss << *str_p << r;
					stack.emplace_back(alloc_string(std::move(oss).str()));
				}
				else if constexpr (std::is_same_v<L, double> && std::is_same_v<R, ObjectRef>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(r)))) {
						throw std::runtime_error("Invalid operand types on ADD!");
					}
					std::ostringstream oss;
					oss << l << *str_p;
					stack.emplace_back(alloc_string(std::move(oss).str()));
				}
				else if constexpr (std::is_same_v<L, ObjectRef> && std::is_same_v<R, char>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(l)))) {
						throw std::runtime_error("Invalid operand types on ADD!");
					}
					stack.emplace_back(alloc_string(*str_p + r));
				}
				else if constexpr (std::is_same_v<L, char> && std::is_same_v<R, ObjectRef>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(r)))) {
						throw std::runtime_error("Invalid operand types on ADD!");
					}
					stack.emplace_back(alloc_string(l + *str_p));
				}
				else if constexpr (std::is_same_v<L, ObjectRef> && std::is_same_v<R, ObjectRef>) {
					const std::string* left_str_p = nullptr;
					const std::string* right_str_p = nullptr;
					if (!(left_str_p = std::get_if<std::string>(&get_heap_obj(l))) ||
						!(right_str_p = std::get_if<std::string>(&get_heap_obj(r)))) {
						throw std::runtime_error("Invalid operand types on ADD!");
					}

					if (left_str_p->size() > MAX_STRING_SIZE ||
						right_str_p->size() > MAX_STRING_SIZE - left_str_p->size()) {
						throw std::runtime_error("String operand exceeds maximum allowed length!");
					}
					stack.emplace_back(alloc_string(*left_str_p + *right_str_p));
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
					stack.emplace_back(static_cast<int32_t>(sub));
				}
				else if constexpr (std::is_same_v<L, char> && std::is_same_v<R, char>) {
					stack.emplace_back(to_arith(l) - to_arith(r));
				}
				else if constexpr (std::is_same_v<L, char> && std::is_same_v<R, int32_t>)
				{
					int64_t sub = to_arith(l) - static_cast<int64_t>(r);
					if (sub > 255 || sub < 0) {
						throw std::runtime_error("Overflow on SUB!");
					}
					stack.emplace_back(static_cast<char>(sub));
				}
				else if constexpr (std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) {
					double res = static_cast<double>(to_arith(l)) - to_arith(r);
					if (!std::isfinite(res)) {
						throw std::runtime_error("Floating-point overflow on SUB!");
					}
					stack.emplace_back(res);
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
					stack.emplace_back(static_cast<int32_t>(mul));
				}
				else if constexpr (std::is_same_v<L, char> && std::is_same_v<R, int32_t>) {
					if (r < 0) {
						throw std::runtime_error("Invalid operand on MUL!");
					}
					if (static_cast<size_t>(r) > MAX_STRING_SIZE) {
						throw std::runtime_error("Resulting string is too large on MUL!");
					}
					stack.emplace_back(alloc_string(std::string(r, l)));
				}
				else if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, char>) {
					if (l < 0) {
						throw std::runtime_error("Invalid operand on MUL!");
					}
					if (static_cast<size_t>(l) > MAX_STRING_SIZE) {
						throw std::runtime_error("Resulting string is too large on MUL!");
					}
					stack.emplace_back(alloc_string(std::string(l, r)));
				}
				else if constexpr (std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) {
					double res = static_cast<double>(to_arith(l)) * to_arith(r);
					if (!std::isfinite(res)) {
						throw std::runtime_error("Floating-point overflow on MUL!");
					}
					stack.emplace_back(res);
				}
				else if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, ObjectRef>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(r)))) {
						throw std::runtime_error("Invalid operand types on MUL!");
					}
					if (l < 0) {
						throw std::runtime_error("Invalid operand on MUL!");
					}
					if (l > 10000 || static_cast<uint64_t>(l) * str_p->size() > MAX_STRING_SIZE) {
						throw std::runtime_error("Resulting string is too large on MUL!");
					}

					if (l == 0) {
						stack.emplace_back(alloc_string({}));
						return;
					}
					else if (l == 1) {
						stack.emplace_back(alloc_string(*str_p));
						return;
					}

					std::string new_str;
					new_str.reserve(static_cast<size_t>(l)* str_p->size());

					for (int32_t i = 0; i < l; i++) new_str += *str_p;
					stack.emplace_back(alloc_string(std::move(new_str)));
				}
				else if constexpr (std::is_same_v<L, ObjectRef> && std::is_same_v<R, int32_t>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(l)))) {
						throw std::runtime_error("Invalid operand types on MUL!");
					}
					if (r < 0) {
						throw std::runtime_error("Invalid operand on MUL!");
					}
					if (r > 10000 || static_cast<uint64_t>(r) * str_p->size() > MAX_STRING_SIZE) {
						throw std::runtime_error("Resulting string is too large on MUL!");
					}

					if (r == 0) {
						stack.emplace_back(alloc_string({}));
						return;
					}
					else if (r == 1) {
						stack.emplace_back(alloc_string(*str_p));
						return;
					}

					std::string new_str;
					new_str.reserve(static_cast<size_t>(r) * str_p->size());

					for (int32_t i = 0; i < r; i++) new_str += *str_p;
					stack.emplace_back(alloc_string(std::move(new_str)));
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

					stack.emplace_back(l / r);
				}
				else if constexpr (std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) {
					if (to_arith(r) == 0) {
						throw std::runtime_error("Division by zero!");
					}

					double res = static_cast<double>(to_arith(l)) / to_arith(r);
					if (!std::isfinite(res)) {
						throw std::runtime_error("Floating-point overflow on DIV!");
					}
					stack.emplace_back(res);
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

			stack.emplace_back(left % right);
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

			stack.emplace_back(left & right);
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

			stack.emplace_back(left | right);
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

			stack.emplace_back(left ^ right);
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

			stack.emplace_back(static_cast<int32_t>(static_cast<uint32_t>(left) << right));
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

			stack.emplace_back(left >> right);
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

			bool res = std::visit([&](auto&& l, auto&& r) -> bool {
				using L = std::decay_t<decltype(l)>;
				using R = std::decay_t<decltype(r)>;

				auto comp = [&](const auto& lhs, const auto& rhs) -> bool {
					if (code == OpCode::LT) return lhs < rhs;
					if (code == OpCode::LE) return lhs <= rhs;
					if (code == OpCode::GT) return lhs > rhs;
					return lhs >= rhs;
					};

				if constexpr (std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) {
					return comp(to_arith(l), to_arith(r));
				}
				else if constexpr(std::is_same_v<L, ObjectRef> && std::is_same_v<R, ObjectRef>) {
					const std::string* left_str_p = std::get_if<std::string>(&get_heap_obj(l));
					const std::string* right_str_p = std::get_if<std::string>(&get_heap_obj(r));
					if (left_str_p && right_str_p) {
						if (left_str_p == right_str_p) return (code == OpCode::LE || code == OpCode::GE);
						else return comp(*left_str_p, *right_str_p);
					}
					else {
						throw std::runtime_error("Invalid operand types on comparison!");
					}
				}
				else {
					throw std::runtime_error("Invalid operand types on comparison!");
				}

				}, left, right);

			stack.emplace_back(static_cast<int32_t>(res));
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

			bool res = values_equal(left, right);
			if (code == OpCode::NE) res = !res;
			stack.emplace_back(static_cast<int32_t>(res));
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
			stack.emplace_back(static_cast<int32_t>(res));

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

			if (code == OpCode::INPUT) stack.push_back(input_num(val));
			else if (code == OpCode::INPUT_CHAR) stack.emplace_back(input_char(val));
			else stack.emplace_back(alloc_string(input_str(val)));
			break;
		}
		case OpCode::TO_INT:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on CAST_TO_INT!");
			}

			Value val = stack.back();
			stack.pop_back();

			std::visit([&](auto&& v) {
				using V = std::decay_t<decltype(v)>;

				if constexpr (std::is_same_v<V, int32_t>) {
					stack.push_back(val);
				}
				else if constexpr (std::is_same_v<V, double>) {
					if (!std::isfinite(v)) {
						throw std::runtime_error("Floating-point overflow on CAST_TO_INT!");
					}
					if (v >= static_cast<int64_t>(INT32_MAX) + 1 ||
						v <= static_cast<int64_t>(INT32_MIN) - 1) {
						throw std::runtime_error("Overflow on CAST_TO_INT!");
					}
					stack.emplace_back(static_cast<int32_t>(v));
				}
				else if constexpr (std::is_same_v<V, char>) {
					stack.emplace_back(to_arith(v));
				}
				else if constexpr (std::is_same_v<V, ObjectRef>) {
					if (const std::string* str_p = std::get_if<std::string>(&get_heap_obj(v))) {
						int32_t i_num = 0;
						size_t index = 0;
						size_t end = str_p->size();
						while (end > 0 && std::isspace(static_cast<unsigned char>((*str_p)[end - 1]))) end--;
						try {
							i_num = std::stoi(*str_p, &index);
						}
						catch (const std::exception&) {
							throw std::runtime_error("Invalid operand on CAST_TO_INT!");
						}
						if (index != end) {
							throw std::runtime_error("Invalid operand on CAST_TO_INT!");
						}

						stack.emplace_back(i_num);
					}
					else {
						throw std::runtime_error("Invalid operand type on CAST_TO_INT!");
					}
				}
				else {
					throw std::runtime_error("Invalid operand type on CAST_TO_INT!");
				}
				},val);

			break;
		}
		case OpCode::TO_DOUBLE:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on CAST_TO_DOUBLE!");
			}

			Value val = stack.back();
			stack.pop_back();

			std::visit([&](auto&& v) {
				using V = std::decay_t<decltype(v)>;

				if constexpr (std::is_same_v<V, int32_t>) {
					stack.emplace_back(static_cast<double>(v));
				}
				else if constexpr (std::is_same_v<V, double>) {
					stack.push_back(val);
				}
				else if constexpr (std::is_same_v<V, char>) {
					stack.emplace_back(static_cast<double>(to_arith(v)));
				}
				else if constexpr (std::is_same_v<V, ObjectRef>) {
					if (const std::string* str_p = std::get_if<std::string>(&get_heap_obj(v))) {
						double d_num = 0.0;
						size_t index = 0;
						size_t end = str_p->size();
						while (end > 0 && std::isspace(static_cast<unsigned char>((*str_p)[end - 1]))) end--;
						try {
							d_num = std::stod(*str_p, &index);
						}
						catch (const std::exception&) {
							throw std::runtime_error("Invalid operand on CAST_TO_DOUBLE!");
						}
						if (index != end) {
							throw std::runtime_error("Invalid operand on CAST_TO_DOUBLE!");
						}
						if (!std::isfinite(d_num)) {
							throw std::runtime_error("Floating-point overflow on CAST_TO_DOUBLE!");
						}

						stack.emplace_back(d_num);
					}
					else {
						throw std::runtime_error("Invalid operand type on CAST_TO_DOUBLE!");
					}
				}
				else {
					throw std::runtime_error("Invalid operand type on CAST_TO_DOUBLE!");
				}
				}, val);

			break;
		}
		case OpCode::TO_CHAR:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on CAST_TO_CHAR!");
			}

			Value val = stack.back();
			stack.pop_back();

			std::visit([&](auto&& v) {
				using V = std::decay_t<decltype(v)>;

				if constexpr (std::is_same_v<V, int32_t>) {
					if (v >= 256 || v < 0) {
						throw std::runtime_error("Overflow on CAST_TO_CHAR!");
					}
					stack.emplace_back(static_cast<char>(static_cast<unsigned char>(v)));
				}
				else if constexpr (std::is_same_v<V, double>) {
					if (!std::isfinite(v)) {
						throw std::runtime_error("Floating-point overflow on CAST_TO_CHAR!");
					}
					if (v >= 256 || v < 0) {
						throw std::runtime_error("Overflow on CAST_TO_CHAR!");
					}
					stack.emplace_back(static_cast<char>(static_cast<unsigned char>(v)));
				}
				else if constexpr (std::is_same_v<V, char>) {
					stack.push_back(val);
				}
				else if constexpr (std::is_same_v<V, ObjectRef>) {
					const std::string* str_p = std::get_if<std::string>(&get_heap_obj(v));
					if (!str_p || str_p->size() != 1) {
						throw std::runtime_error("Invalid operand on CAST_TO_CHAR!");
					}
					stack.emplace_back((*str_p)[0]);
				}
				else {
					throw std::runtime_error("Invalid operand type on CAST_TO_CHAR!");
				}
				}, val);
		
			break;
		}
		case OpCode::TO_STR:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on CAST_TO_STR!");
			}

			Value val = stack.back();
			stack.pop_back();

			std::visit([&](auto&& v) {
				using V = std::decay_t<decltype(v)>;

				if constexpr (std::is_same_v<V, int32_t>) {
					stack.emplace_back(alloc_string(std::to_string(v)));
				}
				else if constexpr (std::is_same_v<V, double>) {
					std::ostringstream os;
					os << v;
					stack.emplace_back(alloc_string(std::move(os).str()));
				}
				else if constexpr (std::is_same_v<V, char>) {
					stack.emplace_back(alloc_string(std::string(1,v)));
				}
				else if constexpr (std::is_same_v<V, ObjectRef>) {
					if (const std::string* str_p = std::get_if<std::string>(&get_heap_obj(v))) {
						stack.push_back(alloc_string(*str_p));
					}
					else {
						throw std::runtime_error("Invalid operand type on CAST_TO_STR!");
					}
				}
				else {
					throw std::runtime_error("Invalid operand type on CAST_TO_STR!");
				}
				}, val);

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

			if (const ObjectRef* obj = std::get_if<ObjectRef>(&stack.back())) {
				int32_t size = std::visit([&](auto&& v) -> int32_t {
					using Obj = std::decay_t<decltype(v)>;

					if constexpr (std::is_same_v<Obj, std::string>) {
						if (v.size() > MAX_STRING_SIZE) {
							throw std::runtime_error("Overflow on LEN!");
						}
						return static_cast<int32_t>(v.size());
					}
					else if constexpr (std::is_same_v<Obj, std::deque<Value>>) {
						if (v.size() > MAX_ARRAY_SIZE) {
							throw std::runtime_error("Overflow on LEN!");
						}
						return static_cast<int32_t>(v.size());
					}
					else {
						return 1;
					}
					}, get_heap_obj(*obj));

				stack.back() = size;
			}
			else {
				stack.back() = int32_t{ 1 };
			}

			break;
		}
		case OpCode::COPY:
		{
			if (stack.empty()) {
				throw std::runtime_error("Stack underflow on COPY!");
			}
			if (const ObjectRef* obj = std::get_if<ObjectRef>(&stack.back())) {
				const HeapObject& heap_obj = get_heap_obj(*obj);
				if (const std::deque<Value>* arr_p = std::get_if<std::deque<Value>>(&heap_obj)) {
					stack.back() = alloc_array(*arr_p);
				}
				else if (const std::string* str_p = std::get_if<std::string>(&heap_obj)) {
					stack.back() = alloc_string(*str_p);
				}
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

			val = stack.back();
			stack.pop_back();
			break;
		}
		case OpCode::GET_INDEX:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Stack underflow on GET_INDEX!");
			}

			int32_t index = pop_int("Invalid variable type on GET_INDEX!");
			Value container = stack.back();
			stack.pop_back();

			if (const ObjectRef* obj_ref = std::get_if<ObjectRef>(&container)) {
				std::visit([&](auto&& v) {
					using Obj = std::decay_t<decltype(v)>;

					if constexpr (std::is_same_v<Obj, std::string> ||
						std::is_same_v<Obj, std::deque<Value>>) {
						size_t size = v.size();
						if (index < 0 || static_cast<size_t>(index) >= size) {
							throw std::runtime_error("Index out of bounds on GET_INDEX!");
						}
						stack.emplace_back(v[static_cast<size_t>(index)]);
					}
					else {
						throw std::runtime_error("Invalid variable type on GET_INDEX!");
					}
					}, get_heap_obj(*obj_ref));
			}
			else throw std::runtime_error("Invalid variable type on GET_INDEX!");

			break;
		}
		case OpCode::SET_INDEX:
		{
			if (stack.size() < 3) {
				throw std::runtime_error("Stack underflow on SET_INDEX!");
			}

			Value val = stack.back();
			stack.pop_back();
			int32_t index = pop_int("Invalid variable type on SET_INDEX!");
			Value& container = stack.back();
			if (const ObjectRef* obj_ref = std::get_if<ObjectRef>(&container)) {
				std::visit([&](auto&& v){
					using Obj = std::decay_t<decltype(v)>;

					if constexpr (std::is_same_v<Obj, std::string>) {
						size_t size = v.size();
						if (index < 0 || static_cast<size_t>(index) >= size) {
							throw std::runtime_error("String index out of bounds on SET_INDEX!");
						}

						if (const char* char_ptr = std::get_if<char>(&val)) {
							v[static_cast<size_t>(index)] = *char_ptr;
						}
						else {
							throw std::runtime_error("Invalid variable type on string[]!");
						}
					}
					else if constexpr (std::is_same_v<Obj, std::deque<Value>>) {
						size_t size = v.size();
						if (index < 0 || static_cast<size_t>(index) >= size) {
							throw std::runtime_error("Array index out of bounds on SET_INDEX!");
						}
						v[static_cast<size_t>(index)] = val;
					}
					else {
						throw std::runtime_error("Invalid variable type on SET_INDEX!");
					}
					}, get_heap_obj(*obj_ref));
			}
			else throw std::runtime_error("Invalid variable type on SET_INDEX!");

			container = val;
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

			ObjectRef obj_ref = alloc_array({});
			std::deque<Value>& arr = std::get<std::deque<Value>>(get_heap_obj(obj_ref));
			for (size_t i = 0; i < static_cast<size_t>(size); i++) {
				arr.push_front(stack.back());
				stack.pop_back();
			}
			stack.emplace_back(obj_ref);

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