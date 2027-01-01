#include "Parser.h"
#include "MethodID.h"
#include <stdexcept>
#include <unordered_set>
#include <string_view>

static uint16_t resolveMethodID(std::string_view name) {
	static const std::unordered_map<std::string_view, MethodID> methods = {
		{ "push_back",  MethodID::PUSH_BACK },
		{ "pop_back",   MethodID::POP_BACK },
		{ "push_front", MethodID::PUSH_FRONT },
		{ "pop_front",  MethodID::POP_FRONT },
		{ "insert",     MethodID::INSERT },
		{ "erase",      MethodID::ERASE },
		{ "clear",      MethodID::CLEAR },
		{ "resize",     MethodID::RESIZE },
		{ "size",       MethodID::SIZE },
		{ "empty",      MethodID::EMPTY },
		{ "front",      MethodID::FRONT },
		{ "back",       MethodID::BACK },
		{ "find",       MethodID::FIND }
	};

	auto it = methods.find(name);
	if (it == methods.end()) {
		throw std::runtime_error("Unknown method: " + std::string(name));
	}
	return static_cast<uint16_t>(it->second);
}

Parser::Parser(std::vector<Token> t_vec) : token_vec(std::move(t_vec)), target_bytecode(&main_bytecode) {}

const Token& Parser::current() { return token_vec[pos]; }
void Parser::advance() { pos++; }

void Parser::expect(TokenType type, const std::string& error_msg) {
	if (current().type == type) advance();
	else throw std::runtime_error(error_msg);
}

VarInfo Parser::getVar(const std::string& str) {
	if (in_function) {
		if (auto it = local_symbol_table.find(str); it != local_symbol_table.end()) {
			return { it->second,true };
		}
	}

	if (auto it = symbol_table.find(str); it == symbol_table.end()) {
		throw std::runtime_error("Undeclared variable!");
	}
	else return { it->second,false };
}

VarInfo Parser::declare_or_getVar(const std::string& str) {
	if (func_table.count(str)) {
		throw std::runtime_error("Name '" + str + "' is already used by a function!");
	}
	if (type_table.count(str)) {
		throw std::runtime_error("Name '" + str + "' is already used by a type!");
	}

	auto global_it = symbol_table.find(str);

	if (in_function) {
		auto local_it = local_symbol_table.find(str);
		if (local_it == local_symbol_table.end()) {
			if (global_it != symbol_table.end()) {
				return { global_it->second,false };
			}
			else {
				size_t addr = next_free_local_address++;
				local_symbol_table.emplace(str, addr);
				return { addr,true };
			}
		}
		else {
			return { local_it->second, true };
		}
	}

	if (global_it == symbol_table.end()) {
		size_t addr = next_free_address++;
		symbol_table.emplace(str, addr);
		return { addr,false };
	}
	else {
		return { global_it->second,false };
	}
}

void Parser::emitLoad(const VarInfo& var) {
	target_bytecode->push_back("PUSH " + std::to_string(var.address));
	if (var.is_local) target_bytecode->emplace_back("LOAD_LOCAL");
	else target_bytecode->emplace_back("LOAD");
}

void Parser::emitStore(const VarInfo& var) {
	target_bytecode->push_back("PUSH " + std::to_string(var.address));
	if (var.is_local) target_bytecode->emplace_back("STORE_LOCAL");
	else target_bytecode->emplace_back("STORE");
}

uint16_t Parser::internField(const std::string& name) {
	if (auto it = field_name_ids.find(name); it != field_name_ids.end()) {
		return it->second;
	}
	if (field_names.size() >= static_cast<size_t>(UINT16_MAX)) {
		throw std::runtime_error("Field names limit exceeded!");
	}
	uint16_t index = static_cast<uint16_t>(field_name_ids.size());
	field_name_ids.emplace(name, index);
	field_names.push_back(name);
	return index;
}

