#include "Lexer.h"
#include <stdexcept>
#include <cctype>

Lexer::Lexer(std::string str) : src(std::move(str)),pos(0) {
	keywords.emplace("print",TokenType::Print);
	keywords.emplace("input", TokenType::Input);
	keywords.emplace("input_char", TokenType::InputChar);
	keywords.emplace("input_str", TokenType::InputStr);
	keywords.emplace("length", TokenType::Length);
	keywords.emplace("func",TokenType::Func);
	keywords.emplace("return", TokenType::Return);
	keywords.emplace("if", TokenType::If);
	keywords.emplace("else", TokenType::Else);
	keywords.emplace("while", TokenType::While);
	keywords.emplace("for", TokenType::For);
	keywords.emplace("break", TokenType::Break);
	keywords.emplace("continue", TokenType::Continue);
	keywords.emplace("array", TokenType::Array);
	keywords.emplace("true", TokenType::True);
	keywords.emplace("false", TokenType::False);
}

Token Lexer::GetNextToken() {
	Token t;

	while (pos < src.size()) {
		if (std::isspace(static_cast<unsigned char>(src[pos]))) pos++;
		else if (src[pos] == '/' && pos + 1 < src.size() && src[pos + 1] == '/') {
			pos += 2;
			while (pos < src.size() && src[pos] != '\n') pos++;
		}
		else break;
	}

	if (pos == src.size()) {
		t.type = TokenType::End;
		return t;
	}

	if (std::isdigit(static_cast<unsigned char>(src[pos]))) {
		size_t start_pos = pos;
		while (pos < src.size() && std::isdigit(static_cast<unsigned char>(src[pos]))) pos++;
		if (pos < src.size() && src[pos] == '.') {
			pos++;
			if (pos >= src.size() || !std::isdigit(static_cast<unsigned char>(src[pos]))) {
				throw std::runtime_error("Invalid floating-point number!");
			}
			t.type = TokenType::Double;
			while (pos < src.size() && std::isdigit(static_cast<unsigned char>(src[pos]))) pos++;
		}
		else {
			t.type = TokenType::Number;
		}

		t.text = src.substr(start_pos, pos - start_pos);
		
	}
	else if (std::isalpha(static_cast<unsigned char>(src[pos])) || src[pos] == '_') {
		size_t start_pos = pos;
		while (pos < src.size() && (std::isalnum(static_cast<unsigned char>(src[pos])) ||
			src[pos] == '_')) pos++;
		t.text = src.substr(start_pos, pos - start_pos);

		if (auto it = keywords.find(t.text);it != keywords.end()) t.type = it->second;
		else t.type = TokenType::Identifier;
	}
	else if (src[pos] == '"') {
		pos++;
		size_t start_pos = pos;
		while (pos < src.size() && src[pos] != '"') {
			if (src[pos] == '\\' && pos + 1 < src.size() 
				&& (src[pos + 1] == 'n' ||
					src[pos + 1] == 't' ||
					src[pos + 1] == '0' ||
					src[pos + 1] == '\'' ||
					src[pos + 1] == '"' ||
					src[pos + 1] == '\\')) {

				char c = src[pos + 1];
				t.text += src.substr(start_pos, pos - start_pos);

				if (c == 'n') t.text.push_back('\n');
				else if(c == 't') t.text.push_back('\t');
				else if (c == '0') t.text.push_back('\0');
				else if (c == '\'') t.text.push_back('\'');
				else if(c == '"') t.text.push_back('\"');
				else t.text.push_back('\\');

				pos += 2;
				start_pos = pos;
			}
			else pos++;
		}

		t.text += src.substr(start_pos, pos - start_pos);

		if (pos == src.size()) throw std::runtime_error(std::string("\" are missing!"));
		else pos++;

		t.type = TokenType::String;
	}
	else if (src[pos] == '\'') {
		pos++;

		if (pos == src.size()) {
			throw std::runtime_error(std::string("\' are missing!"));
		}

		if (src[pos] == '\\') {
			pos++;
			if (pos == src.size()) {
				throw std::runtime_error(std::string("\' are missing!"));
			}

			if (src[pos] == 'n') t.text.push_back('\n');
			else if (src[pos] == 't') t.text.push_back('\t');
			else if (src[pos] == '0') t.text.push_back('\0');
			else if (src[pos] == '\'') t.text.push_back('\'');
			else if (src[pos] == '"') t.text.push_back('"');
			else if (src[pos] == '\\') t.text.push_back('\\');
			else {
				throw std::runtime_error("Unknown escape sequence in char!");
			}
		}
		else t.text.push_back(src[pos]);

		pos++;
		if (pos == src.size() || src[pos] != '\'') {
			throw std::runtime_error(std::string("\' are missing!"));
		}
		else pos++;

		t.type = TokenType::Char;
	}
	else {
		char current = src[pos++];
		t.text.push_back(current);
		switch (current) {
		case '+': {
			if (pos < src.size() && src[pos] == '+') {
				pos++;
				t.text.push_back('+');
				t.type = TokenType::PlusPlus;
			}
			else if (pos < src.size() && src[pos] == '=') {
				pos++;
				t.text.push_back('=');
				t.type = TokenType::PlusAssign;
			}
			else {
				t.type = TokenType::Plus;
			}
			break;
		}
		case '-': {
			if (pos < src.size() && src[pos] == '-') {
				pos++;
				t.text.push_back('-');
				t.type = TokenType::MinusMinus;
			}
			else if (pos < src.size() && src[pos] == '=') {
				pos++;
				t.text.push_back('=');
				t.type = TokenType::MinusAssign;
			}
			else t.type = TokenType::Minus;
			break;
		}
		case '*': {
			if (pos < src.size() && src[pos] == '=') {
				pos++;
				t.text.push_back('=');
				t.type = TokenType::StarAssign;
			}
			else t.type = TokenType::Star;
			break;
		}
		case '/': {
			if (pos < src.size() && src[pos] == '=') {
				pos++;
				t.text.push_back('=');
				t.type = TokenType::SlashAssign;
			}
			else t.type = TokenType::Slash;
			break;
		}
		case '%': {
			if (pos < src.size() && src[pos] == '=') {
				pos++;
				t.text.push_back('=');
				t.type = TokenType::PercentAssign;
			}
			else t.type = TokenType::Percent;
			break;
		}
		case '=': {
			if (pos < src.size() && src[pos] == '=') {
				pos++;
				t.text.push_back('=');
				t.type = TokenType::Equal;
			}
			else t.type = TokenType::Assign;
			break;
		}
		case '<': {
			t.type = TokenType::Less;

			if (pos < src.size()) {
				if (src[pos] == '=') {
					pos++;
					t.text.push_back('=');
					t.type = TokenType::LessEqual;
				}
				else if (src[pos] == '<') {
					pos++;
					t.text.push_back('<');
					if (pos < src.size() && src[pos] == '=') {
						pos++;
						t.text.push_back('=');
						t.type = TokenType::ShlAssign;
					}
					else t.type = TokenType::Shl;
				}
			}
			break;
		}
		case '>':
		{
			t.type = TokenType::Greater;

			if (pos < src.size()) {
				if (src[pos] == '=') {
					pos++;
					t.text.push_back('=');
					t.type = TokenType::GreaterEqual;
				}
				else if (src[pos] == '>') {
					pos++;
					t.text.push_back('>');
					if (pos < src.size() && src[pos] == '=') {
						pos++;
						t.text.push_back('=');
						t.type = TokenType::ShrAssign;
					}
					else t.type = TokenType::Shr;
				}
			}
			break;
		}
		case '&': {
			if (pos < src.size() && src[pos] == '&') {
				pos++;
				t.text.push_back('&');
				t.type = TokenType::And;
			}
			else if (pos < src.size() && src[pos] == '=') {
				pos++;
				t.text.push_back('=');
				t.type = TokenType::BAndAssign;
			}
			else t.type = TokenType::BAnd;
			break;
		}
		case '|': {
			if (pos < src.size() && this->src[pos] == '|') {
				pos++;
				t.type = TokenType::Or;
				t.text += '|';
			}
			else if (pos < src.size() && src[pos] == '=') {
				pos++;
				t.text.push_back('=');
				t.type = TokenType::BOrAssign;
			}
			else t.type = TokenType::BOr;
			break;
		}
		case '!': {
			if (pos < src.size() && this->src[pos] == '=') {
				pos++;
				t.text.push_back('=');
				t.type = TokenType::NotEqual;
			}
			else t.type = TokenType::Not;
			break;
		}
		case '^': {
			if (pos < src.size() && src[pos] == '=') {
				pos++;
				t.text.push_back('=');
				t.type = TokenType::BXorAssign;
			}
			else t.type = TokenType::BXor;
			break;
		}
		case '~':t.type = TokenType::BNot; break;
		case '(':t.type = TokenType::LParen; break;
		case ')':t.type = TokenType::RParen; break;
		case '[':t.type = TokenType::LBracket; break;
		case ']':t.type = TokenType::RBracket; break;
		case '{':t.type = TokenType::LBrace; break;
		case '}':t.type = TokenType::RBrace; break;
		case ',':t.type = TokenType::Comma; break;
		case ';':t.type = TokenType::Semicolon; break;
		default: throw std::runtime_error(std::string("Unknown symbol: ") + current); break;
		}
	}
	
	return t;
}

std::vector<Token> Lexer::tokenize() {
	std::vector<Token> token_vec;
	while (pos < src.size()) {
		token_vec.push_back(GetNextToken());
	}
	if (token_vec.empty() || token_vec.back().type != TokenType::End) {
		Token token;
		token.type = TokenType::End;
		token_vec.push_back(std::move(token));
	}
	return token_vec;
}