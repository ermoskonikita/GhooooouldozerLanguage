#pragma once
#include <cstdint>
#include <vector>
#include <deque>
#include <string>
#include <variant>
#include "TypeInfo.h"

enum class MethodID : uint16_t;

struct ObjectRef {
	size_t id;
	bool operator ==(const ObjectRef& other) const { return this->id == other.id; };
	bool operator !=(const ObjectRef& other) const { return !this->operator==(other); };
};

using Value = std::variant<int32_t, double, char, ObjectRef>;

struct Instance {
	uint16_t type_id;
	std::vector<Value> fields;
};

using HeapObject = std::variant<std::string, std::deque<Value>,Instance>;

struct CallFrame {
	size_t return_ip;
	size_t prev_fp;
};

class Virtual_Machine {
private:
	std::vector<uint8_t> bytecode;

	std::vector<Value> stack;
	std::vector<CallFrame> call_stack;

	std::vector<Value> variables;
	std::vector<Value> locals_stack;
	std::vector<HeapObject> heap;

	const std::vector<std::string>& fieldNames;
	const std::vector<TypeInfo>& typeInfos;

	size_t ip = 0;
	size_t fp = 0;
	bool running = true;

	int32_t read_int32();
	uint16_t read_uint16();
	double read_double();
	char read_char();
	int32_t pop_int(const char* error_msg);
	void pop_two(Value& right, Value& left);
	Value input_num(const Value& prnt_val);
	char input_char(const Value& prnt_val);
	std::string input_str(const Value& prnt_val);
	Value& get_var_slot(int32_t adr, bool is_local);
	bool is_truthy(const Value& val) const;
	void print_value(const Value& val) const;
	void print_value_impl(const Value& val, std::vector<size_t>& active) const;
	bool values_equal(const Value& left, const Value& right) const;
	void exec_method(uint16_t method_id, uint8_t argc);
	void exec_array_method(std::deque<Value>& arr, MethodID method, size_t receiver_idx, uint8_t argc);
	void exec_string_method(const std::string& str, MethodID method, size_t receiver_idx, uint8_t argc);
	template<typename Container>
	bool try_container_method(const Container& cont, MethodID method, size_t receiver_idx, uint8_t argc);
	ObjectRef alloc_string(std::string str);
	ObjectRef alloc_array(std::deque<Value> arr);
	ObjectRef alloc_instance(uint16_t type_id);
	ObjectRef deep_copy_object(ObjectRef root);
	size_t resolve_field_slot(const Instance& ins, int32_t field_id) const;
	HeapObject& get_heap_obj(ObjectRef ref);
	const HeapObject& get_heap_obj(ObjectRef ref) const;
public:
	Virtual_Machine(std::vector<uint8_t> bc, const std::vector<std::string>& fieldNames,const std::vector<TypeInfo>& typeInfos);
	void run();
};