PostfixKind Parser::parsePostfixChain() {
	PostfixKind p_kind = PostfixKind::Method;

	TokenType cur = current().type;
	while (cur == TokenType::LBracket || cur == TokenType::Dot) {
		advance();
		if (cur == TokenType::LBracket) {
			parseAssign();
			expect(TokenType::RBracket, "Expected ]!");
			target_bytecode->emplace_back("GET_INDEX");

			p_kind = PostfixKind::Index;
		}
		else {
			const std::string& identifier_name = current().text;
			expect(TokenType::Identifier, "Expected field name or name of method!");
			if (current().type == TokenType::LParen) {
				advance();
				uint8_t params_counter = 0;
				while (pos < token_vec.size() && token_vec[pos].type != TokenType::RParen) {
					parseAssign();

					if (params_counter < UINT8_MAX) {
						params_counter++;
					}
					else {
						throw std::runtime_error("Number of params limit exceeded(<256)!");
					}
					if (pos < token_vec.size() &&
						token_vec[pos].type == TokenType::Comma) {
						advance();
						if (current().type == TokenType::RParen) {
							throw std::runtime_error("Expected expression or identifier after comma!");
						}
					}
					else break;
				}
				expect(TokenType::RParen, "Expected )!");
				target_bytecode->push_back("CALL_METHOD " + std::to_string(resolveMethodID(identifier_name))
					+ ' ' + std::to_string(params_counter));

				p_kind = PostfixKind::Method;
			}
			else {
				uint16_t field_id = internField(identifier_name);
				target_bytecode->emplace_back("PUSH " + std::to_string(field_id));
				target_bytecode->emplace_back("GET_FIELD");

				p_kind = PostfixKind::Field;
			}
		}
		cur = current().type;
	}

	return p_kind;
}

