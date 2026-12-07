#include "SaveSystem.h"
#include "abilities/AbilityCatalog.h"
#include "FixedLevels.h"
#include "RandomState.h"
#include "abilities/Healing.h"
#include "abilities/Teleportation.h"
#include "abilities/AreaAttack.h"
#include "abilities/RangedAttack.h"
#include "statuses/Slowing.h"
#include "statuses/Overload.h"
#include "statuses/Burning.h"
#include "statuses/Shield.h"
#include "statuses/ItemGrant.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>

int SaveSystem::number(std::istream& stream, int minimum, int maximum) {
	int value = 0;
	if (!(stream >> value) || value < minimum || value > maximum) { throw std::runtime_error("Invalid save number"); }
	return value;
}

std::string SaveSystem::word(std::istream& stream) {
	std::string value;
	if (!(stream >> std::quoted(value))) { throw std::runtime_error("Invalid save string"); }
	return value;
}

void SaveSystem::expect(std::istream& stream, const std::string& label) {
	if (word(stream) != label) { throw std::runtime_error("Expected save section: " + label); }
}

void SaveSystem::writeStatus(std::ostream& stream, const Status& status) {
	if (const auto* slowing = dynamic_cast<const Slowing*>(&status)) { stream << "slowing " << slowing->turns_ << ' ' << slowing->affectedTurn_; }
	else if (const auto* overload = dynamic_cast<const Overload*>(&status)) { stream << "overload " << overload->active_; }
	else if (const auto* burning = dynamic_cast<const Burning*>(&status)) { stream << "burning " << burning->turns_ << ' ' << burning->sourceId_; }
	else if (const auto* shield = dynamic_cast<const Shield*>(&status)) { stream << "shield " << shield->protection_; }
	else if (const auto* item = dynamic_cast<const ItemGrant*>(&status)) { stream << "item " << static_cast<int>(item->item_) << ' ' << item->consumed_; }
	else { throw std::runtime_error("Unsupported status"); }
	stream << '\n';
}

std::unique_ptr<Status> SaveSystem::readStatus(std::istream& stream, int robotCount, bool cell) {
	const int maximum = std::numeric_limits<int>::max();
	std::string kind = word(stream);
	if (kind == "slowing") {
		int turns = number(stream, cell ? 1 : 0, maximum);
		auto status = std::make_unique<Slowing>(std::max(1, turns));
		status->turns_ = turns;
		status->affectedTurn_ = number(stream, 0, cell ? 0 : 1) != 0;
		return status;
	}
	if (kind == "overload") {
		auto status = std::make_unique<Overload>();
		status->active_ = number(stream, cell ? 1 : 0, 1) != 0;
		return status;
	}
	if (kind == "burning") {
		int turns = number(stream, cell ? 1 : 0, maximum);
		int source = number(stream, Burning::NoSource, cell ? Burning::NoSource : robotCount - 1);
		auto status = std::make_unique<Burning>(std::max(1, turns), source);
		status->turns_ = turns;
		return status;
	}
	if (kind == "shield") {
		int protection = number(stream, cell ? 1 : 0, maximum);
		auto status = std::make_unique<Shield>(std::max(1, protection));
		status->protection_ = protection;
		return status;
	}
	if (kind == "item" && cell) {
		auto item = static_cast<Inventory::Item>(number(stream, 0, Inventory::ItemCount - 1));
		number(stream, 0, 0);
		return std::make_unique<ItemGrant>(item);
	}
	throw std::runtime_error("Invalid save status type");
}

void SaveSystem::writeRobot(std::ostream& stream, const Robot& robot) {
	stream << static_cast<int>(robot.side_) << ' ' << robot.health_ << ' ' << robot.maxHealth_ << ' ' << robot.attack_
		<< ' ' << robot.energy_ << ' ' << robot.maxEnergy_ << ' ' << robot.experience_ << ' ' << robot.experienceToNextRank_
		<< ' ' << robot.rank_ << ' ' << robot.speed_ << ' ' << robot.vision_ << ' ' << robot.remainingMovement_ << ' ' << robot.turnActive_ << '\n';
	stream << "inventory " << static_cast<bool>(robot.inventory_);
	if (robot.inventory_) {
		for (int value : robot.inventory_->counts_) { stream << ' ' << value; }
		stream << ' ' << robot.inventory_->attackTurns_ << ' ' << robot.inventory_->turnActive_;
	}
	stream << "\nabilities " << robot.abilityCount() << '\n';
	for (const auto& ability : robot.abilities_) {
		stream << static_cast<int>(ability->kind()) << ' ';
		switch (ability->kind()) {
		case Ability::Kind::Healing: stream << dynamic_cast<const Healing&>(*ability).healing_; break;
		case Ability::Kind::Teleportation: stream << dynamic_cast<const Teleportation&>(*ability).energyCost_; break;
		case Ability::Kind::AreaAttack: stream << dynamic_cast<const AreaAttack&>(*ability).radius_; break;
		case Ability::Kind::RangedAttack: stream << dynamic_cast<const RangedAttack&>(*ability).damage_; break;
		}
		stream << '\n';
	}
	stream << "statuses " << robot.statuses_.size() << '\n';
	for (const auto& status : robot.statuses_) { writeStatus(stream, *status); }
}

