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
#include <unordered_map>
#include <set>

namespace {
	template <typename T>
	auto to_arith(T v) {
		if constexpr (std::is_same_v<T, char>) {
			return static_cast<int32_t>(static_cast<unsigned char>(v));
		}
		else {
			return v;
		}
	}
}

Virtual_Machine::Virtual_Machine(std::vector<uint8_t> bc, const std::vector<std::string>& fieldNames, const std::vector<TypeInfo>& typeInfos)
	: bytecode(std::move(bc)), variables(1024, Value{ 0 }), fieldNames(fieldNames), typeInfos(typeInfos) {}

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
		throw std::runtime_error("Floating-point overflow while reading a number constant.");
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
			throw std::runtime_error("Unexpected end of input while reading a number.");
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
			throw std::runtime_error("Unexpected end of input while reading a character.");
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
		throw std::runtime_error("Unexpected end of input while reading a string.");
	}
	return str;
}

Value& Virtual_Machine::get_var_slot(int32_t adr, bool is_local) {
	if (is_local) {
		if (adr < 0 || static_cast<size_t>(fp + adr) >= locals_stack.size()) {
			throw std::runtime_error("Internal error: local variable slot is out of bounds.");
		}
		return locals_stack[fp + static_cast<size_t>(adr)];
	}
	else {
		if (adr < 0 || static_cast<size_t>(adr) >= variables.size()) {
			throw std::runtime_error("Internal error: global variable slot is out of bounds.");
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
				}, get_heap_obj(v));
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

void Virtual_Machine::print_value_impl(const Value& val, std::vector<size_t>& active) const {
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
						throw std::runtime_error("Maximum nesting depth (100) exceeded while printing an array.");
					}
					active.push_back(v.id);
					size_t s = obj.size();
					std::cout << '[';
					for (size_t i = 0; i < s; i++) {
						print_value_impl(obj[i], active);
						if (i + 1 != s) std::cout << ", ";
					}
					std::cout << ']';
					active.pop_back();
				}
				else if constexpr (std::is_same_v<Obj, Instance>) {
					if (std::find(active.begin(), active.end(), v.id) != active.end()) {
						std::cout << "{...}";
						return;
					}
					if (active.size() >= 100) {
						throw std::runtime_error("Maximum nesting depth (100) exceeded while printing a struct.");
					}
					if (static_cast<size_t>(obj.type_id) >= typeInfos.size()) {
						throw std::runtime_error("Internal error: invalid struct type ID while printing.");
					}

					active.push_back(v.id);
					size_t s = obj.fields.size();

					if (s != typeInfos[obj.type_id].names.size()) throw std::runtime_error("Internal error: struct field count does not match its type definition while printing.");
					std::cout << typeInfos[obj.type_id].name << '{';
					for (size_t i = 0; i < s; i++) {
						std::cout << typeInfos[obj.type_id].names[i] << ": ";
						print_value_impl(obj.fields[i], active);
						if (i + 1 != s) std::cout << "; ";
					}
					std::cout << '}';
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
	struct EqualTask {
		size_t left_id;
		size_t right_id;
		size_t count;
		bool is_struct;
	};

	std::set<std::pair<size_t, size_t>> memo;
	std::vector<EqualTask> worklist;

	auto comp_or_enqueue = [&](const Value& left_val, const Value& right_val) -> bool {
		return std::visit([&](auto&& l, auto&& r) -> bool {
			using L = std::decay_t<decltype(l)>;
			using R = std::decay_t<decltype(r)>;

			if constexpr (std::is_same_v<L, R>) {
				if constexpr (std::is_same_v<L, ObjectRef>) {
					if (l.id == r.id) return true;
					std::pair<size_t, size_t> key = std::minmax(l.id, r.id);
					if (auto it = memo.find(key); it != memo.end()) {
						return true;
					}
					return std::visit([&](auto&& l_obj, auto&& r_obj) -> bool {
						using L_Obj = std::decay_t<decltype(l_obj)>;
						using R_Obj = std::decay_t<decltype(r_obj)>;
						if constexpr (std::is_same_v<std::string, L_Obj> &&
							std::is_same_v<std::string, R_Obj>) {
							return l_obj == r_obj;
						}
						else if constexpr (std::is_same_v<std::deque<Value>, L_Obj> &&
							std::is_same_v<std::deque<Value>, R_Obj>) {
							if (l_obj.size() != r_obj.size()) {
								return false;
							}
							if (l_obj.empty()) {
								return true;
							}
							memo.insert(key);
							worklist.emplace_back(l.id, r.id,l_obj.size(),false);
							return true;
						}
						else if constexpr (std::is_same_v<Instance, L_Obj> &&
							std::is_same_v<Instance, R_Obj>) {
							if (l_obj.type_id != r_obj.type_id) {
								return false;
							}
							if (static_cast<size_t>(l_obj.type_id) >= typeInfos.size()) {
								throw std::runtime_error("Internal error: invalid struct type ID while comparing.");
							}
							if (l_obj.fields.size() != r_obj.fields.size()) {
								throw std::runtime_error("Internal error: struct field count mismatch while comparing.");
							}
							if (l_obj.fields.empty()) {
								return true;
							}
							memo.insert(key);
							worklist.emplace_back(l.id, r.id,l_obj.fields.size(),true);
							return true;
						}
						else {
							if constexpr (std::is_same_v<L_Obj, R_Obj>) {
								static_assert(sizeof(L_Obj) == 0, "Unhandled HeapObject type in values_equal!");
							}
							return false;
						}
						},
						get_heap_obj(l), get_heap_obj(r)
					);
				}
				else return l == r;
			}
			else if constexpr (std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) {
				return static_cast<double>(to_arith(l)) == to_arith(r);
			}
			else {
				return false;
			}
			}, left_val, right_val);
		};

	if(!comp_or_enqueue(left,right)) return false;

	while (!worklist.empty()) {
		EqualTask task = worklist.back();
		worklist.pop_back();

		for (size_t i = 0; i < task.count; i++) {
			Value left_elem{0}, right_elem{0};
			if (task.is_struct) {
				left_elem = std::get<Instance>(get_heap_obj(ObjectRef{ task.left_id })).fields[i];
				right_elem = std::get<Instance>(get_heap_obj(ObjectRef{ task.right_id })).fields[i];
			}
			else {
				left_elem = std::get<std::deque<Value>>(get_heap_obj(ObjectRef{ task.left_id }))[i];
				right_elem = std::get<std::deque<Value>>(get_heap_obj(ObjectRef{ task.right_id }))[i];
			}

			if (!comp_or_enqueue(left_elem, right_elem)) return false;
		}
	}

	return true;
}