void Parser::parseFactor() {
	TokenType cur = current().type;

	if (cur == TokenType::Not) {
		advance();
		parseFactor();
		target_bytecode->emplace_back("NOT");
	}
	else if (cur == TokenType::BNot) {
		advance();
		parseFactor();
		target_bytecode->emplace_back("BNOT");
	}
	else if (cur == TokenType::Minus) {
		advance();
		parseFactor();
		target_bytecode->emplace_back("NEG");
	}
	else if (
		cur == TokenType::Input ||
		cur == TokenType::InputStr ||
		cur == TokenType::InputChar) {
		advance();
		if (current().type == TokenType::LParen) {
			advance();
			parseAssign();
			expect(TokenType::RParen, "Expected )!");
		}
		else {
			target_bytecode->emplace_back("PUSH_STR 0 ");
		}

		if (cur == TokenType::Input) target_bytecode->emplace_back("INPUT");
		else if (cur == TokenType::InputStr) target_bytecode->emplace_back("INPUT_STR");
		else target_bytecode->emplace_back("INPUT_CHAR");
	}
	else if (
		cur == TokenType::IntCast ||
		cur == TokenType::DoubleCast ||
		cur == TokenType::CharCast ||
		cur == TokenType::StringCast ||
		cur == TokenType::BoolCast) {
		advance();
		expect(TokenType::LParen, "Expected (!");
		parseAssign();
		expect(TokenType::RParen, "Expected )!");

		if (cur == TokenType::IntCast) target_bytecode->emplace_back("TO_INT");
		else if (cur == TokenType::DoubleCast) target_bytecode->emplace_back("TO_DOUBLE");
		else if (cur == TokenType::CharCast) target_bytecode->emplace_back("TO_CHAR");
		else if (cur == TokenType::StringCast) target_bytecode->emplace_back("TO_STR");
		else if (cur == TokenType::BoolCast) target_bytecode->emplace_back("TO_BOOL");
	}
	else if (cur == TokenType::Length) {
		advance();
		expect(TokenType::LParen, "Expected (!");
		parseAssign();
		expect(TokenType::RParen, "Expected )!");
		target_bytecode->emplace_back("LEN");
	}
	else if (cur == TokenType::Copy) {
		advance();
		expect(TokenType::LParen, "Expected (!");
		parseAssign();
		expect(TokenType::RParen, "Expected )!");
		target_bytecode->emplace_back("COPY");
	}
	else if (cur == TokenType::DeepCopy) {
		advance();
		expect(TokenType::LParen, "Expected (!");
		parseAssign();
		expect(TokenType::RParen, "Expected )!");
		target_bytecode->emplace_back("DEEP_COPY");
	}
	else if (cur == TokenType::PlusPlus || cur == TokenType::MinusMinus) {

		if (pos + 2 < token_vec.size() && token_vec[pos + 1].type == TokenType::Identifier
			&& token_vec[pos + 2].type != TokenType::LParen && token_vec[pos + 2].type != TokenType::LBrace) {

			advance();
			const std::string& id_name = current().text;
			advance();

			VarInfo var = getVar(id_name);
			emitLoad(var);

			if (current().type != TokenType::LBracket && current().type != TokenType::Dot) {
				target_bytecode->emplace_back(cur == TokenType::PlusPlus ? "INC" : "DEC");
				target_bytecode->emplace_back("DUP");

				emitStore(var);
			}
			else {
				PostfixKind p_kind = parsePostfixChain();
				if (p_kind == PostfixKind::Method) {
					throw std::runtime_error("Lvalue required as increment/decrement operand!");
				}
				target_bytecode->insert(target_bytecode->end() - 1, "DUP2");
				target_bytecode->emplace_back(cur == TokenType::PlusPlus ? "INC" : "DEC");
				target_bytecode->emplace_back(p_kind == PostfixKind::Index ? "SET_INDEX" : "SET_FIELD");
			}
		}
		else if (pos + 2 >= token_vec.size()) throw std::runtime_error("Expected expression or semicolon!");
		else throw std::runtime_error("Expected variable name!");
	}
	else if (cur == TokenType::Number) {
		target_bytecode->push_back("PUSH " + current().text);
		advance();
	}
	else if (cur == TokenType::Double) {
		target_bytecode->push_back("PUSH_DOUBLE " + current().text);
		advance();
	}
	else if (cur == TokenType::Char) {
		target_bytecode->push_back("PUSH_CHAR " + current().text);
		advance();
	}
	else if (cur == TokenType::True) {
		target_bytecode->emplace_back("PUSH 1");
		advance();
	}
	else if (cur == TokenType::False) {
		target_bytecode->emplace_back("PUSH 0");
		advance();
	}
	else if (cur == TokenType::String) {
		target_bytecode->push_back("PUSH_STR " + std::to_string(current().text.size()) + ' ' + current().text);
		advance();
	}
	else if (cur == TokenType::Identifier) {
		const std::string& id_name = current().text;
		advance();

		TokenType cur_in_id = current().type;

		if (cur_in_id == TokenType::LBrace) {
			advance();
			auto type_it = type_table.find(id_name);
			if (type_it == type_table.end()) {
				throw std::runtime_error("Undeclared type: " + id_name + '!');
			}
			target_bytecode->emplace_back("NEW_OBJ " + std::to_string(type_it->second));

			std::unordered_set<uint16_t> type_fields;
			while (current().type != TokenType::RBrace && current().type != TokenType::End) {
				const std::string& field_name = current().text;
				expect(TokenType::Identifier, "Expected field initialization!");
				expect(TokenType::Assign, "Expected assign!");

				auto global_field_it = field_name_ids.find(field_name);
				if (global_field_it == field_name_ids.end() || !type_infos[type_it->second].name_to_slots.count(global_field_it->second)) {
					throw std::runtime_error("Type " + id_name + " does not have field " + field_name);
				}

				if (!type_fields.insert(global_field_it->second).second) {
					throw std::runtime_error("Field reinitialization!");
				}

				target_bytecode->emplace_back("DUP");

				target_bytecode->emplace_back("PUSH " + std::to_string(global_field_it->second));
				parseAssign();
				target_bytecode->emplace_back("SET_FIELD");
				target_bytecode->emplace_back("POP");
				expect(TokenType::Semicolon, "Expected semicolon!");
			}
			expect(TokenType::RBrace, "Expected }!");
		}
		else if (cur_in_id == TokenType::LParen) {
			advance();
			auto func_it = func_table.find(id_name);
			if (func_it == func_table.end()) {
				throw std::runtime_error("Undeclared function!");
			}

			size_t params_size = func_it->second.params_counter;
			for (size_t i = 0; i < params_size; i++) {
				parseAssign();
				if (i + 1 < params_size) expect(TokenType::Comma, "Expected comma!");
			}

			expect(TokenType::RParen, "Expected )!");
			target_bytecode->push_back("CALL " + id_name);
		}
		else if (cur_in_id == TokenType::PlusPlus || cur_in_id == TokenType::MinusMinus) {
			advance();

			VarInfo var = getVar(id_name);
			emitLoad(var);

			target_bytecode->emplace_back("DUP");
			target_bytecode->emplace_back(cur_in_id == TokenType::PlusPlus ? "INC" : "DEC");

			emitStore(var);
		}
		else {
			VarInfo var = getVar(id_name);
			emitLoad(var);
		}
	}
	else if (cur == TokenType::LBracket) {
		advance();

		size_t array_size = 0;
		while (pos < token_vec.size() && current().type != TokenType::RBracket) {
			parseAssign();
			array_size++;

			if (current().type != TokenType::RBracket) {
				expect(TokenType::Comma, "Expected comma!");
				if (current().type == TokenType::RBracket) {
					throw std::runtime_error("Expected expression or identifier!");
				}
			}
		}
		expect(TokenType::RBracket, "Expected ]!");

		target_bytecode->push_back("BUILD_ARRAY " + std::to_string(array_size));
	}
	else if (cur == TokenType::LParen) {
		advance();
		parseAssign();
		expect(TokenType::RParen, "Expected )!");
	}
	else throw std::runtime_error("Expected expression or number!");

	if (current().type == TokenType::LBracket || current().type == TokenType::Dot) {
		PostfixKind p_kind = parsePostfixChain();

		TokenType cur_inc_dec = current().type;
		if (cur_inc_dec == TokenType::PlusPlus || cur_inc_dec == TokenType::MinusMinus) {
			if (p_kind == PostfixKind::Method) {
				throw std::runtime_error("Lvalue required as increment/decrement operand!");
			}

			target_bytecode->insert(target_bytecode->end() - 1, "DUP2");
			target_bytecode->emplace_back("SWAP3");
			target_bytecode->emplace_back("SWAP");
			target_bytecode->emplace_back("DUP2");
			target_bytecode->emplace_back(p_kind == PostfixKind::Index ? "GET_INDEX" : "GET_FIELD");
			target_bytecode->emplace_back(cur_inc_dec == TokenType::PlusPlus ? "INC" : "DEC");
			target_bytecode->emplace_back(p_kind == PostfixKind::Index ? "SET_INDEX" : "SET_FIELD");
			target_bytecode->emplace_back("POP");

			advance();
		}
	}
}

