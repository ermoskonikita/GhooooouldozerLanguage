#pragma once
#include <string>

enum class TokenType {
	Number,
	Double,
	Char,
	True,
	False,
	String,
	IntCast,DoubleCast,CharCast,StringCast,BoolCast,
	Plus,Minus,Star,Slash,Percent,
	PlusPlus, MinusMinus,
	Assign, PlusAssign, MinusAssign, StarAssign, SlashAssign, PercentAssign, ShlAssign, ShrAssign,
	BAndAssign, BOrAssign, BXorAssign,
	Less, Greater, Equal,
	LessEqual, GreaterEqual, NotEqual,
	And,Or,Not,
	BAnd,BOr,BXor,BNot,
	Shl,Shr,
	LParen,RParen,
	LBracket,RBracket,
	LBrace,RBrace,
	Semicolon,
	Dot,
	Comma,
	Print,
	Input,
	InputChar,
	InputStr,
	Length,
	Copy,
	Func,
	Return,
	If,
	Else,
	While,
	For,
	Break,Continue,
	Identifier,
	Struct,	
	End
};

struct Token {
	TokenType type;
	std::string text;
};