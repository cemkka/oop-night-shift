#pragma once
#include "Game.h"

class Lab3Tests {
public:
	static void run();
private:
	static void levels();
	static void transfer();
	static void controls();
	static void saves();
	static void corruptSaves();
	static void appearance();
	static void logs();
	static void console();
	static void complete(GameState& state);
	static std::string read(const std::string& path);
	static void write(const std::string& path, const std::string& data);
	static void replace(std::string& data, const std::string& from, const std::string& to);
	template<class Source>
	static std::string snapshot(const Game<Source>& game) {
		return SaveSystem::encode(Source::Mode, game.source_.count(), game.level_, game.source_.data(), *game.state_);
	}
};