Robot SaveSystem::readRobot(std::istream& stream, int id, int robotCount) {
	const int maximum = std::numeric_limits<int>::max();
	auto side = static_cast<Robot::Side>(number(stream, 0, 1));
	Robot robot(side, Robot::DefaultHealth, Robot::DefaultAttack, Robot::DefaultSpeed, Robot::DefaultVision, false);
	robot.health_ = number(stream, 0, maximum);
	robot.maxHealth_ = number(stream, std::max(1, robot.health_), maximum);
	robot.attack_ = number(stream, 1, maximum);
	robot.energy_ = number(stream, 0, maximum);
	robot.maxEnergy_ = number(stream, std::max(1, robot.energy_), maximum);
	robot.experience_ = number(stream, 0, maximum - 1);
	robot.experienceToNextRank_ = number(stream, robot.experience_ + 1, maximum);
	robot.rank_ = number(stream, 1, Robot::MaximumRank);
	robot.speed_ = number(stream, 1, Field::MaxSize);
	robot.vision_ = number(stream, 1, Field::MaxSize * 2);
	robot.remainingMovement_ = number(stream, 0, robot.speed_);
	robot.turnActive_ = number(stream, 0, id == Robot::PlayerId ? 1 : 0) != 0;
	if ((id == Robot::PlayerId && side != Robot::Side::Friendly)
		|| robot.maxEnergy_ != Robot::energyForRank(robot.rank_)
		|| robot.experienceToNextRank_ != Robot::experienceForRank(robot.rank_)) {
		throw std::runtime_error("Invalid robot progression");
	}
	expect(stream, "inventory");
	int inventory = number(stream, id == Robot::PlayerId ? 1 : 0, id == Robot::PlayerId ? 1 : 0);
	if (inventory) {
		robot.inventory_ = std::make_unique<Inventory>();
		for (int& value : robot.inventory_->counts_) { value = number(stream, 0, maximum); }
		robot.inventory_->attackTurns_ = number(stream, 0, maximum);
		robot.inventory_->turnActive_ = number(stream, 0, 1) != 0;
	}
	expect(stream, "abilities");
	int abilities = number(stream, 0, AbilityCatalog::Count);
	std::set<int> kinds;
	for (int index = 0; index < abilities; ++index) {
		int kind = number(stream, 0, AbilityCatalog::Count - 1);
		if (!kinds.insert(kind).second) { throw std::runtime_error("Duplicate ability"); }
		int parameter = number(stream, 1, maximum);
		switch (static_cast<Ability::Kind>(kind)) {
		case Ability::Kind::Healing: {
			if (parameter < Healing::InitialHealing || (parameter != maximum && (parameter - Healing::InitialHealing) % Healing::HealingIncrease != 0)) { throw std::runtime_error("Invalid healing upgrade"); }
			auto ability = std::make_unique<Healing>(); ability->healing_ = parameter; robot.addAbility(std::move(ability)); break;
		}
		case Ability::Kind::Teleportation: {
			if (parameter > Teleportation::InitialEnergyCost) { throw std::runtime_error("Invalid teleport upgrade"); }
			auto ability = std::make_unique<Teleportation>(); ability->energyCost_ = parameter; robot.addAbility(std::move(ability)); break;
		}
		case Ability::Kind::AreaAttack: {
			auto ability = std::make_unique<AreaAttack>(); ability->radius_ = parameter; robot.addAbility(std::move(ability)); break;
		}
		case Ability::Kind::RangedAttack: {
			if (parameter < RangedAttack::InitialDamage || (parameter != maximum && (parameter - RangedAttack::InitialDamage) % RangedAttack::DamageIncrease != 0)) { throw std::runtime_error("Invalid ranged upgrade"); }
			auto ability = std::make_unique<RangedAttack>(); ability->damage_ = parameter; robot.addAbility(std::move(ability)); break;
		}
		}
	}
	expect(stream, "statuses");
	int statuses = number(stream, 0, 4);
	std::set<std::string> statusKinds;
	for (int index = 0; index < statuses; ++index) {
		auto status = readStatus(stream, robotCount, false);
		std::string kind = status->name().substr(0, status->name().find(' '));
		if (!statusKinds.insert(kind).second) { throw std::runtime_error("Duplicate robot status"); }
		robot.statuses_.push_back(std::move(status));
	}
	return robot;
}

