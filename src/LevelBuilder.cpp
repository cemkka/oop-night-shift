#include "LevelBuilder.h"
#include "abilities/Healing.h"
#include "abilities/Teleportation.h"
#include "statuses/Slowing.h"
#include "statuses/Overload.h"
#include "statuses/Burning.h"
#include "statuses/Shield.h"
#include "statuses/ItemGrant.h"
#include <algorithm>
#include <queue>
#include <iterator>
#include <stdexcept>

bool LevelBuilder::connected(const std::vector<std::string>& layout) {
	const int rows = static_cast<int>(layout.size()), columns = static_cast<int>(layout.front().size());
	std::vector<std::vector<bool>> visited(rows, std::vector<bool>(columns));
	std::queue<std::pair<int, int>> queue;
	int total = 0;
	for (int row = 0; row < rows; ++row) {
		for (int column = 0; column < columns; ++column) {
			if (layout[row][column] != '#' && layout[row][column] != 'F' && layout[row][column] != 'G') {
				++total;
				if (layout[row][column] == 'P') { queue.emplace(row, column); visited[row][column] = true; }
			}
		}
	}
	const int dr[] = {-1, 1, 0, 0}, dc[] = {0, 0, -1, 1};
	int reached = 0;
	bool factoryReachable = false;
	while (!queue.empty()) {
		auto position = queue.front(); queue.pop(); ++reached;
		for (std::size_t direction = 0; direction < std::size(dr); ++direction) {
			int row = position.first + dr[direction], column = position.second + dc[direction];
			if (row < 0 || column < 0 || row >= rows || column >= columns) { continue; }
			if (layout[row][column] == 'F') { factoryReachable = true; }
			if (!visited[row][column] && layout[row][column] != '#' && layout[row][column] != 'F' && layout[row][column] != 'G') {
				visited[row][column] = true; queue.emplace(row, column);
			}
		}
	}
	return reached == total && reached > 1 && factoryReachable;
}

std::unique_ptr<GameState> LevelBuilder::fixed(const std::vector<std::string>& layout) {
	if (layout.size() < Field::MinSize || layout.size() > Field::MaxSize || layout.front().size() < Field::MinSize || layout.front().size() > Field::MaxSize) {
		throw std::runtime_error("Invalid layout dimensions");
	}
	int rows = static_cast<int>(layout.size()), columns = static_cast<int>(layout.front().size());
	int factoryRow = -1, factoryColumn = -1, factoryCells = 0, players = 0;
	const std::string symbols = "#.~PGETFlobhi";
	for (int row = 0; row < rows; ++row) {
		if (static_cast<int>(layout[row].size()) != columns) { throw std::runtime_error("Invalid layout row"); }
		for (int column = 0; column < columns; ++column) {
			char value = layout[row][column];
			if (symbols.find(value) == std::string::npos) { throw std::runtime_error("Unknown layout symbol"); }
			if ((row == 0 || column == 0 || row == rows - 1 || column == columns - 1) && value != '#') {
				throw std::runtime_error("Level boundary must be closed");
			}
			if (value == 'P') { ++players; }
			if (value == 'F') {
				if (factoryCells++ == 0) { factoryRow = row; factoryColumn = column; }
			}
		}
	}
	if (players != 1 || factoryCells != RobotFactory::Size * RobotFactory::Size
		|| factoryRow + RobotFactory::Size >= rows || factoryColumn + RobotFactory::Size >= columns) {
		throw std::runtime_error("Invalid player or factory");
	}
	for (int row = factoryRow; row < factoryRow + RobotFactory::Size; ++row) {
		for (int column = factoryColumn; column < factoryColumn + RobotFactory::Size; ++column) {
			if (layout[row][column] != 'F') { throw std::runtime_error("Factory must be a square"); }
		}
	}
	if (!connected(layout)) { throw std::runtime_error("Unreachable level objectives"); }
	auto state = std::make_unique<GameState>(rows, columns, factoryRow, factoryColumn, FactoryPeriod);
	for (int row = 0; row < rows; ++row) {
		for (int column = 0; column < columns; ++column) {
			char value = layout[row][column];
			if (value != 'F') { state->field_.setTerrain(row, column, value != '#', value == '~' ? Cell::SlowMovementCost : Cell::NormalMovementCost); }
			if (value == 'P') { state->field_.addRobot(Robot(Robot::Side::Friendly), row, column); }
		}
	}
	for (int row = 0; row < rows; ++row) {
		for (int column = 0; column < columns; ++column) {
			char value = layout[row][column];
			if (value == 'G') { state->field_.addRobot(Robot(Robot::Side::Friendly, GameState::AllyHealth, GameState::AllyAttack, GameState::AllySpeed, GameState::AllyVision), row, column); }
			if (value == 'E' || value == 'T') {
				Robot robot(Robot::Side::Enemy, GameState::EnemyHealth, GameState::EnemyAttack, GameState::EnemySpeed, GameState::EnemyVision, false);
				if (value == 'E') { robot.addAbility(std::make_unique<Healing>()); }
				else { robot.addAbility(std::make_unique<Teleportation>()); }
				state->field_.addRobot(std::move(robot), row, column);
			}
			switch (value) {
			case 'l': state->field_.addCellStatus(row, column, std::make_unique<Slowing>()); break;
			case 'o': state->field_.addCellStatus(row, column, std::make_unique<Overload>()); break;
			case 'b': state->field_.addCellStatus(row, column, std::make_unique<Burning>(Field::CellBurningDuration)); break;
			case 'h': state->field_.addCellStatus(row, column, std::make_unique<Shield>(Field::CellShieldProtection)); break;
			case 'i': state->field_.addCellStatus(row, column, std::make_unique<ItemGrant>(Inventory::Item::Health)); break;
			default: break;
			}
		}
	}
	state->field_.beginTurn(Robot::PlayerId);
	state->field_.remember(Robot::PlayerId);
	state->field_.takeEvents();
	return state;
}

