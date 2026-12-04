#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include "Token.h"

class Lexer {
private:
	std::string src;
	size_t pos = 0;

	Token GetNextToken();
public:
	Lexer(std::string str);
	std::vector<Token> tokenize();
};