std::string SaveSystem::encode(const std::string& mode, int count, int level, const std::string& strategy, const GameState& state) {
	std::ostringstream stream;
	stream << "NIGHT_SHIFT_SAVE " << Version << "\nmode " << std::quoted(mode) << ' ' << count << ' ' << level
		<< "\nstrategy " << std::quoted(strategy) << "\nsession " << state.turn_ << ' ' << state.endTurnPending_
		<< ' ' << static_cast<int>(state.displayMode_) << ' ' << std::quoted(state.message_)
		<< "\nfactory " << state.factory_.row_ << ' ' << state.factory_.column_ << ' ' << state.factory_.period_
		<< ' ' << state.factory_.elapsed_ << ' ' << state.factory_.active_
		<< "\nfield " << state.field_.rows_ << ' ' << state.field_.columns_ << ' ' << state.field_.robotCount()
		<< "\nrandom " << state.field_.generator_ << "\ncells\n";
	for (const auto& row : state.field_.cells_) {
		for (const auto& cell : row) {
			stream << cell.passable_ << ' ' << cell.cost_ << ' ' << cell.discovered_ << ' ' << cell.terrainLocked_
				<< ' ' << cell.robotId_ << ' ' << cell.statusCount() << '\n';
			for (const auto& status : cell.statuses_) { writeStatus(stream, *status); }
		}
	}
	stream << "robots\n";
	for (int id = 0; id < state.field_.robotCount(); ++id) {
		stream << "robot " << id << ' ' << state.field_.row(id) << ' ' << state.field_.column(id) << '\n';
		writeRobot(stream, state.field_.robot(id));
	}
	stream << "menus " << static_cast<int>(state.menu_.mode_) << ' ' << state.menu_.selected_ << ' ' << state.menu_.awardedRank_
		<< ' ' << state.inventoryMenu_.active_ << "\nEND\n";
	return stream.str();
}