void Parser::parseTerm() {
	parseFactor();
	TokenType cur = current().type;
	while (cur == TokenType::Star || cur == TokenType::Slash || cur == TokenType::Percent) {
		advance();
		parseFactor();
		if (cur == TokenType::Star) {
			target_bytecode->emplace_back("MUL");
		}
		else if (cur == TokenType::Slash) {
			target_bytecode->emplace_back("DIV");
		}
		else {
			target_bytecode->emplace_back("MOD");
		}

		cur = current().type;
	}
}

void Parser::parseExpression() {
	parseTerm();
	TokenType cur = current().type;
	while (cur == TokenType::Plus || cur == TokenType::Minus) {
		advance();
		parseTerm();
		if (cur == TokenType::Plus) {
			target_bytecode->emplace_back("ADD");
		}
		else {
			target_bytecode->emplace_back("SUB");
		}

		cur = current().type;
	}
}

void Parser::parseShift() {
	parseExpression();
	TokenType cur = current().type;
	while (cur == TokenType::Shl || cur == TokenType::Shr) {
		advance();
		parseExpression();
		if (cur == TokenType::Shl) {
			target_bytecode->emplace_back("SHL");
		}
		else {
			target_bytecode->emplace_back("SHR");
		}

		cur = current().type;
	}
}

void Parser::parseComparison() {
	parseShift();
	TokenType cur = current().type;
	while (cur == TokenType::Less || cur == TokenType::Greater
		|| cur == TokenType::LessEqual || cur == TokenType::GreaterEqual) {
		advance();
		parseShift();
		if (cur == TokenType::Less) {
			target_bytecode->emplace_back("LT");
		}
		else if (cur == TokenType::LessEqual) {
			target_bytecode->emplace_back("LE");
		}
		else if (cur == TokenType::Greater) {
			target_bytecode->emplace_back("GT");
		}
		else {
			target_bytecode->emplace_back("GE");
		}

		cur = current().type;
	}
}

void Parser::parseEquals() {
	parseComparison();
	TokenType cur = current().type;
	while (cur == TokenType::Equal || cur == TokenType::NotEqual) {
		advance();
		parseComparison();
		if (cur == TokenType::Equal) {
			target_bytecode->emplace_back("EQ");
		}
		else target_bytecode->emplace_back("NE");

		cur = current().type;
	}
}

void Parser::parseBAnd() {
	parseEquals();
	while (current().type == TokenType::BAnd) {
		advance();
		parseEquals();
		target_bytecode->emplace_back("BAND");
	}
}

void Parser::parseBXor() {
	parseBAnd();
	while (current().type == TokenType::BXor) {
		advance();
		parseBAnd();
		target_bytecode->emplace_back("BXOR");
	}
}

void Parser::parseBOr() {
	parseBXor();
	while (current().type == TokenType::BOr) {
		advance();
		parseBXor();
		target_bytecode->emplace_back("BOR");
	}
}