int LevelBuilder::statusPercent(int level) {
	return InitialStatusPercent + std::min(level > 1 ? level - 1 : 0, (MaximumStatusPercent - InitialStatusPercent) / StatusPercentIncrease) * StatusPercentIncrease;
}

int LevelBuilder::enemyRank(int level) {
	if (level < 1 || level > MaximumLevel) { throw std::invalid_argument("Level exceeds supported rank range"); }
	return 1 + (level - 1) * EnemyRanksPerLevel;
}

std::unique_ptr<GameState> LevelBuilder::random(int level, std::mt19937& generator) {
	std::vector<std::string> layout(MapSize, std::string(MapSize, '.'));
	for (int index = 0; index < MapSize; ++index) {
		layout[0][index] = layout[MapSize - 1][index] = layout[index][0] = layout[index][MapSize - 1] = '#';
	}
	for (int row = FactoryRow; row < FactoryRow + RobotFactory::Size; ++row) {
		for (int column = FactoryColumn; column < FactoryColumn + RobotFactory::Size; ++column) { layout[row][column] = 'F'; }
	}
	layout[1][1] = 'P';
	std::vector<std::pair<int, int>> positions;
	for (int row = 1; row < MapSize - 1; ++row) {
		for (int column = 1; column < MapSize - 1; ++column) { if (layout[row][column] == '.') { positions.emplace_back(row, column); } }
	}
	std::shuffle(positions.begin(), positions.end(), generator);
	constexpr int WallAttempts = 6;
	for (int index = 0; index < WallAttempts; ++index) {
		auto position = positions[index]; layout[position.first][position.second] = '#';
		if (!connected(layout)) { layout[position.first][position.second] = '.'; }
	}
	constexpr int InitialCompanions = 3;
	int placed = 0;
	for (const auto& position : positions) {
		char& value = layout[position.first][position.second];
		if (value != '.') { continue; }
		if (placed < InitialCompanions) {
			value = placed == 0 ? 'G' : std::uniform_int_distribution<int>(0, 1)(generator) == 0 ? 'E' : 'T';
			if (placed == 0 && !connected(layout)) { value = '.'; continue; }
			++placed;
		}
	}
	auto state = fixed(layout);
	for (int id = 1; id < state->field_.robotCount(); ++id) {
		Robot& robot = state->field_.robots_[id];
		if (robot.side() == Robot::Side::Enemy) {
			robot.raiseRank(enemyRank(level));
		}
	}
	std::vector<std::pair<int, int>> floors;
	for (const auto& position : positions) {
		if (state->field_.cell(position.first, position.second).passable()) { floors.push_back(position); }
	}
	constexpr int PercentageScale = 100;
	int statusCells = static_cast<int>(floors.size()) * statusPercent(level) / PercentageScale;
	for (int index = 0; index < statusCells; ++index) {
		auto position = floors[index];
		std::unique_ptr<Status> status;
		switch (std::uniform_int_distribution<int>(0, static_cast<int>(Field::CellStatusKind::Count) - 1)(generator)) {
		case 0: status = std::make_unique<Slowing>(); break;
		case 1: status = std::make_unique<Overload>(); break;
		case 2: status = std::make_unique<Burning>(Field::CellBurningDuration); break;
		case 3: status = std::make_unique<Shield>(Field::CellShieldProtection); break;
		default: status = std::make_unique<ItemGrant>(static_cast<Inventory::Item>(std::uniform_int_distribution<int>(0, Inventory::ItemCount - 1)(generator))); break;
		}
		state->field_.addCellStatus(position.first, position.second, std::move(status));
	}
	state->field_.generator_ = generator;
	return state;
}

void LevelBuilder::transfer(GameState& previous, GameState& next) {
	Robot& player = previous.field_.robots_.at(Robot::PlayerId);
	player.statuses_.clear();
	player.energy_ = player.maxEnergy_;
	if (player.inventory_) { player.inventory_->attackTurns_ = 0; }
	player.beginTurn();
	next.field_.robots_.at(Robot::PlayerId) = std::move(player);
	next.menu_.mode_ = AbilityMenu::Mode::Command;
	next.menu_.awardedRank_ = previous.menu_.awardedRank_;
	next.displayMode_ = previous.displayMode_;
	next.field_.remember(Robot::PlayerId);
}
