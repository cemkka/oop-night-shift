#pragma once
#include "GameState.h"
#include <istream>
#include <ostream>

class SaveSystem {
public:
	static constexpr int Version = 1;
	static constexpr int MaximumRobots = 100000;
	static constexpr std::size_t MaximumFileSize = 16 * 1024 * 1024;
	std::string mode;
	int count = 0;
	int level = 1;
	std::string strategy;
	std::unique_ptr<GameState> state;
	static SaveSystem read(const std::string& path);
	static void write(const std::string& path, const std::string& mode, int count, int level,
		const std::string& strategy, const GameState& state);
	static std::string encode(const std::string& mode, int count, int level, const std::string& strategy, const GameState& state);
private:
	static int number(std::istream& stream, int minimum, int maximum);
	static std::string word(std::istream& stream);
	static void expect(std::istream& stream, const std::string& label);
	static void writeStatus(std::ostream& stream, const Status& status);
	static std::unique_ptr<Status> readStatus(std::istream& stream, int robotCount, bool cell);
	static void writeRobot(std::ostream& stream, const Robot& robot);
	static Robot readRobot(std::istream& stream, int id, int robotCount);
	static SaveSystem decode(std::istream& stream);
	static void validate(const GameState& state);
};