void Parser::parseAnd() {
	parseBOr();
	while (current().type == TokenType::And) {
		advance();

		std::string and_label = "and_label_" + std::to_string(label_counter++);
		target_bytecode->emplace_back("DUP");
		target_bytecode->push_back("JZ " + and_label);
		parseBOr();
		target_bytecode->emplace_back("AND");
		target_bytecode->push_back(std::move(and_label) + ':');
		target_bytecode->emplace_back("NOT");
		target_bytecode->emplace_back("NOT");
	}
}

void Parser::parseOr() {
	parseAnd();
	while (current().type == TokenType::Or) {
		advance();

		std::string or_label = "or_label_" + std::to_string(label_counter++);
		target_bytecode->emplace_back("DUP");
		target_bytecode->push_back("JNZ " + or_label);
		parseAnd();
		target_bytecode->emplace_back("OR");
		target_bytecode->push_back(std::move(or_label) + ':');
		target_bytecode->emplace_back("NOT");
		target_bytecode->emplace_back("NOT");
	}
}

void Parser::parseAssign() {
	if (current().type == TokenType::Identifier && pos + 1 < token_vec.size() &&
		(token_vec[pos + 1].type == TokenType::Assign ||
			token_vec[pos + 1].type == TokenType::PlusAssign ||
			token_vec[pos + 1].type == TokenType::MinusAssign ||
			token_vec[pos + 1].type == TokenType::StarAssign ||
			token_vec[pos + 1].type == TokenType::SlashAssign ||
			token_vec[pos + 1].type == TokenType::PercentAssign ||
			token_vec[pos + 1].type == TokenType::BAndAssign ||
			token_vec[pos + 1].type == TokenType::BOrAssign ||
			token_vec[pos + 1].type == TokenType::BXorAssign ||
			token_vec[pos + 1].type == TokenType::ShlAssign ||
			token_vec[pos + 1].type == TokenType::ShrAssign)) {

		const std::string& id_name = current().text;
		advance();
		TokenType op = current().type;
		advance();

		if (op == TokenType::Assign) {
			parseAssign();

			VarInfo var = declare_or_getVar(id_name);
			target_bytecode->emplace_back("DUP");

			emitStore(var);
		}
		else {
			VarInfo var = getVar(id_name);
			emitLoad(var);

			parseAssign();
			target_bytecode->push_back(assignType(op));
			target_bytecode->emplace_back("DUP");

			emitStore(var);
		}
	}
	else {
		parseOr();

		TokenType cur = current().type;
		if (cur == TokenType::Assign) {
			if (target_bytecode->empty()) {
				throw std::runtime_error("Lvalue required as left operand of assignment!");
			}

			const char* op_str;
			if (target_bytecode->back() == "GET_INDEX") {
				op_str = "SET_INDEX";
			}
			else if (target_bytecode->back() == "GET_FIELD") {
				op_str = "SET_FIELD";
			}
			else {
				throw std::runtime_error("Lvalue required as left operand of assignment!");
			}
			target_bytecode->pop_back();

			advance();
			parseAssign();
			target_bytecode->emplace_back(op_str);
		}
		else if (cur == TokenType::PlusAssign ||
			cur == TokenType::MinusAssign ||
			cur == TokenType::StarAssign ||
			cur == TokenType::SlashAssign ||
			cur == TokenType::PercentAssign ||
			cur == TokenType::BAndAssign ||
			cur == TokenType::BOrAssign ||
			cur == TokenType::BXorAssign ||
			cur == TokenType::ShlAssign ||
			cur == TokenType::ShrAssign) {

			if (target_bytecode->empty()) {
				throw std::runtime_error("Lvalue required as left operand of assignment!");
			}

			const char* op_str;
			if (target_bytecode->back() == "GET_INDEX") {
				op_str = "SET_INDEX";
			}
			else if (target_bytecode->back() == "GET_FIELD") {
				op_str = "SET_FIELD";
			}
			else {
				throw std::runtime_error("Lvalue required as left operand of assignment!");
			}

			advance();
			target_bytecode->insert(target_bytecode->end() - 1, "DUP2");
			parseAssign();
			target_bytecode->push_back(assignType(cur));
			target_bytecode->emplace_back(op_str);
		}
	}
}

