#pragma once
#include "Token.h"
#include <vector>
#include <string>
#include <unordered_map>

struct VarInfo {
	size_t address;
	bool is_local;
};

struct FuncInfo {
	size_t params_counter;
};

struct LoopContext{
	std::string continue_label;
	std::string break_label;
};

class Parser{
public:
	Parser(std::vector<Token> t_vec);
	void parse();
	const std::vector<std::string>& getBytecode() const;
private:
	std::vector<Token> token_vec;
	size_t pos = 0;

	std::vector<std::string> main_bytecode;
	std::vector<std::string> func_bytecode;
	std::vector<std::string> final_bytecode;
	std::vector<std::string>* target_bytecode;

	std::unordered_map<std::string, size_t> symbol_table;
	std::unordered_map<std::string, size_t> local_symbol_table;
	std::unordered_map<std::string, FuncInfo> func_table;

	size_t next_free_address = 0;
	size_t next_free_local_address = 0;
	bool in_function = false;

	VarInfo getVar(const std::string& str);
	VarInfo declare_or_getVar(const std::string& str);

	void emitLoad(const VarInfo& var);
	void emitStore(const VarInfo& var);
	void emitLoadIndex(const VarInfo& var);
	void emitStoreIndex(const VarInfo& var);

	size_t label_counter = 0;
	size_t if_counter = 0;

	size_t loop_counter = 0;
	std::vector<LoopContext> loop_stack;

	const Token& current();
	void advance();
	void expect(TokenType type, const std::string& error_msg);

	void parseFactor();
	void parseTerm();
	void parseExpression();
	void parseShift();
	void parseComparison();
	void parseBAnd();
	void parseBXor();
	void parseBOr();
	void parseAnd();
	void parseOr();
	void parseAssign();
	void parseStatement();
	void parseBlock();
	void parseFunctionDecl();
	void collectFunctions();

	std::string assignType(TokenType op);
};