template<typename Container>
bool Virtual_Machine::try_container_method(const Container& cont, MethodID method, size_t receiver_idx, uint8_t argc) {
	if (method == MethodID::SIZE) {
		if (argc != 0) {
			throw std::runtime_error("Method 'size()' takes no arguments.");
		}
		stack[receiver_idx] = static_cast<int32_t>(cont.size());
		return true;
	}
	else if (method == MethodID::EMPTY) {
		if (argc != 0) {
			throw std::runtime_error("Method 'empty()' takes no arguments.");
		}
		stack[receiver_idx] = static_cast<int32_t>(cont.empty());
		return true;
	}
	else if (method == MethodID::FRONT) {
		if (argc != 0) {
			throw std::runtime_error("Method 'front()' takes no arguments.");
		}
		if (cont.empty()) {
			throw std::runtime_error("Cannot call 'front()' on an empty container.");
		}
		stack[receiver_idx] = cont.front();
		return true;
	}
	else if (method == MethodID::BACK) {
		if (argc != 0) {
			throw std::runtime_error("Method 'back()' takes no arguments.");
		}
		if (cont.empty()) {
			throw std::runtime_error("Cannot call 'back()' on an empty container.");
		}
		stack[receiver_idx] = cont.back();
		return true;
	}

	return false;
}

void Virtual_Machine::exec_method(uint16_t method_id, uint8_t argc) {
	if (stack.size() < static_cast<size_t>(argc) + 1) {
		throw std::runtime_error("Internal error: stack underflow while calling a method.");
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
				exec_array_method(obj, method, receiver_idx, argc);
			}
			else if constexpr (std::is_same_v<Obj, Instance>) {
				if (static_cast<size_t>(obj.type_id) >= typeInfos.size()) {
					throw std::runtime_error("Internal error: invalid type ID while calling a method.");
				}
				if (typeInfos[obj.type_id].kind == TypeKind::Struct) {
					throw std::runtime_error("Cannot call a method on a struct instance.");
				}
				else throw std::runtime_error("Class methods are not implemented yet.");
			}
			else {
				static_assert(sizeof(Obj) == 0, "Unhandled HeapObject type in exec_method!");
			}
			}, get_heap_obj(*obj_r));
	}
	else {
		throw std::runtime_error("Cannot call a method on a primitive value (methods are only supported for arrays and strings).");
	}
}

void Virtual_Machine::exec_array_method(std::deque<Value>& arr, MethodID method, size_t receiver_idx, uint8_t argc) {
	if (method == MethodID::PUSH_BACK) {
		if (argc != 1) {
			throw std::runtime_error("Array method 'push_back(value)' expects exactly 1 argument.");
		}
		if (arr.size() >= MAX_ARRAY_SIZE) {
			throw std::runtime_error("Array size limit exceeded in 'push_back()'.");
		}
		arr.push_back(stack.back());
		stack.pop_back();
	}
	else if (method == MethodID::POP_BACK) {
		if (argc != 0) {
			throw std::runtime_error("Array method 'pop_back()' takes no arguments.");
		}
		if (arr.empty()) {
			throw std::runtime_error("Cannot call 'pop_back()' on an empty array.");
		}
		stack[receiver_idx] = arr.back();
		arr.pop_back();
	}
	else if (method == MethodID::PUSH_FRONT) {
		if (argc != 1) {
			throw std::runtime_error("Array method 'push_front(value)' expects exactly 1 argument.");
		}
		if (arr.size() >= MAX_ARRAY_SIZE) {
			throw std::runtime_error("Array size limit exceeded in 'push_front()'.");
		}
		arr.push_front(stack.back());
		stack.pop_back();
	}
	else if (method == MethodID::POP_FRONT) {
		if (argc != 0) {
			throw std::runtime_error("Array method 'pop_front()' takes no arguments.");
		}
		if (arr.empty()) {
			throw std::runtime_error("Cannot call 'pop_front()' on an empty array.");
		}
		stack[receiver_idx] = arr.front();
		arr.pop_front();
	}
	else if (method == MethodID::INSERT) {
		if (argc != 2) {
			throw std::runtime_error("Array method 'insert(index, value)' expects exactly 2 arguments.");
		}
		if (arr.size() >= MAX_ARRAY_SIZE) {
			throw std::runtime_error("Array size limit exceeded in 'insert()'.");
		}

		const int32_t* index_ptr = std::get_if<int32_t>(&stack[receiver_idx + 1]);
		if (!index_ptr) {
			throw std::runtime_error("Array method 'insert(index, value)' requires an integer index.");
		}
		int32_t idx = *index_ptr;
		if (idx < 0 || static_cast<size_t>(idx) > arr.size()) {
			throw std::runtime_error("Array index is out of bounds in 'insert()'.");
		}

		arr.insert(arr.begin() + idx, stack.back());
		stack.pop_back();
		stack.pop_back();
	}
	else if (method == MethodID::ERASE) {
		if (argc != 1) {
			throw std::runtime_error("Array method 'erase(index)' expects exactly 1 argument.");
		}
		if (arr.empty()) {
			throw std::runtime_error("Cannot call 'erase()' on an empty array.");
		}

		const int32_t* index_ptr = std::get_if<int32_t>(&stack.back());
		if (!index_ptr) {
			throw std::runtime_error("Array method 'erase(index)' requires an integer index.");
		}
		int32_t idx = *index_ptr;
		if (idx < 0 || static_cast<size_t>(idx) >= arr.size()) {
			throw std::runtime_error("Array index is out of bounds in 'erase()'.");
		}

		stack[receiver_idx] = arr[idx];
		arr.erase(arr.begin() + idx);
		stack.pop_back();
	}
	else if (method == MethodID::CLEAR) {
		if (argc != 0) {
			throw std::runtime_error("Array method 'clear()' takes no arguments.");
		}
		arr.clear();
	}
	else if (method == MethodID::RESIZE) {
		if (argc != 1) {
			throw std::runtime_error("Array method 'resize(size)' expects exactly 1 argument.");
		}

		const int32_t* size_ptr = std::get_if<int32_t>(&stack.back());
		if (!size_ptr) {
			throw std::runtime_error("Array method 'resize(size)' requires an integer size.");
		}
		int32_t size = *size_ptr;
		if (size < 0 || static_cast<size_t>(size) > MAX_ARRAY_SIZE) {
			throw std::runtime_error("New size is out of bounds in 'resize()' (must be non-negative and within the array size limit).");
		}

		arr.resize(size, Value{ 0 });
		stack.pop_back();
	}
	else if (method == MethodID::FIND) {
		if (argc != 1) {
			throw std::runtime_error("Array method 'find(value)' expects exactly 1 argument.");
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
		throw std::runtime_error("This method is not supported for arrays.");
	}
}

void Virtual_Machine::exec_string_method(const std::string& str, MethodID method, size_t receiver_idx, uint8_t argc) {
	if (method == MethodID::FIND) {
		if (argc != 1) {
			throw std::runtime_error("String method 'find(substr)' expects exactly 1 argument.");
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
						throw std::runtime_error("String method 'find()' expects a char or string argument.");
					}
					}, get_heap_obj(v));
			}
			else {
				throw std::runtime_error("String method 'find()' expects a char or string argument.");
			}
			}, arg);

		if (idx != std::string::npos && idx >= MAX_STRING_SIZE) {
			throw std::runtime_error("Result index is out of bounds in string method 'find()'.");
		}
		stack[receiver_idx] = (idx == std::string::npos ? -1 : static_cast<int32_t>(idx));
	}
	else {
		throw std::runtime_error("This method is not supported for strings.");
	}
}