void Parser::parseStatement() {
	TokenType cur = current().type;

	if (cur == TokenType::Print) {
		advance();
		parseAssign();
		expect(TokenType::Semicolon, "Expected semicolon!");
		target_bytecode->emplace_back("PRINT");
	}
	else if (cur == TokenType::Return) {
		if (!in_function) {
			throw std::runtime_error("Return outside of function!");
		}

		advance();
		parseAssign();
		expect(TokenType::Semicolon, "Expected semicolon!");
		target_bytecode->emplace_back("RET");
	}
	else if (cur == TokenType::If) {
		advance();
		expect(TokenType::LParen, "Expected (!");
		parseAssign();
		expect(TokenType::RParen, "Expected )!");

		target_bytecode->emplace_back("JZ ");
		size_t if_else_index = target_bytecode->size() - 1;
		std::string if_number_to_str = std::to_string(if_counter++);

		expect(TokenType::LBrace, "Expected {!");
		parseBlock();
		expect(TokenType::RBrace, "Expected }!");

		target_bytecode->push_back("JMP end_if_" + if_number_to_str);

		bool find_else = false;
		bool find_else_if = false;
		if (current().type == TokenType::Else && pos + 1 < token_vec.size() &&
			token_vec[pos + 1].type == TokenType::If) {
			advance();

			find_else_if = true;
			size_t number_of_else_if = 0;
			(*target_bytecode)[if_else_index] += ("else_if_" + if_number_to_str + "_0");

			while (current().type == TokenType::If) {
				advance();

				std::string number_of_else_if_to_str = std::to_string(number_of_else_if++);
				target_bytecode->push_back("else_if_" + if_number_to_str + '_' +
					number_of_else_if_to_str + ':');

				expect(TokenType::LParen, "Expected (!");
				parseAssign();
				expect(TokenType::RParen, "Expected )!");

				target_bytecode->push_back("JZ end_else_if_" + if_number_to_str + '_' + number_of_else_if_to_str);

				expect(TokenType::LBrace, "Expected {!");
				parseBlock();
				expect(TokenType::RBrace, "Expected }!");

				target_bytecode->push_back("JMP end_if_" + if_number_to_str);

				target_bytecode->push_back("end_else_if_" + if_number_to_str + '_' +
					number_of_else_if_to_str + ':');

				if (current().type == TokenType::Else && pos + 1 < token_vec.size() &&
					token_vec[pos + 1].type == TokenType::If) {
					advance();
				}
				else {
					break;
				}
			}
		}
		if (current().type == TokenType::Else) {
			advance();

			find_else = true;

			if (!find_else_if) (*target_bytecode)[if_else_index] += ("else_" + if_number_to_str);

			target_bytecode->push_back("else_" + if_number_to_str + ':');
			expect(TokenType::LBrace, "Expected {!");
			parseBlock();
			expect(TokenType::RBrace, "Expected }!");
		}

		if (!find_else && !find_else_if) (*target_bytecode)[if_else_index] += ("end_if_" + if_number_to_str);

		target_bytecode->push_back("end_if_" + std::move(if_number_to_str) + ':');
	}
	else if (cur == TokenType::While) {
		advance();

		std::string loop_number_to_str = std::to_string(loop_counter++);
		std::string start_label = "while_" + loop_number_to_str;
		std::string end_label = "end_while_" + std::move(loop_number_to_str);

		loop_stack.push_back({ start_label,end_label });
		target_bytecode->push_back(start_label + ':');

		expect(TokenType::LParen, "Expected (!");
		parseAssign();
		expect(TokenType::RParen, "Expected )!");
		target_bytecode->push_back("JZ " + end_label);

		expect(TokenType::LBrace, "Expected {!");
		parseBlock();
		expect(TokenType::RBrace, "Expected }!");
		target_bytecode->push_back("JMP " + std::move(start_label));

		target_bytecode->push_back(std::move(end_label) + ':');

		loop_stack.pop_back();
	}
	else if (cur == TokenType::For) {
		advance();

		std::string loop_number_to_str = std::to_string(loop_counter++);
		std::string start_label = "for_step_" + loop_number_to_str;
		std::string end_label = "end_for_" + loop_number_to_str;

		loop_stack.push_back({ start_label, end_label });

		expect(TokenType::LParen, "Expected (!");
		if (current().type != TokenType::Semicolon) {
			parseAssign();
			target_bytecode->emplace_back("POP");
		}
		expect(TokenType::Semicolon, "Expected semicolon!");

		target_bytecode->push_back("for_cond_" + loop_number_to_str + ':');
		if (current().type != TokenType::Semicolon) {
			parseAssign();
			target_bytecode->push_back("JZ " + end_label);
		}
		expect(TokenType::Semicolon, "Expected semicolon!");

		std::vector<std::string>* copy_ptr = target_bytecode;
		std::vector<std::string> for_step_vec;
		target_bytecode = &for_step_vec;
		target_bytecode->push_back(start_label + ':');
		if (current().type != TokenType::RParen) {
			parseAssign();
			target_bytecode->emplace_back("POP");
		}
		expect(TokenType::RParen, "Expected )!");
		target_bytecode = copy_ptr;

		expect(TokenType::LBrace, "Expected {!");
		parseBlock();
		expect(TokenType::RBrace, "Expected }!");

		target_bytecode->insert(target_bytecode->end(), for_step_vec.begin(), for_step_vec.end());
		target_bytecode->push_back("JMP for_cond_" + std::move(loop_number_to_str));
		target_bytecode->push_back(std::move(end_label) + ':');

		loop_stack.pop_back();
	}
	else if (cur == TokenType::Break) {
		if (loop_stack.empty()) {
			throw std::runtime_error("Break outside of the loop!");
		}

		advance();
		target_bytecode->push_back("JMP " + loop_stack.back().break_label);
		expect(TokenType::Semicolon, "Expected semicolon!");
	}
	else if (cur == TokenType::Continue) {
		if (loop_stack.empty()) {
			throw std::runtime_error("Continue outside of the loop!");
		}

		advance();
		target_bytecode->push_back("JMP " + loop_stack.back().continue_label);
		expect(TokenType::Semicolon, "Expected semicolon!");
	}
	else {
		parseAssign();
		expect(TokenType::Semicolon, "Expected semicolon!");
		target_bytecode->emplace_back("POP");
	}
}

