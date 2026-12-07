#pragma once
#include <string>

class GameEvent {
public:
	std::string description;
	bool error = false;
	static std::string position(int row, int column) {
		return "(" + std::to_string(row) + "," + std::to_string(column) + ")";
	}
};