ObjectRef Virtual_Machine::alloc_string(std::string str) {
	//Check due to input_str
	if (str.size() > MAX_STRING_SIZE) {
		throw std::runtime_error("String exceeds maximum allowed length.");
	}
	size_t id = heap.size();
	if (id >= MAX_HEAP_SIZE) {
		throw std::runtime_error("Out of memory: heap object limit exceeded while creating a string.");
	}
	heap.emplace_back(std::move(str));
	return ObjectRef{ id };
}

ObjectRef Virtual_Machine::alloc_array(std::deque<Value> arr) {
	size_t id = heap.size();
	if (id >= MAX_HEAP_SIZE) {
		throw std::runtime_error("Out of memory: heap object limit exceeded while creating an array.");
	}
	heap.emplace_back(std::move(arr));
	return ObjectRef{ id };
}

ObjectRef Virtual_Machine::alloc_instance(uint16_t type_id) {
	if (static_cast<size_t>(type_id) >= typeInfos.size()) {
		throw std::runtime_error("Internal error: invalid struct type ID while creating an object.");
	}
	size_t id = heap.size();
	if (id >= MAX_HEAP_SIZE) {
		throw std::runtime_error("Out of memory: heap object limit exceeded while creating a struct instance.");
	}

	heap.emplace_back(Instance{ type_id,std::vector<Value>(typeInfos[type_id].names.size(),Value{ 0 }) });
	return ObjectRef{ id };
}

ObjectRef Virtual_Machine::deep_copy_object(ObjectRef root) {
	struct CopyTask {
		size_t old_id;
		size_t new_id;
		size_t count;
		bool is_struct;
	};

	std::unordered_map<size_t, ObjectRef> memo;
	std::vector<CopyTask> worklist;
	const size_t saved_heap_size = heap.size();

	auto get_or_enqueue = [&](size_t old_id) -> ObjectRef {
		if (auto it = memo.find(old_id); it != memo.end()) {
			return it->second;
		}

		enum class Kind { Array, String, Instance } kind{};
		std::string str_copy;
		size_t elem_count = 0;
		uint16_t type_id = 0;

		std::visit([&](auto&& obj) {
			using Obj = std::decay_t<decltype(obj)>;
			if constexpr (std::is_same_v<Obj, std::string>) {
				kind = Kind::String;
				str_copy = obj;
			}
			else if constexpr (std::is_same_v<Obj, std::deque<Value>>) {
				kind = Kind::Array;
				elem_count = obj.size();
			}
			else if constexpr (std::is_same_v<Obj, Instance>) {
				kind = Kind::Instance;
				type_id = obj.type_id;
				elem_count = obj.fields.size();
			}
			else {
				static_assert(sizeof(Obj) == 0, "Unhandled HeapObject type in deep_copy!");
			}
			}, get_heap_obj(ObjectRef{ old_id }));

		ObjectRef new_ref{};
		if (kind == Kind::String) {
			new_ref = alloc_string(std::move(str_copy));
			memo.emplace(old_id, new_ref);
			return new_ref;
		}

		if (kind == Kind::Array) {
			new_ref = alloc_array(std::deque<Value>(elem_count, Value{ 0 }));
			memo.emplace(old_id, new_ref);
			worklist.emplace_back(old_id, new_ref.id, elem_count, false);
		}
		else {
			if (static_cast<size_t>(type_id) >= typeInfos.size()) {
				throw std::runtime_error("Internal error: invalid struct type ID during deep_copy.");
			}
			if (elem_count != typeInfos[type_id].names.size()) {
				throw std::runtime_error("Internal error: struct field count mismatch during deep_copy.");
			}
			new_ref = alloc_instance(type_id);
			memo.emplace(old_id, new_ref);
			worklist.emplace_back(old_id, new_ref.id, elem_count, true);
		}

		return new_ref;
	};

	try {
		ObjectRef root_copy = get_or_enqueue(root.id);

		while (!worklist.empty()) {
			CopyTask task = worklist.back();
			worklist.pop_back();

			for (size_t i = 0; i < task.count; i++) {
				Value elem = task.is_struct ? std::get<Instance>(get_heap_obj(ObjectRef{ task.old_id })).fields[i]
					: std::get<std::deque<Value>>(get_heap_obj(ObjectRef{ task.old_id }))[i];


				if (const ObjectRef* child_ref = std::get_if<ObjectRef>(&elem)) {
					elem = get_or_enqueue(child_ref->id);
				}

				if (task.is_struct) {
					std::get<Instance>(get_heap_obj(ObjectRef{ task.new_id })).fields[i] = elem;
				}
				else {
					std::get<std::deque<Value>>(get_heap_obj(ObjectRef{ task.new_id }))[i] = elem;
				}
			}
		}

		return root_copy;
	}
	catch (...) {
		while (heap.size() > saved_heap_size) {
			heap.pop_back();
		}
		throw;
	}
}

size_t Virtual_Machine::resolve_field_slot(const Instance& ins, int32_t field_id) const {
	if (field_id < 0 || field_id > static_cast<int32_t>(UINT16_MAX) || static_cast<size_t>(field_id) >= fieldNames.size()) {
		throw std::runtime_error("Internal error: invalid field ID while accessing a struct field.");
	}
	if (static_cast<size_t>(ins.type_id) >= typeInfos.size()) {
		throw std::runtime_error("Internal error: invalid type ID while accessing a struct field.");
	}
	auto field_it = typeInfos[ins.type_id].name_to_slots.find(static_cast<uint16_t>(field_id));
	if (field_it == typeInfos[ins.type_id].name_to_slots.end()) {
		throw std::runtime_error("Type " + typeInfos[ins.type_id].name + " does not have field " + fieldNames[field_id]);
	}
	if (static_cast<size_t>(field_it->second) >= ins.fields.size()) {
		throw std::runtime_error("Internal error: struct field slot is out of bounds.");
	}

	return static_cast<size_t>(field_it->second);
}