void Parser::parseBlock() {
	while (current().type != TokenType::RBrace && current().type != TokenType::End)
		parseStatement();
}

void Parser::collectFunctions() {
	size_t depth = 0;
	std::unordered_set<std::string> param_names;
	while (current().type != TokenType::End) {
		TokenType cur = current().type;
		if (cur == TokenType::LBrace) {
			depth++;
			advance();
			continue;
		}
		if (cur == TokenType::RBrace) {
			if (depth == 0) {
				throw std::runtime_error("Unexpected '}'!");
			}
			depth--;
			advance();
			continue;
		}
		if (cur != TokenType::Func) {
			advance();
			continue;
		}

		if (depth != 0) {
			throw std::runtime_error("Function declaration must be at top level!");
		}
		advance();
		const std::string& func_name = current().text;
		expect(TokenType::Identifier, "Expected function name!");

		if (func_table.count(func_name)) throw std::runtime_error("Function " + func_name + " already exists!");
		if (type_table.count(func_name)) throw std::runtime_error("Name '" + func_name + "' is already used by a type!");
		expect(TokenType::LParen, "Expected (!");

		size_t params_counter = 0;
		TokenType cur_in_func = current().type;
		while (cur_in_func == TokenType::Identifier) {
			if (param_names.count(current().text)) throw std::runtime_error("Redefine function parameter!");
			param_names.insert(current().text);

			advance();
			params_counter++;

			if (current().type == TokenType::RParen) break;
			expect(TokenType::Comma, "Expected comma!");
			if (current().type != TokenType::Identifier) {
				throw std::runtime_error("Expected parameter name!");
			}
			cur_in_func = current().type;
		}
		expect(TokenType::RParen, "Expected )!");

		func_table.emplace(func_name, FuncInfo{ params_counter });
		param_names.clear();
	}
	pos = 0;
}

void Parser::collectTypes() {
	size_t depth = 0;
	while (current().type != TokenType::End) {
		TokenType cur = current().type;
		if (cur == TokenType::LBrace) {
			depth++;
			advance();
			continue;
		}
		if (cur == TokenType::RBrace) {
			if (depth == 0) {
				throw std::runtime_error("Unexpected '}'!");
			}
			depth--;
			advance();
			continue;
		}
		if (cur != TokenType::Struct) {
			advance();
			continue;
		}

		if (depth != 0) {
			throw std::runtime_error("Struct declaration must be at top level!");
		}
		advance();
		const std::string& type_name = current().text;
		expect(TokenType::Identifier, "Expected type name!");

		if (type_table.count(type_name)) {
			throw std::runtime_error("Redefine type: " + type_name);
		}
		if (type_infos.size() >= static_cast<size_t>(UINT16_MAX)) {
			throw std::runtime_error("Types limit exceeded!");
		}

		expect(TokenType::LBrace, "Expected {!");

		TypeInfo info;
		info.name = type_name;
		info.kind = TypeKind::Struct;

		TokenType cur_in_type_decl = current().type;
		while (cur_in_type_decl != TokenType::RBrace && cur_in_type_decl != TokenType::End) {
			if (cur_in_type_decl == TokenType::Func) {
				throw std::runtime_error("Struct cannot have methods!");
			}

			const std::string& field_name = current().text;
			expect(TokenType::Identifier, "Expected field name!");
			expect(TokenType::Semicolon, "Expected semicolon after field name!");

			uint16_t index = internField(field_name);
			if (auto it = info.name_to_slots.find(index); it != info.name_to_slots.end()) {
				throw std::runtime_error("Duplicate field '" + field_name + "' in struct '" + type_name + "'!");
			}
			info.name_to_slots.emplace(index, static_cast<uint16_t>(info.names.size()));
			info.names.push_back(field_name);
			cur_in_type_decl = current().type;
		}
		expect(TokenType::RBrace, "Expected }!");

		type_table.emplace(type_name, static_cast<uint16_t>(type_infos.size()));
		type_infos.push_back(std::move(info));
	}
	pos = 0;
}

