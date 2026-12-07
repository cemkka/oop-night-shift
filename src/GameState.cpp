#include "GameState.h"
#include "EnemyController.h"
#include <limits>
#include <stdexcept>
#include <iterator>

GameState::GameState(bool populateStatuses)
	: field_(MapRows, MapColumns, populateStatuses), factory_(field_, 6, 6, FactoryPeriod),
	menu_(field_), inventoryMenu_(field_) {
	field_.setTerrain(3, 4, false);
	field_.setTerrain(3, 5, false);
	field_.setTerrain(1, 3, true, Cell::SlowMovementCost);
	field_.setTerrain(2, 3, true, Cell::SlowMovementCost);
	field_.setTerrain(5, 4, true, Cell::SlowMovementCost);
	field_.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	field_.addRobot(Robot(Robot::Side::Friendly, AllyHealth, AllyAttack, AllySpeed, AllyVision), 2, 1);
	field_.addRobot(Robot(Robot::Side::Enemy, EnemyHealth, EnemyAttack, EnemySpeed, EnemyVision), 2, 6);
	field_.addRobot(Robot(Robot::Side::Enemy, EnemyHealth, EnemyAttack, EnemySpeed, EnemyVision), 5, 7);
	field_.beginTurn(Robot::PlayerId);
	field_.remember(Robot::PlayerId);
	field_.takeEvents();
}

const Field& GameState::field() const { return field_; }

const RobotFactory& GameState::factory() const { return factory_; }

int GameState::turn() const { return turn_; }

bool GameState::lost() const { return !field_.robot(Robot::PlayerId).alive(); }

bool GameState::won() const { return !lost() && !factory_.active() && !field_.hasEnemies(); }

bool GameState::step(int id, int row, int column) {
	if (!field_.contains(row, column) || !field_.cell(row, column).passable()) {
		if (id == Robot::PlayerId) {
			actionFailed_ = true;
			message_ = "Путь закрыт.";
			field_.recordEvent("move robot=" + std::to_string(id) + " to=" + GameEvent::position(row, column) + " refused: path blocked", true);
		}
		return false;
	}
	int target = field_.cell(row, column).robotId();
	bool success;
	if (target != Robot::NoRobotId) {
		success = field_.interact(id, target);
		if (id == Robot::PlayerId) {
			if (!success) {
				message_ = "Взаимодействие невозможно: проверьте энергию, очки и здоровье цели.";
			} else if (field_.robot(target).side() == field_.robot(id).side()) {
				message_ = "Гид отремонтирован.";
			} else if (field_.robot(target).alive()) {
				message_ = "Экспонат повреждён.";
			} else {
				message_ = "Экспонат обезврежен. Получен опыт.";
			}
		} else if (success && target == Robot::PlayerId) {
			message_ = field_.robot(id).side() == Robot::Side::Friendly ? "Гид отремонтировал смотрителя." : "Экспонат атаковал смотрителя.";
		}
	} else {
		success = field_.move(id, row, column);
		if (id == Robot::PlayerId) {
			message_ = success ? "Смотритель переместился." : "Шаг невозможен: проверьте очки движения и замедление.";
		}
	}
	if (id == Robot::PlayerId) { actionFailed_ = !success; }
	if (id == Robot::PlayerId && success) {
		field_.remember(Robot::PlayerId);
	}
	return success;
}

void GameState::computerTurn() {
	const int rowOffsets[] = {-1, 1, 0, 0};
	const int columnOffsets[] = {0, 0, -1, 1};
	static_assert(std::size(rowOffsets) == std::size(columnOffsets));
	int count = field_.robotCount();
	for (int id = 0; id < count && !lost(); ++id) {
		if (id == Robot::PlayerId || !field_.robot(id).alive()) {
			continue;
		}
		field_.beginTurn(id);
		EnemyController::useAbilities(field_, id);
		while (field_.robot(id).remainingMovement() > 0 && !lost()) {
			if (!field_.visible(id, field_.row(Robot::PlayerId), field_.column(Robot::PlayerId))) {
				break;
			}
			int distance = field_.distanceTo(id, field_.row(Robot::PlayerId), field_.column(Robot::PlayerId));
			if (distance == Field::NeighborDistance) {
				if (!step(id, field_.row(Robot::PlayerId), field_.column(Robot::PlayerId))) {
					break;
				}
				continue;
			}

			if (field_.robot(id).side() == Robot::Side::Friendly) {
				break;
			}
			bool moved = false;
			for (std::size_t direction = 0; direction < std::size(rowOffsets); ++direction) {
				int row = field_.row(id) + rowOffsets[direction];
				int column = field_.column(id) + columnOffsets[direction];
				if (!field_.free(row, column)) {
					continue;
				}
				int nextDistance = field_.distanceTo(Robot::PlayerId, row, column);
				if (nextDistance < distance && step(id, row, column)) {
					moved = true;
					break;
				}
			}
			if (!moved) {
				break;
			}
		}
		field_.endTurn(id);
	}
}