SaveSystem SaveSystem::decode(std::istream& stream) {
	const int maximum = std::numeric_limits<int>::max();
	expect(stream, "NIGHT_SHIFT_SAVE"); number(stream, Version, Version);
	SaveSystem result;
	expect(stream, "mode"); result.mode = word(stream);
	result.count = number(stream, 0, LevelBuilder::MaximumLevel); result.level = number(stream, 1, LevelBuilder::MaximumLevel);
	if ((result.mode != "fixed" && result.mode != "random" && result.mode != "endless")
		|| (result.mode == "endless" ? result.count != 0 : result.count == 0 || result.level > result.count)) {
		throw std::runtime_error("Invalid level strategy");
	}
	expect(stream, "strategy"); result.strategy = word(stream);
	constexpr std::size_t MaximumStrategySize = 65536;
	if (result.strategy.size() > MaximumStrategySize) { throw std::runtime_error("Strategy too large"); }
	expect(stream, "session");
	int turn = number(stream, 1, maximum); bool endPending = number(stream, 0, 1) != 0;
	int display = number(stream, 0, 3); std::string message = word(stream);
	constexpr std::size_t MaximumMessageSize = 4096;
	if (message.size() > MaximumMessageSize) { throw std::runtime_error("Message too large"); }
	expect(stream, "factory");
	int factoryRow = number(stream, 1, Field::MaxSize - RobotFactory::Size), factoryColumn = number(stream, 1, Field::MaxSize - RobotFactory::Size);
	int period = number(stream, 1, maximum), elapsed = number(stream, 0, period - 1);
	bool active = number(stream, 0, 1) != 0;
	expect(stream, "field");
	int rows = number(stream, Field::MinSize, Field::MaxSize), columns = number(stream, Field::MinSize, Field::MaxSize), robotCount = number(stream, 1, MaximumRobots);
	if (factoryRow + RobotFactory::Size >= rows || factoryColumn + RobotFactory::Size >= columns) { throw std::runtime_error("Factory outside field"); }
	auto state = std::make_unique<GameState>(rows, columns, factoryRow, factoryColumn, period);
	state->turn_ = turn; state->endTurnPending_ = endPending; state->displayMode_ = static_cast<DisplayMode>(display); state->message_ = std::move(message);
	state->factory_.elapsed_ = elapsed; state->factory_.active_ = active;
	expect(stream, "random");
	RandomState::read(stream, state->field_.generator_);
	expect(stream, "cells");
	for (int row = 0; row < rows; ++row) {
		for (int column = 0; column < columns; ++column) {
			bool passable = number(stream, 0, 1) != 0;
			int cost = number(stream, Cell::NormalMovementCost, Cell::SlowMovementCost);
			Cell cell(passable, cost);
			cell.discovered_ = number(stream, 0, 1) != 0;
			cell.terrainLocked_ = number(stream, 0, 1) != 0;
			cell.robotId_ = number(stream, Robot::NoRobotId, robotCount - 1);
			int statuses = number(stream, 0, passable ? Cell::MaxStatuses : 0);
			for (int index = 0; index < statuses; ++index) { cell.statuses_.push_back(readStatus(stream, robotCount, true)); }
			state->field_.cells_[row][column] = std::move(cell);
		}
	}
	expect(stream, "robots");
	for (int id = 0; id < robotCount; ++id) {
		expect(stream, "robot"); number(stream, id, id);
		int row = number(stream, 1, rows - 2), column = number(stream, 1, columns - 2);
		state->field_.robots_.push_back(readRobot(stream, id, robotCount));
		state->field_.robotRows_.push_back(row); state->field_.robotColumns_.push_back(column);
	}
	expect(stream, "menus");
	state->menu_.mode_ = static_cast<AbilityMenu::Mode>(number(stream, 0, static_cast<int>(AbilityMenu::Mode::Reward)));
	state->menu_.selected_ = number(stream, 0, AbilityCatalog::Count - 1);
	state->menu_.awardedRank_ = number(stream, 1, state->field_.robot(0).rank());
	state->inventoryMenu_.active_ = number(stream, 0, 1) != 0;
	expect(stream, "END");
	if (!(stream >> std::ws).eof()) { throw std::runtime_error("Unexpected save tail"); }
	validate(*state);
	if (result.mode == "fixed") { FixedLevels::restore(result.strategy, result.count); }
	else { RandomState::restore(result.strategy); }
	result.state = std::move(state);
	return result;
}