void Parser::skipTypeDecl() {
	advance();
	expect(TokenType::Identifier, "Expected type name!");
	expect(TokenType::LBrace, "Expected {!");
	while (current().type != TokenType::RBrace && current().type != TokenType::End) {
		advance();
	}
	expect(TokenType::RBrace, "Expected }!");
}

void Parser::parseFunctionDecl() {
	in_function = true;

	advance();
	const std::string& func_name = current().text;

	expect(TokenType::Identifier, "Expected function name!");

	target_bytecode = &func_bytecode;
	target_bytecode->push_back(func_name + ':');

	expect(TokenType::LParen, "Expected (!");
	size_t params_size = func_table.at(func_name).params_counter;
	for (size_t i = 0; i < params_size; i++) {
		const std::string& param_name = current().text;
		if (func_table.count(param_name)) {
			throw std::runtime_error("Name '" + param_name + "' is already used by a function!");
		}
		if (type_table.count(param_name)) {
			throw std::runtime_error("Name '" + param_name + "' is already used by a type!");
		}
		local_symbol_table.emplace(param_name, next_free_local_address++);
		advance();
		if (i + 1 < params_size) expect(TokenType::Comma, "Expected comma!");
	}
	expect(TokenType::RParen, "Expected )!");

	size_t counter_index = target_bytecode->size();
	target_bytecode->emplace_back("PUSH 0");
	target_bytecode->emplace_back("ENTER");

	for (size_t i = params_size; i > 0; i--) {
		emitStore(VarInfo{ i - 1,true });
	}

	expect(TokenType::LBrace, "Expected {!");
	parseBlock();
	expect(TokenType::RBrace, "Expected }!");
	(*target_bytecode)[counter_index] = "PUSH " +
		std::to_string(next_free_local_address);

	if (target_bytecode->empty() || target_bytecode->back() != "RET") {
		target_bytecode->emplace_back("PUSH 0");
		target_bytecode->emplace_back("RET");
	}
	target_bytecode = &main_bytecode;

	next_free_local_address = 0;
	local_symbol_table.clear();
	in_function = false;
}

void Parser::parse() {
	collectTypes();
	collectFunctions();

	while (current().type != TokenType::End) {
		if (current().type == TokenType::Func) parseFunctionDecl();
		else if (current().type == TokenType::Struct) skipTypeDecl();
		else parseStatement();
	}

	main_bytecode.emplace_back("HALT");
	final_bytecode = std::move(main_bytecode);
	final_bytecode.insert(final_bytecode.end(), func_bytecode.begin(), func_bytecode.end());
}

const std::vector<TypeInfo>& Parser::getTypes() const {
	return type_infos;
}

const std::vector<std::string>& Parser::getFieldNames() const {
	return field_names;
}

const std::vector<std::string>& Parser::getBytecode() const {
	return final_bytecode;
}

std::string Parser::assignType(TokenType op) {
	switch (op) {
	case TokenType::PlusAssign:
		return "ADD";
	case TokenType::MinusAssign:
		return "SUB";
	case TokenType::StarAssign:
		return "MUL";
	case TokenType::SlashAssign:
		return "DIV";
	case TokenType::PercentAssign:
		return "MOD";
	case TokenType::BAndAssign:
		return "BAND";
	case TokenType::BOrAssign:
		return "BOR";
	case TokenType::BXorAssign:
		return "BXOR";
	case TokenType::ShlAssign:
		return "SHL";
	case TokenType::ShrAssign:
		return "SHR";
	default:
		throw std::runtime_error("Unknown symbol!");
	}
}