#include "Lexer.h"
#include <stdexcept>
#include <cctype>

static const std::unordered_map<std::string_view, TokenType> keywords = {
	{ "print", TokenType::Print },
	{ "input", TokenType::Input },
	{ "input_char", TokenType::InputChar },
	{ "input_str", TokenType::InputStr },
	{ "int", TokenType::IntCast },
	{ "double", TokenType::DoubleCast },
	{ "char", TokenType::CharCast },
	{ "string", TokenType::StringCast },
	{ "bool", TokenType::BoolCast },
	{ "struct", TokenType::Struct },
	{ "length", TokenType::Length },
	{ "copy", TokenType::Copy },
	{ "deep_copy", TokenType::DeepCopy },
	{ "func", TokenType::Func },
	{ "return", TokenType::Return },
	{ "if", TokenType::If },
	{ "else", TokenType::Else },
	{ "while", TokenType::While },
	{ "for", TokenType::For },
	{ "break", TokenType::Break },
	{ "continue", TokenType::Continue },
	{ "true", TokenType::True },
	{ "false", TokenType::False }
};

Lexer::Lexer(std::string str) : src(std::move(str)),pos(0) {}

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
		case '.':t.type = TokenType::Dot; break;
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