#pragma once
#include <cstdint>
#include <vector>
#include <deque>
#include <string>
#include <variant>

struct ArrayRef {
	size_t arr_ptr;
	bool operator ==(const ArrayRef& other) const { return this->arr_ptr == other.arr_ptr; };
	bool operator !=(const ArrayRef& other) const { return !this->operator==(other); };
};

using Value = std::variant<int32_t, double, char, std::string, ArrayRef>;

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
	std::vector<std::deque<Value>> heap;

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
	void exec_method(uint16_t method_id, uint8_t argc);
public:
	Virtual_Machine(std::vector<uint8_t> bc);
	void run();
};