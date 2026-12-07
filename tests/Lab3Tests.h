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
	static void progression();
	static void startingAbilities();
	static void savePhases();
	static void eventLogs();
	template<class Output>
	static void loggedSession(const std::string& prefix);
	static std::string descriptions(const std::vector<GameEvent>& events);
	static int occurrences(const std::string& text, const std::string& fragment);
	static void complete(GameState& state);
	static std::string read(const std::string& path);
	static void write(const std::string& path, const std::string& data);
	static void replace(std::string& data, const std::string& from, const std::string& to);
	template<class Source>
	static std::string snapshot(const Game<Source>& game) {
		return SaveSystem::encode(Source::Mode, game.source_.count(), game.level_, game.source_.data(), *game.state_);
	}
};