void GameState::finishTurn() {
	if (turn_ == std::numeric_limits<int>::max()) { throw std::runtime_error("Turn counter exhausted"); }
	field_.endTurn(Robot::PlayerId);
	computerTurn();
	if (lost()) {
		return;
	}

	for (int id = 0; id < field_.robotCount(); ++id) {
		field_.finishTurn(id);
	}
	if (lost()) {
		return;
	}
	factory_.advance();
	field_.beginTurn(Robot::PlayerId);
	++turn_;
	field_.recordEvent("turn=" + std::to_string(turn_));
	field_.remember(Robot::PlayerId);
	menu_.offerRewards();
}

bool GameState::command(const Command& input) {
	field_.takeEvents();
	actionFailed_ = false;
	if (input.kind == Command::Kind::Menu) {
		return false;
	}
	if (lost() || (won() && !menu_.rewardsPending())) {
		return false;
	}
	if (input.kind == Command::Kind::Display) {
		switch (displayMode_) {
		case DisplayMode::Standard: displayMode_ = DisplayMode::Enemies; break;
		case DisplayMode::Enemies: displayMode_ = DisplayMode::Impassable; break;
		case DisplayMode::Impassable: displayMode_ = DisplayMode::Statuses; break;
		case DisplayMode::Statuses: displayMode_ = DisplayMode::Standard; break;
		}
		message_ = "Режим карты переключён.";
		return completeCommand();
	}
	if (input.kind == Command::Kind::Cancel) {
		menu_.cancel();
		inventoryMenu_.cancel();
		message_ = "Выбор отменён; обязательная награда остаётся доступной.";
		return completeCommand();
	}
	if (menu_.active()) {
		menu_.handle(input, message_);
		actionFailed_ = menu_.failed();
		if (endTurnPending_ && !menu_.active()) {
			endTurnPending_ = false;
			finishTurn();
		}
		return completeCommand();
	}
	if (inventoryMenu_.active()) {
		inventoryMenu_.handle(input, message_);
		actionFailed_ = inventoryMenu_.failed();
		return completeCommand();
	}
	if (input.kind == Command::Kind::Inventory) {
		inventoryMenu_.open();
		message_ = "Выберите предмет.";
		return completeCommand();
	}
	if (input.kind == Command::Kind::Ability) {
		menu_.startUse();
		message_ = "Выберите способность.";
		return completeCommand();
	}
	if (input.kind == Command::Kind::EndTurn) {
		message_ = "Ход завершён.";
		finishTurn();
		return completeCommand();
	}
	if (input.kind == Command::Kind::Shutdown) {
		if (!factory_.active() || !factory_.adjacent(field_.row(Robot::PlayerId), field_.column(Robot::PlayerId))) {
			actionFailed_ = true;
			message_ = "Нужен действующий станок в соседней клетке.";
		} else if (field_.spendMovement(Robot::PlayerId, ShutdownCost)) {
			factory_.disable(field_.row(Robot::PlayerId), field_.column(Robot::PlayerId));
			message_ = "Реставрационный станок отключён.";
		} else {
			actionFailed_ = true;
			message_ = "Недостаточно очков движения для отключения станка.";
		}
	} else if (input.kind == Command::Kind::Up || input.kind == Command::Kind::Down || input.kind == Command::Kind::Left || input.kind == Command::Kind::Right) {
		int row = field_.row(Robot::PlayerId);
		int column = field_.column(Robot::PlayerId);
		switch (input.kind) {
		case Command::Kind::Up:
			--row;
			break;
		case Command::Kind::Down:
			++row;
			break;
		case Command::Kind::Left:
			--column;
			break;
		case Command::Kind::Right:
			++column;
			break;
		default: break;
		}
		step(Robot::PlayerId, row, column);
	} else {
		actionFailed_ = true;
		message_ = "Неизвестная команда. Используйте английскую раскладку.";
	}
	if (actionFailed_ && !field_.hasErrorEvent()) { field_.recordEvent("invalid action robot=0: " + message_, true); }
	if (menu_.offerRewards()) {
		endTurnPending_ = !won() && field_.robot(Robot::PlayerId).remainingMovement() == 0;
	} else if (!won() && field_.robot(Robot::PlayerId).remainingMovement() == 0) {
		finishTurn();
	}
	return completeCommand();
}

GameState::GameState(int rows, int columns, int factoryRow, int factoryColumn, int period)
	: field_(rows, columns, false), factory_(field_, factoryRow, factoryColumn, period),
	menu_(field_), inventoryMenu_(field_) {}

bool GameState::selecting() const { return menu_.active() || inventoryMenu_.active(); }
std::string GameState::prompt() const { return menu_.active() ? menu_.prompt() : inventoryMenu_.active() ? inventoryMenu_.prompt() : ""; }
const std::string& GameState::message() const { return message_; }
DisplayMode GameState::displayMode() const { return displayMode_; }

bool GameState::actionFailed() const { return actionFailed_; }

std::vector<GameEvent> GameState::takeEvents() { return field_.takeEvents(); }

bool GameState::completeCommand() {
	if (actionFailed_ && !field_.hasErrorEvent()) { field_.recordEvent("invalid action robot=0: " + message_, true); }
	return true;
}
