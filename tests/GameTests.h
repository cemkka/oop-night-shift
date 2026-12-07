#pragma once
#include "GameState.h"
#include "ConsoleApplication.h"

class TestSuite {
public:
	static void run();
private:
	static Game<FixedLevels> create(bool statuses = true);
	static bool send(Game<FixedLevels>& state, const std::string& line);
	static void ownership();
	static void playerAbilities();
	static void commandsAndRewards();
	static void enemies();
	static void streams();
	static void attacks();
	static void statuses();
	static void cells();
	static void endings();
	static void inventoryOwnership();
	static void inventoryResources();
	static void inventoryBoost();
	static void inventoryMenu();
	static void displayModes();
	static void displayCommand();
	static void slowingTurns();
	static void burningExperience();
	static std::string runGame(Game<FixedLevels>& game, const std::string& input);
};