void SaveSystem::validate(const GameState& state) {
	const Field& field = state.field_;
	std::vector<int> occurrences(field.robotCount());
	for (int row = 0; row < field.rows(); ++row) {
		for (int column = 0; column < field.columns(); ++column) {
			const Cell& cell = field.cell(row, column);
			bool factory = state.factory_.occupies(row, column);
			if (factory != cell.terrainLocked_ || (factory && (cell.passable() || cell.cost() != Cell::NormalMovementCost))
				|| ((row == 0 || column == 0 || row == field.rows() - 1 || column == field.columns() - 1) && cell.passable())) {
				throw std::runtime_error("Invalid terrain invariant");
			}
			int id = cell.robotId();
			if (id != Robot::NoRobotId) {
				if (!cell.passable() || !field.robot(id).alive() || field.row(id) != row || field.column(id) != column) { throw std::runtime_error("Invalid occupancy"); }
				++occurrences[id];
			}
		}
	}
	for (int id = 0; id < field.robotCount(); ++id) {
		if (occurrences[id] != (field.robot(id).alive() ? 1 : 0) || !field.cell(field.row(id), field.column(id)).passable()) { throw std::runtime_error("Overlapping or misplaced robot"); }
	}
	std::vector<std::string> layout(field.rows(), std::string(field.columns(), '#'));
	for (int row = 0; row < field.rows(); ++row) {
		for (int column = 0; column < field.columns(); ++column) {
			if (field.cell(row, column).passable()) { layout[row][column] = '.'; }
			if (state.factory_.occupies(row, column)) { layout[row][column] = 'F'; }
			if (field.visible(Robot::PlayerId, row, column) && !field.cell(row, column).known()) { throw std::runtime_error("Missing visible terrain memory"); }
		}
	}
	layout[field.row(Robot::PlayerId)][field.column(Robot::PlayerId)] = 'P';
	if (!LevelBuilder::connected(layout)) { throw std::runtime_error("Disconnected saved map"); }
	for (int id = 0; id < field.robotCount(); ++id) {
		const Robot& robot = field.robot(id);
		if (robot.inventory_ && robot.inventory_->turnActive_ != robot.turnActive_) {
			throw std::runtime_error("Robot and inventory turn phases disagree: robot=" + std::to_string(id));
		}
		for (const auto& status : robot.statuses_) {
			const auto* slowing = dynamic_cast<const Slowing*>(status.get());
			if (slowing && !slowing->expired() && slowing->affectedTurn_ != robot.turnActive_) {
				throw std::runtime_error("Slowing phase disagrees with robot turn: robot=" + std::to_string(id));
			}
		}
	}
	const auto& menu = state.menu_;
	const auto& player = field.robot(Robot::PlayerId);
	bool initial = menu.mode_ == AbilityMenu::Mode::Initial;
	bool reward = menu.mode_ == AbilityMenu::Mode::Reward;
	bool target = menu.mode_ == AbilityMenu::Mode::Target;
	if ((menu.active() && state.inventoryMenu_.active_) || (initial && (player.abilityCount() != 0 || menu.awardedRank_ != 1 || player.rank() != 1
			|| player.experience() != 0 || state.turn_ != GameState::FirstTurn || state.endTurnPending_))
		|| (!initial && player.abilityCount() == 0) || (reward != (player.rank() > menu.awardedRank_))
		|| (target && (menu.selected_ >= player.abilityCount() || !AbilityCatalog::requiresTarget(player.ability(menu.selected_))))
		|| (state.endTurnPending_ && (!reward || player.remainingMovement() != 0 || state.won()))
		|| !player.alive() || !player.turnActive()) {
		throw std::runtime_error("Invalid pending action");
	}
}

SaveSystem SaveSystem::read(const std::string& path) {
	std::ifstream file(path, std::ios::binary);
	if (!file) { throw std::runtime_error("Cannot open save: " + path); }
	std::string contents;
	constexpr std::size_t ReadBufferSize = 4096;
	char buffer[ReadBufferSize];
	while (file.read(buffer, sizeof(buffer)) || file.gcount() > 0) {
		if (contents.size() + static_cast<std::size_t>(file.gcount()) > MaximumFileSize) { throw std::runtime_error("Save too large"); }
		contents.append(buffer, static_cast<std::size_t>(file.gcount()));
	}
	if (file.bad()) { throw std::runtime_error("Cannot read save"); }
	std::istringstream stream(contents);
	return decode(stream);
}

void SaveSystem::write(const std::string& path, const std::string& mode, int count, int level,
	const std::string& strategy, const GameState& state) {
	std::string contents = encode(mode, count, level, strategy, state);
	if (contents.size() > MaximumFileSize) { throw std::runtime_error("Save too large"); }
	std::istringstream validation(contents);
	decode(validation);
	const std::filesystem::path target(path), temporary(path + ".tmp"), backup(path + ".bak");
	std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
	if (!file) { throw std::runtime_error("Cannot create temporary save"); }
	file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
	file.flush();
	if (!file) { throw std::runtime_error("Cannot write temporary save"); }
	file.close();
	if (!file) { throw std::runtime_error("Cannot close temporary save"); }
	std::error_code error;
	if (std::filesystem::exists(target)) {
		if (!std::filesystem::is_regular_file(target)) { throw std::runtime_error("Save target is not a regular file"); }
		std::filesystem::copy_file(target, backup, std::filesystem::copy_options::overwrite_existing, error);
		if (error) { throw std::runtime_error("Cannot back up previous save"); }
	}
	std::filesystem::rename(temporary, target, error);
	if (error && std::filesystem::exists(target)) {
		std::filesystem::remove(target, error);
		if (!error) { std::filesystem::rename(temporary, target, error); }
		if (error) {
			std::error_code recovery;
			std::filesystem::copy_file(backup, target, std::filesystem::copy_options::overwrite_existing, recovery);
		}
	}
	if (error) { throw std::runtime_error("Cannot replace save; previous version retained in .bak"); }
	std::filesystem::remove(backup, error);
}