HeapObject& Virtual_Machine::get_heap_obj(ObjectRef ref) {
	return const_cast<HeapObject&>(static_cast<const Virtual_Machine&>(*this).get_heap_obj(ref));
}

const HeapObject& Virtual_Machine::get_heap_obj(ObjectRef ref) const {
	if (ref.id >= heap.size()) {
		throw std::runtime_error("Internal error: invalid object reference.");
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
				throw std::runtime_error("Internal error: unexpected end of bytecode while reading an integer literal.");
			}

			int32_t arg = read_int32();
			stack.emplace_back(arg);
			break;
		}
		case OpCode::PUSH_DOUBLE:
		{
			if (ip + 8 > bytecode.size()) {
				throw std::runtime_error("Internal error: unexpected end of bytecode while reading a double literal.");
			}

			double arg = read_double();
			stack.emplace_back(arg);
			break;
		}
		case OpCode::PUSH_CHAR:
		{
			if (ip + 1 > bytecode.size()) {
				throw std::runtime_error("Internal error: unexpected end of bytecode while reading a char literal.");
			}

			char arg = read_char();
			stack.emplace_back(arg);
			break;
		}
		case OpCode::PUSH_STR:
		{
			if (ip + 4 > bytecode.size()) {
				throw std::runtime_error("Internal error: unexpected end of bytecode while reading string length.");
			}

			int32_t len = read_int32();
			if (len < 0 || static_cast<size_t>(len) > bytecode.size() - ip) {
				throw std::runtime_error("Internal error: unexpected end of bytecode while reading string data.");
			}
			if (static_cast<size_t>(len) > MAX_STRING_SIZE) {
				throw std::runtime_error("String literal exceeds maximum allowed length.");
			}

			std::string str(reinterpret_cast<const char*>(bytecode.data() + ip), static_cast<size_t>(len));
			ip += static_cast<size_t>(len);
			stack.emplace_back(alloc_string(std::move(str)));
			break;
		}
		case OpCode::POP:
			if (stack.empty()) {
				throw std::runtime_error("Internal error: stack underflow while popping a value.");
			}

			stack.pop_back();
			break;
		case OpCode::DUP:
			if (stack.empty()) {
				throw std::runtime_error("Internal error: stack underflow while duplicating a value.");
			}

			stack.push_back(stack.back());
			break;
		case OpCode::DUP2:
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow while duplicating two values.");
			}

			stack.push_back(stack[stack.size() - 2]);
			stack.push_back(stack[stack.size() - 2]);
			break;
		case OpCode::ADD:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow on operator '+'.");
			}

			Value right, left;
			pop_two(right, left);

			std::visit([&](auto&& l, auto&& r) {
				using L = std::decay_t<decltype(l)>;
				using R = std::decay_t<decltype(r)>;

				if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, int32_t>) {
					int64_t sum = static_cast<int64_t>(l) + r;
					if (sum > INT32_MAX || sum < INT32_MIN) {
						throw std::runtime_error("Integer overflow on operator '+'.");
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
						throw std::runtime_error("Character range overflow (0..255) on operator '+'.");
					}
					stack.emplace_back(static_cast<char>(sum));
				}
				else if constexpr (std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) {
					double res = static_cast<double>(to_arith(l)) + to_arith(r);
					if (!std::isfinite(res)) {
						throw std::runtime_error("Floating-point overflow on operator '+'.");
					}
					stack.emplace_back(res);
				}
				else if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, ObjectRef>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(r)))) {
						throw std::runtime_error("Cannot apply operator '+' to int and a non-string object.");
					}
					stack.emplace_back(alloc_string(std::to_string(l) + *str_p));
				}
				else if constexpr (std::is_same_v<L, ObjectRef> && std::is_same_v<R, int32_t>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(l)))) {
						throw std::runtime_error("Cannot apply operator '+' to a non-string object and int.");
					}
					stack.emplace_back(alloc_string(*str_p + std::to_string(r)));
				}
				else if constexpr (std::is_same_v<L, ObjectRef> && std::is_same_v<R, double>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(l)))) {
						throw std::runtime_error("Cannot apply operator '+' to a non-string object and double.");
					}
					std::ostringstream oss;
					oss << *str_p << r;
					stack.emplace_back(alloc_string(std::move(oss).str()));
				}
				else if constexpr (std::is_same_v<L, double> && std::is_same_v<R, ObjectRef>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(r)))) {
						throw std::runtime_error("Cannot apply operator '+' to double and a non-string object.");
					}
					std::ostringstream oss;
					oss << l << *str_p;
					stack.emplace_back(alloc_string(std::move(oss).str()));
				}
				else if constexpr (std::is_same_v<L, ObjectRef> && std::is_same_v<R, char>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(l)))) {
						throw std::runtime_error("Cannot apply operator '+' to a non-string object and char.");
					}
					stack.emplace_back(alloc_string(*str_p + r));
				}
				else if constexpr (std::is_same_v<L, char> && std::is_same_v<R, ObjectRef>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(r)))) {
						throw std::runtime_error("Cannot apply operator '+' to char and a non-string object.");
					}
					stack.emplace_back(alloc_string(l + *str_p));
				}
				else if constexpr (std::is_same_v<L, ObjectRef> && std::is_same_v<R, ObjectRef>) {
					const std::string* left_str_p = nullptr;
					const std::string* right_str_p = nullptr;
					if (!(left_str_p = std::get_if<std::string>(&get_heap_obj(l))) ||
						!(right_str_p = std::get_if<std::string>(&get_heap_obj(r)))) {
						throw std::runtime_error("Cannot apply operator '+' to non-string objects (only string concatenation is supported).");
					}

					if (left_str_p->size() > MAX_STRING_SIZE ||
						right_str_p->size() > MAX_STRING_SIZE - left_str_p->size()) {
						throw std::runtime_error("Concatenated string exceeds maximum allowed length on operator '+'.");
					}
					stack.emplace_back(alloc_string(*left_str_p + *right_str_p));
				}
				else {
					throw std::runtime_error("Invalid operand types for operator '+'.");
				}
				}, left, right);

			break;
		}
		case OpCode::SUB:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow on operator '-'.");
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
						throw std::runtime_error("Integer overflow on operator '-'.");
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
						throw std::runtime_error("Character range overflow (0..255) on operator '-'.");
					}
					stack.emplace_back(static_cast<char>(sub));
				}
				else if constexpr (std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) {
					double res = static_cast<double>(to_arith(l)) - to_arith(r);
					if (!std::isfinite(res)) {
						throw std::runtime_error("Floating-point overflow on operator '-'.");
					}
					stack.emplace_back(res);
				}
				else {
					throw std::runtime_error("Invalid operand types for operator '-' (expected numbers or chars).");
				}
				}, left, right);

			break;
		}
		case OpCode::MUL:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow on operator '*'.");
			}

			Value right, left;
			pop_two(right, left);

			std::visit([&](auto&& l, auto&& r) {
				using L = std::decay_t<decltype(l)>;
				using R = std::decay_t<decltype(r)>;

				if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, int32_t>) {
					int64_t mul = static_cast<int64_t>(l) * r;
					if (mul > INT32_MAX || mul < INT32_MIN) {
						throw std::runtime_error("Integer overflow on operator '*'.");
					}
					stack.emplace_back(static_cast<int32_t>(mul));
				}
				else if constexpr (std::is_same_v<L, char> && std::is_same_v<R, int32_t>) {
					if (r < 0) {
						throw std::runtime_error("Cannot repeat a character a negative number of times with '*'.");
					}
					if (static_cast<size_t>(r) > MAX_STRING_SIZE) {
						throw std::runtime_error("Resulting string exceeds maximum allowed length on operator '*'.");
					}
					stack.emplace_back(alloc_string(std::string(r, l)));
				}
				else if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, char>) {
					if (l < 0) {
						throw std::runtime_error("Cannot repeat a character a negative number of times with '*'.");
					}
					if (static_cast<size_t>(l) > MAX_STRING_SIZE) {
						throw std::runtime_error("Resulting string exceeds maximum allowed length on operator '*'.");
					}
					stack.emplace_back(alloc_string(std::string(l, r)));
				}
				else if constexpr (std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) {
					double res = static_cast<double>(to_arith(l)) * to_arith(r);
					if (!std::isfinite(res)) {
						throw std::runtime_error("Floating-point overflow on operator '*'.");
					}
					stack.emplace_back(res);
				}
				else if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, ObjectRef>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(r)))) {
						throw std::runtime_error("Cannot apply operator '*' to int and a non-string object.");
					}
					if (l < 0) {
						throw std::runtime_error("Cannot repeat a string a negative number of times with '*'.");
					}
					if (l > 10000 || static_cast<uint64_t>(l) * str_p->size() > MAX_STRING_SIZE) {
						throw std::runtime_error("Resulting string exceeds maximum allowed length or repeat limit (10000) on operator '*'.");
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
					new_str.reserve(static_cast<size_t>(l) * str_p->size());

					for (int32_t i = 0; i < l; i++) new_str += *str_p;
					stack.emplace_back(alloc_string(std::move(new_str)));
				}
				else if constexpr (std::is_same_v<L, ObjectRef> && std::is_same_v<R, int32_t>) {
					const std::string* str_p = nullptr;
					if (!(str_p = std::get_if<std::string>(&get_heap_obj(l)))) {
						throw std::runtime_error("Cannot apply operator '*' to a non-string object and int.");
					}
					if (r < 0) {
						throw std::runtime_error("Cannot repeat a string a negative number of times with '*'.");
					}
					if (r > 10000 || static_cast<uint64_t>(r) * str_p->size() > MAX_STRING_SIZE) {
						throw std::runtime_error("Resulting string exceeds maximum allowed length or repeat limit (10000) on operator '*'.");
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
					throw std::runtime_error("Invalid operand types for operator '*'.");
				}
				}, left, right);

			break;
		}
		case OpCode::DIV:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow on operator '/'.");
			}

			Value right, left;
			pop_two(right, left);

			std::visit([&](auto&& l, auto&& r) {
				using L = std::decay_t<decltype(l)>;
				using R = std::decay_t<decltype(r)>;

				if constexpr (std::is_same_v<L, int32_t> && std::is_same_v<R, int32_t>) {
					if (r == 0) {
						throw std::runtime_error("Division by zero on operator '/'.");
					}
					if (l == INT32_MIN && r == -1) {
						throw std::runtime_error("Integer overflow on operator '/' (INT32_MIN / -1).");
					}

					stack.emplace_back(l / r);
				}
				else if constexpr (std::is_arithmetic_v<L> && std::is_arithmetic_v<R>) {
					if (to_arith(r) == 0) {
						throw std::runtime_error("Division by zero on operator '/'.");
					}

					double res = static_cast<double>(to_arith(l)) / to_arith(r);
					if (!std::isfinite(res)) {
						throw std::runtime_error("Floating-point overflow on operator '/'.");
					}
					stack.emplace_back(res);
				}
				else {
					throw std::runtime_error("Invalid operand types for operator '/' (expected numbers or chars).");
				}
				}, left, right);

			break;
		}
		case OpCode::MOD:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow on operator '%'.");
			}

			int32_t right, left;
			right = pop_int("Operator '%' requires integer operands.");
			left = pop_int("Operator '%' requires integer operands.");

			if (right == 0) {
				throw std::runtime_error("Modulo by zero on operator '%'.");
			}
			if (left == INT32_MIN && right == -1) {
				throw std::runtime_error("Integer overflow on operator '%' (INT32_MIN % -1).");
			}

			stack.emplace_back(left % right);
			break;
		}
		case OpCode::NEG:
		{
			if (stack.empty()) {
				throw std::runtime_error("Internal error: stack underflow on unary '-'.");
			}

			if (int32_t* num = std::get_if<int32_t>(&stack.back())) {
				if (*num == INT32_MIN) {
					throw std::runtime_error("Integer overflow on unary '-' (-INT32_MIN).");
				}
				*num = -*num;
			}
			else if (double* dbl_num = std::get_if<double>(&stack.back())) {
				*dbl_num = -*dbl_num;
			}
			else {
				throw std::runtime_error("Unary '-' requires an int or double operand.");
			}

			break;
		}
		case OpCode::INC:
		case OpCode::DEC:
		{
			if (stack.empty()) {
				throw std::runtime_error("Internal error: stack underflow on operator '++'/'--'.");
			}

			if (int32_t* num = std::get_if<int32_t>(&stack.back())) {
				if ((*num == INT32_MIN && code == OpCode::DEC) ||
					(*num == INT32_MAX && code == OpCode::INC)) {
					throw std::runtime_error("Integer overflow on operator '++'/'--'.");
				}
				if (code == OpCode::INC) ++(*num);
				else --(*num);
			}
			else if (double* dbl_num = std::get_if<double>(&stack.back())) {
				if (code == OpCode::INC) ++(*dbl_num);
				else --(*dbl_num);
				if (!std::isfinite(*dbl_num)) {
					throw std::runtime_error("Floating-point overflow on operator '++'/'--'.");
				}
			}
			else if (char* ch = std::get_if<char>(&stack.back())) {
				if ((to_arith(*ch) == 0 && code == OpCode::DEC) ||
					(to_arith(*ch) == 255 && code == OpCode::INC)) {
					throw std::runtime_error("Character range overflow (0..255) on operator '++'/'--'.");
				}
				if (code == OpCode::INC) ++(*ch);
				else --(*ch);
			}
			else {
				throw std::runtime_error("Operator '++'/'--' requires an int, double, or char operand.");
			}

			break;
		}
		case OpCode::BAND:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow on bitwise operator '&'.");
			}

			int32_t right, left;
			right = pop_int("Bitwise operator '&' requires integer operands.");
			left = pop_int("Bitwise operator '&' requires integer operands.");

			stack.emplace_back(left & right);
			break;
		}
		case OpCode::BOR:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow on bitwise operator '|'.");
			}

			int32_t right, left;
			right = pop_int("Bitwise operator '|' requires integer operands.");
			left = pop_int("Bitwise operator '|' requires integer operands.");

			stack.emplace_back(left | right);
			break;
		}
		case OpCode::BXOR:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow on bitwise operator '^'.");
			}

			int32_t right, left;
			right = pop_int("Bitwise operator '^' requires integer operands.");
			left = pop_int("Bitwise operator '^' requires integer operands.");

			stack.emplace_back(left ^ right);
			break;
		}
		case OpCode::BNOT:
		{
			if (stack.empty()) {
				throw std::runtime_error("Internal error: stack underflow on bitwise operator '~'.");
			}

			if (int32_t* num = std::get_if<int32_t>(&stack.back())) {
				*num = ~*num;
			}
			else {
				throw std::runtime_error("Bitwise operator '~' requires an integer operand.");
			}

			break;
		}
		case OpCode::SHL:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow on shift operator '<<'.");
			}

			int32_t right, left;
			right = pop_int("Shift operator '<<' requires integer operands.");
			left = pop_int("Shift operator '<<' requires integer operands.");

			if (right < 0 || right >= 32) {
				throw std::runtime_error("Shift count on '<<' is out of range (must be 0..31).");
			}

			stack.emplace_back(static_cast<int32_t>(static_cast<uint32_t>(left) << right));
			break;
		}
		case OpCode::SHR:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow on shift operator '>>'.");
			}

			int32_t right, left;
			right = pop_int("Shift operator '>>' requires integer operands.");
			left = pop_int("Shift operator '>>' requires integer operands.");

			if (right < 0 || right >= 32) {
				throw std::runtime_error("Shift count on '>>' is out of range (must be 0..31).");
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
				throw std::runtime_error("Internal error: stack underflow on comparison operator (<, <=, >, >=).");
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
				else if constexpr (std::is_same_v<L, ObjectRef> && std::is_same_v<R, ObjectRef>) {
					const std::string* left_str_p = std::get_if<std::string>(&get_heap_obj(l));
					const std::string* right_str_p = std::get_if<std::string>(&get_heap_obj(r));
					if (left_str_p && right_str_p) {
						if (left_str_p == right_str_p) return (code == OpCode::LE || code == OpCode::GE);
						else return comp(*left_str_p, *right_str_p);
					}
					else {
						throw std::runtime_error("Comparison operators (<, <=, >, >=) cannot be used with non-string objects.");
					}
				}
				else {
					throw std::runtime_error("Invalid operand types for comparison operator (<, <=, >, >=).");
				}

				}, left, right);

			stack.emplace_back(static_cast<int32_t>(res));
			break;
		}
		case OpCode::EQ:
		case OpCode::NE:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow on equality operator (==, !=).");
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
				throw std::runtime_error("Internal error: stack underflow on logical operator (&&, ||).");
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
				throw std::runtime_error("Internal error: stack underflow on logical operator '!'.");
			}

			stack.back() = static_cast<int32_t>(!is_truthy(stack.back()));
			break;
		}
		case OpCode::JMP:
		{
			if (ip + 4 > bytecode.size()) {
				throw std::runtime_error("Internal error: unexpected end of bytecode while reading jump offset.");
			}

			int64_t pointer = ip;
			pointer += read_int32();

			if (pointer >= static_cast<int64_t>(bytecode.size()) || pointer < 0) {
				throw std::runtime_error("Internal error: jump target is out of bytecode bounds.");
			}

			ip = pointer;
			break;
		}
		case OpCode::JZ:
		case OpCode::JNZ:
		{
			if (stack.empty()) {
				throw std::runtime_error("Internal error: stack underflow while evaluating a conditional jump.");
			}

			if (ip + 4 > bytecode.size()) {
				throw std::runtime_error("Internal error: unexpected end of bytecode while reading conditional jump offset.");
			}

			int64_t pointer = ip;
			pointer += read_int32();
			if (pointer >= static_cast<int64_t>(bytecode.size()) || pointer < 0) {
				throw std::runtime_error("Internal error: conditional jump target is out of bytecode bounds.");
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
				throw std::runtime_error("Internal error: stack underflow on 'print'.");
			}
			print_value(stack.back());
			stack.pop_back();
			break;
		case OpCode::INPUT:
		case OpCode::INPUT_CHAR:
		case OpCode::INPUT_STR:
		{
			if (stack.empty()) {
				throw std::runtime_error("Internal error: stack underflow on input operation.");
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
				throw std::runtime_error("Internal error: stack underflow during conversion to int.");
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
						throw std::runtime_error("Cannot convert NaN or infinite double to int.");
					}
					if (v >= static_cast<int64_t>(INT32_MAX) + 1 ||
						v <= static_cast<int64_t>(INT32_MIN) - 1) {
						throw std::runtime_error("Value is out of int32 range during conversion to int.");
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
							throw std::runtime_error("Cannot parse string as an integer during conversion to int.");
						}
						if (index != end) {
							throw std::runtime_error("Invalid integer format in string during conversion to int.");
						}

						stack.emplace_back(i_num);
					}
					else {
						throw std::runtime_error("Cannot convert a non-string object to int.");
					}
				}
				else {
					throw std::runtime_error("Invalid operand type for conversion to int.");
				}
				}, val);

			break;
		}
		case OpCode::TO_DOUBLE:
		{
			if (stack.empty()) {
				throw std::runtime_error("Internal error: stack underflow during conversion to double.");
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
							throw std::runtime_error("Cannot parse string as a floating-point number during conversion to double.");
						}
						if (index != end) {
							throw std::runtime_error("Invalid floating-point format in string during conversion to double.");
						}
						if (!std::isfinite(d_num)) {
							throw std::runtime_error("Floating-point overflow during conversion to double.");
						}

						stack.emplace_back(d_num);
					}
					else {
						throw std::runtime_error("Cannot convert a non-string object to double.");
					}
				}
				else {
					throw std::runtime_error("Invalid operand type for conversion to double.");
				}
				}, val);

			break;
		}
		case OpCode::TO_CHAR:
		{
			if (stack.empty()) {
				throw std::runtime_error("Internal error: stack underflow during conversion to char.");
			}

			Value val = stack.back();
			stack.pop_back();

			std::visit([&](auto&& v) {
				using V = std::decay_t<decltype(v)>;

				if constexpr (std::is_same_v<V, int32_t>) {
					if (v >= 256 || v < 0) {
						throw std::runtime_error("Value is out of char range (0..255) during conversion to char.");
					}
					stack.emplace_back(static_cast<char>(static_cast<unsigned char>(v)));
				}
				else if constexpr (std::is_same_v<V, double>) {
					if (!std::isfinite(v)) {
						throw std::runtime_error("Cannot convert NaN or infinite double to char.");
					}
					if (v >= 256 || v < 0) {
						throw std::runtime_error("Value is out of char range (0..255) during conversion to char.");
					}
					stack.emplace_back(static_cast<char>(static_cast<unsigned char>(v)));
				}
				else if constexpr (std::is_same_v<V, char>) {
					stack.push_back(val);
				}
				else if constexpr (std::is_same_v<V, ObjectRef>) {
					const std::string* str_p = std::get_if<std::string>(&get_heap_obj(v));
					if (!str_p || str_p->size() != 1) {
						throw std::runtime_error("Cannot convert value to char (string must have length 1).");
					}
					stack.emplace_back((*str_p)[0]);
				}
				else {
					throw std::runtime_error("Invalid operand type for conversion to char.");
				}
				}, val);

			break;
		}
		case OpCode::TO_STR:
		{
			if (stack.empty()) {
				throw std::runtime_error("Internal error: stack underflow during conversion to string.");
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
					stack.emplace_back(alloc_string(std::string(1, v)));
				}
				else if constexpr (std::is_same_v<V, ObjectRef>) {
					if (const std::string* str_p = std::get_if<std::string>(&get_heap_obj(v))) {
						stack.push_back(alloc_string(*str_p));
					}
					else {
						throw std::runtime_error("Cannot convert a non-string object to string.");
					}
				}
				else {
					throw std::runtime_error("Invalid operand type for conversion to string.");
				}
				}, val);

			break;
		}
		case OpCode::TO_BOOL:
		{
			if (stack.empty()) {
				throw std::runtime_error("Internal error: stack underflow during conversion to bool.");
			}

			stack.back() = static_cast<int32_t>(is_truthy(stack.back()));
			break;
		}
		case OpCode::LEN:
		{
			if (stack.empty()) {
				throw std::runtime_error("Internal error: stack underflow during length check.");
			}

			if (const ObjectRef* obj = std::get_if<ObjectRef>(&stack.back())) {
				int32_t size = std::visit([&](auto&& v) -> int32_t {
					using Obj = std::decay_t<decltype(v)>;

					if constexpr (std::is_same_v<Obj, std::string>) {
						if (v.size() > MAX_STRING_SIZE) {
							throw std::runtime_error("String length exceeds maximum allowed size.");
						}
						return static_cast<int32_t>(v.size());
					}
					else if constexpr (std::is_same_v<Obj, std::deque<Value>>) {
						if (v.size() > MAX_ARRAY_SIZE) {
							throw std::runtime_error("Array length exceeds maximum allowed size.");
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
				throw std::runtime_error("Internal error: stack underflow during copy operation.");
			}
			if (const ObjectRef* obj = std::get_if<ObjectRef>(&stack.back())) {
				std::visit([&](auto&& v) {
					using Obj = std::decay_t<decltype(v)>;
					if constexpr (std::is_same_v<Obj, std::deque<Value>>) {
						stack.back() = alloc_array(v);
					}
					else if constexpr (std::is_same_v<Obj, std::string>) {
						stack.back() = alloc_string(v);
					}
					else if constexpr (std::is_same_v<Obj, Instance>) {
						if (static_cast<size_t>(v.type_id) >= typeInfos.size()) {
							throw std::runtime_error("Internal error: invalid struct type ID during copy operation.");
						}
						size_t id = heap.size();
						if (id >= MAX_HEAP_SIZE) {
							throw std::runtime_error("Out of memory: heap object limit exceeded during copy operation.");
						}
						Instance copy_ins = v;

						heap.emplace_back(std::move(copy_ins));
						stack.back() = ObjectRef{ id };
					}
					else {
						static_assert(sizeof(Obj) == 0, "Unhandled HeapObject type in copy!");
					}
					}, get_heap_obj(*obj));
			}
			break;
		}
		case OpCode::DEEP_COPY:
		{
			if (stack.empty()) {
				throw std::runtime_error("Internal error: stack underflow during deep_copy operation.");
			}
			if (const ObjectRef* obj = std::get_if<ObjectRef>(&stack.back())) {
				stack.back() = deep_copy_object(*obj);
			}
			break;
		}
		case OpCode::LOAD:
		case OpCode::LOAD_LOCAL:
		{
			if (stack.empty()) {
				throw std::runtime_error("Internal error: stack underflow while loading a variable.");
			}

			int32_t adr = pop_int("Internal error: variable slot index must be an integer when loading a variable.");
			Value& val = get_var_slot(adr, code == OpCode::LOAD_LOCAL);

			stack.push_back(val);
			break;
		}
		case OpCode::STORE:
		case OpCode::STORE_LOCAL:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow while storing a variable.");
			}

			int32_t adr = pop_int("Internal error: variable slot index must be an integer when storing a variable.");
			Value& val = get_var_slot(adr, code == OpCode::STORE_LOCAL);

			val = stack.back();
			stack.pop_back();
			break;
		}
		case OpCode::GET_INDEX:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow on indexing ('[]').");
			}

			int32_t index = pop_int("Index in '[]' must be an integer.");
			Value container = stack.back();
			stack.pop_back();

			if (const ObjectRef* obj_ref = std::get_if<ObjectRef>(&container)) {
				std::visit([&](auto&& v) {
					using Obj = std::decay_t<decltype(v)>;

					if constexpr (std::is_same_v<Obj, std::string> ||
						std::is_same_v<Obj, std::deque<Value>>) {
						size_t size = v.size();
						if (index < 0 || static_cast<size_t>(index) >= size) {
							throw std::runtime_error("Index is out of bounds in '[]'.");
						}
						stack.emplace_back(v[static_cast<size_t>(index)]);
					}
					else {
						throw std::runtime_error("Indexing ('[]') is only supported for arrays and strings.");
					}
					}, get_heap_obj(*obj_ref));
			}
			else throw std::runtime_error("Cannot index a primitive value with '[]' (only arrays and strings are indexable).");

			break;
		}
		case OpCode::SET_INDEX:
		{
			if (stack.size() < 3) {
				throw std::runtime_error("Internal error: stack underflow on index assignment ('[] = ...').");
			}

			Value val = stack.back();
			stack.pop_back();
			int32_t index = pop_int("Index in '[] = ...' must be an integer.");
			Value& container = stack.back();
			if (const ObjectRef* obj_ref = std::get_if<ObjectRef>(&container)) {
				std::visit([&](auto&& v) {
					using Obj = std::decay_t<decltype(v)>;

					if constexpr (std::is_same_v<Obj, std::string>) {
						size_t size = v.size();
						if (index < 0 || static_cast<size_t>(index) >= size) {
							throw std::runtime_error("String index is out of bounds in '[] = ...'.");
						}

						if (const char* char_ptr = std::get_if<char>(&val)) {
							v[static_cast<size_t>(index)] = *char_ptr;
						}
						else {
							throw std::runtime_error("Cannot assign a non-char value to a string element ('str[i] = ...').");
						}
					}
					else if constexpr (std::is_same_v<Obj, std::deque<Value>>) {
						size_t size = v.size();
						if (index < 0 || static_cast<size_t>(index) >= size) {
							throw std::runtime_error("Array index is out of bounds in '[] = ...'.");
						}
						v[static_cast<size_t>(index)] = val;
					}
					else {
						throw std::runtime_error("Index assignment ('[] = ...') is only supported for arrays and strings.");
					}
					}, get_heap_obj(*obj_ref));
			}
			else throw std::runtime_error("Cannot assign by index ('[] = ...') on a primitive value.");

			container = val;
			break;
		}
		case OpCode::BUILD_ARRAY:
		{
			if (ip + 4 > bytecode.size()) {
				throw std::runtime_error("Internal error: unexpected end of bytecode while reading array literal size.");
			}

			int32_t size = read_int32();
			if (size < 0 || static_cast<size_t>(size) > MAX_ARRAY_SIZE) {
				throw std::runtime_error("Array literal size is negative or exceeds maximum allowed size.");
			}

			size_t stack_size = stack.size();
			if (stack_size < static_cast<size_t>(size)) {
				throw std::runtime_error("Internal error: stack underflow while building an array literal.");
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
		case OpCode::GET_FIELD:
		{
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow while reading a struct field ('.').");
			}

			int32_t field_id = pop_int("Internal error: field ID must be an integer when reading a struct field.");
			Value obj = stack.back();
			stack.pop_back();

			if (const ObjectRef* obj_ref = std::get_if<ObjectRef>(&obj)) {
				if (const Instance* ins = std::get_if<Instance>(&get_heap_obj(*obj_ref))) {
					stack.push_back(ins->fields[resolve_field_slot(*ins, field_id)]);
				}
				else throw std::runtime_error("Field access ('.') is only supported for struct instances.");
			}
			else throw std::runtime_error("Cannot access a field ('.') on a primitive value.");

			break;
		}
		case OpCode::SET_FIELD:
		{
			if (stack.size() < 3) {
				throw std::runtime_error("Internal error: stack underflow while assigning a struct field ('.').");
			}

			Value val = stack.back();
			stack.pop_back();

			int32_t field_id = pop_int("Internal error: field ID must be an integer when assigning a struct field.");
			Value& obj = stack.back();

			if (const ObjectRef* obj_ref = std::get_if<ObjectRef>(&obj)) {
				if (Instance* ins = std::get_if<Instance>(&get_heap_obj(*obj_ref))) {
					ins->fields[resolve_field_slot(*ins, field_id)] = val;
				}
				else throw std::runtime_error("Field assignment ('.field = ...') is only supported for struct instances.");
			}
			else throw std::runtime_error("Cannot assign a field ('.field = ...') on a primitive value.");

			obj = val;
			break;
		}
		case OpCode::NEW_OBJ:
		{
			if (ip + 2 > bytecode.size()) {
				throw std::runtime_error("Internal error: unexpected end of bytecode while reading struct type ID.");
			}

			uint16_t type_id = read_uint16();
			stack.emplace_back(alloc_instance(type_id));
			break;
		}
		case OpCode::CALL_METHOD:
		{
			if (ip + 3 > bytecode.size()) {
				throw std::runtime_error("Internal error: unexpected end of bytecode while reading method call operands.");
			}

			uint16_t method_id = read_uint16();
			uint8_t argc = bytecode[ip++];
			exec_method(method_id, argc);

			break;
		}
		case OpCode::CALL:
		{
			if (ip + 4 > bytecode.size()) {
				throw std::runtime_error("Internal error: unexpected end of bytecode while reading function call offset.");
			}

			int64_t pointer = ip;
			int32_t jmp = read_int32();

			if (call_stack.size() >= 10000) {
				throw std::runtime_error("Call stack overflow (maximum recursion depth of 10000 exceeded).");
			}
			call_stack.push_back(CallFrame{ ip, fp });
			fp = locals_stack.size();

			pointer += jmp;
			if (pointer < 0 || pointer >= static_cast<int64_t>(bytecode.size())) {
				throw std::runtime_error("Internal error: function call target is out of bytecode bounds.");
			}
			ip = pointer;

			break;
		}
		case OpCode::RET:
		{
			if (call_stack.empty()) {
				throw std::runtime_error("Internal error: call stack underflow on function return.");
			}

			CallFrame frame = call_stack.back();
			call_stack.pop_back();

			if (fp > locals_stack.size()) {
				throw std::runtime_error("Internal error: corrupted frame pointer on function return.");
			}
			locals_stack.resize(fp);

			ip = frame.return_ip;
			fp = frame.prev_fp;

			break;
		}
		case OpCode::ENTER:
		{
			if (stack.empty()) {
				throw std::runtime_error("Internal error: stack underflow while entering a function frame.");
			}

			int32_t l_counter = pop_int("Internal error: local variable count must be an integer when entering a function.");
			if (l_counter < 0 || l_counter >= 10000) {
				throw std::runtime_error("Internal error: invalid local variable count when entering a function.");
			}

			if (locals_stack.size() + static_cast<size_t>(l_counter) >= 10'000'000) {
				throw std::runtime_error("Out of memory: local variables stack overflow.");
			}
			locals_stack.resize(locals_stack.size() + static_cast<size_t>(l_counter), Value{ 0 });

			break;
		}
		case OpCode::SWAP:
			if (stack.size() < 2) {
				throw std::runtime_error("Internal error: stack underflow while swapping two stack values.");
			}
			std::swap(stack.back(), *(stack.end() - 2));
			break;
		case OpCode::SWAP3:
			if (stack.size() < 3) {
				throw std::runtime_error("Internal error: stack underflow while swapping three stack values.");
			}
			std::swap(stack.back(), *(stack.end() - 3));
			break;
		case OpCode::HALT:
			running = false;
			break;
		default:
			throw std::runtime_error("Internal error: unknown bytecode instruction.");
		}
	}
}