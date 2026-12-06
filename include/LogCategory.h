#pragma once

class LogCategory {
public:
	enum Value { Program = 1, Game = 2, ProgramError = 4, GameError = 8 };
	static constexpr unsigned All = Program | Game | ProgramError | GameError;
	static const char* name(Value category) {
		switch (category) {
		case Program: return "program";
		case Game: return "game";
		case ProgramError: return "program_error";
		case GameError: return "game_error";
		}
		return "unknown";
	}
};
