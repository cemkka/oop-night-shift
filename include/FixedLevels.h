#pragma once
#include "LevelBuilder.h"
#include <istream>

class FixedLevels {
public:
	explicit FixedLevels(const std::string& path = "config/levels.txt");
	static constexpr const char* Mode = "fixed";
	int count() const;
	std::unique_ptr<GameState> create(int level);
	std::string data() const;
	static FixedLevels restore(const std::string& data, int count);
private:
	explicit FixedLevels(std::istream& stream);
	std::vector<std::vector<std::string>> layouts_;
	void parse(std::istream& stream);
};
