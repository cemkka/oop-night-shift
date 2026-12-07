#pragma once
#include "DisplayMode.h"
#include "RobotFactory.h"
#include "AbilityMenu.h"
#include "InventoryMenu.h"
#include "Command.h"
#include <string>

class GameState {
public:
	explicit GameState(bool populateStatuses = true);
	bool command(const Command& input);
	bool won() const;
	bool lost() const;
	bool selecting() const;
	bool actionFailed() const;
	std::vector<GameEvent> takeEvents();
	std::string prompt() const;
	const std::string& message() const;
	DisplayMode displayMode() const;
	GameState(int rows, int columns, int factoryRow, int factoryColumn, int period);
	const Field& field() const;
	const RobotFactory& factory() const;
	int turn() const;
private:
	template<class> friend class Game;
	static constexpr int MapRows = 10;
	static constexpr int MapColumns = 10;
	static constexpr int FactoryPeriod = 5;
	static constexpr int AllyHealth = 80;
	static constexpr int AllyAttack = 15;
	static constexpr int AllySpeed = 1;
	static constexpr int AllyVision = 4;
	static constexpr int EnemyHealth = 40;
	static constexpr int EnemyAttack = 6;
	static constexpr int EnemySpeed = 1;
	static constexpr int EnemyVision = 12;
	static constexpr int FirstTurn = 1;
	static constexpr int ShutdownCost = 1;

	friend class TestSuite;
	friend class Lab3Tests;
	friend class SaveSystem;
	friend class LevelBuilder;
	Field field_;
	RobotFactory factory_;
	AbilityMenu menu_;
	InventoryMenu inventoryMenu_;
	DisplayMode displayMode_ = DisplayMode::Standard;
	int turn_ = FirstTurn;
	bool endTurnPending_ = false;
	bool actionFailed_ = false;
	std::string message_ = "Отключите станок и обезвредьте все взбунтовавшиеся экспонаты.";
	bool step(int id, int row, int column);
	void computerTurn();
	void finishTurn();
	bool completeCommand();
};
