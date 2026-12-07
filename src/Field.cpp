#include "Field.h"
#include "RobotFactory.h"
#include "abilities/AbilityCatalog.h"
#include "statuses/Slowing.h"
#include "statuses/Overload.h"
#include "statuses/Burning.h"
#include "statuses/Shield.h"
#include "statuses/ItemGrant.h"
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <utility>
Field::Field(int rows, int columns, bool populateStatuses)
	: rows_(rows), columns_(columns), generator_(std::random_device{}()) {
	if (rows < MinSize || rows > MaxSize || columns < MinSize || columns > MaxSize) {
		throw std::invalid_argument("Field dimensions must be "
			+ std::to_string(MinSize) + ".." + std::to_string(MaxSize));
	}
	cells_.resize(rows);
	std::discrete_distribution<int> countDistribution{EmptyStatusWeight, SingleStatusWeight, DoubleStatusWeight};
	for (int row = 0; row < rows; ++row) {
		cells_[row].reserve(columns);
		for (int column = 0; column < columns; ++column) {
			bool passable = row != 0 && column != 0 && row != rows - 1 && column != columns - 1;
			cells_[row].emplace_back(passable);
			int count = populateStatuses && passable ? countDistribution(generator_) : 0;
			for (int index = 0; index < count; ++index) {
				auto kind = static_cast<CellStatusKind>(std::uniform_int_distribution<int>(
					0, static_cast<int>(CellStatusKind::Count) - 1)(generator_));
				switch (kind) {
				case CellStatusKind::Slowing: cells_[row][column].addStatus(std::make_unique<Slowing>()); break;
				case CellStatusKind::Overload: cells_[row][column].addStatus(std::make_unique<Overload>()); break;
				case CellStatusKind::Burning: cells_[row][column].addStatus(std::make_unique<Burning>(CellBurningDuration)); break;
				case CellStatusKind::Shield: cells_[row][column].addStatus(std::make_unique<Shield>(CellShieldProtection)); break;
				case CellStatusKind::ItemGrant:
					cells_[row][column].addStatus(std::make_unique<ItemGrant>(static_cast<Inventory::Item>(
						std::uniform_int_distribution<int>(0, Inventory::ItemCount - 1)(generator_))));
					break;
				case CellStatusKind::Count: break;
				}
			}
		}
	}
}

int Field::rows() const { return rows_; }

int Field::columns() const { return columns_; }

bool Field::contains(int row, int column) const { return row >= 0 && column >= 0 && row < rows_ && column < columns_; }
const Cell& Field::cell(int row, int column) const { return cells_.at(row).at(column); }

void Field::setTerrain(int row, int column, bool passable, int cost) {
	if (cell(row, column).robotId() != Robot::NoRobotId || cell(row, column).terrainLocked_) {
		throw std::logic_error("Occupied or reserved cell");
	}
	Cell replacement(passable, cost);
	if (passable) {
		replacement.statuses_ = std::move(cells_.at(row).at(column).statuses_);
	}
	cells_.at(row).at(column) = std::move(replacement);
}

bool Field::free(int row, int column) const {
	return contains(row, column) && cell(row, column).passable()
		&& cell(row, column).robotId() == Robot::NoRobotId;
}

int Field::addRobot(Robot value, int row, int column) {
	constexpr std::size_t CapacityGrowth = 2;
	if (!value.alive() || !free(row, column)) {
		throw std::invalid_argument("Invalid placement");
	}
	int id = robotCount();
	std::size_t requiredCapacity = robots_.size() + 1;
	if (robots_.capacity() < requiredCapacity || robotRows_.capacity() < requiredCapacity
		|| robotColumns_.capacity() < requiredCapacity) {
		std::size_t newCapacity = requiredCapacity * CapacityGrowth;
		robots_.reserve(newCapacity);
		robotRows_.reserve(newCapacity);
		robotColumns_.reserve(newCapacity);
	}
	value.setPlayer(id == Robot::PlayerId && value.side() == Robot::Side::Friendly);
	robots_.push_back(std::move(value));
	robotRows_.push_back(row);
	robotColumns_.push_back(column);
	cells_[row][column].setRobotId(id);
	std::string description = "spawn robot=" + std::to_string(id) + " at=" + GameEvent::position(row, column)
		+ " side=" + (robot(id).side() == Robot::Side::Enemy ? "enemy" : "friendly") + " rank=" + std::to_string(robot(id).rank());
	for (int index = 0; index < robot(id).abilityCount(); ++index) { description += " ability=" + robot(id).ability(index).name(); }
	recordEvent(description);
	return id;
}

int Field::robotCount() const { return static_cast<int>(robots_.size()); }

void Field::addAbility(int id, std::unique_ptr<Ability> value) {
	std::string name = value ? value->name() : "invalid";
	robots_.at(id).addAbility(std::move(value));
	recordEvent("ability received robot=" + std::to_string(id) + " name=" + name);
}

void Field::upgradeAbility(int id, int index) {
	robots_.at(id).upgradeAbility(index);
	recordEvent("ability upgraded robot=" + std::to_string(id) + " name=" + robot(id).ability(index).name());
}

bool Field::applyAbility(int id, int index, int targetRow, int targetColumn) {
	std::string reason = abilityFailure(id, index, targetRow, targetColumn);
	bool valid = id >= 0 && id < robotCount() && index >= 0 && index < robot(id).abilityCount();
	std::string name = valid ? robot(id).ability(index).name() : "invalid";
	bool targeted = valid && AbilityCatalog::requiresTarget(robot(id).ability(index));
	int row = targeted || !valid ? targetRow : this->row(id);
	int column = targeted || !valid ? targetColumn : this->column(id);
	int target = contains(row, column) ? cell(row, column).robotId() : Robot::NoRobotId;
	bool success = valid && robots_[id].applyAbility(index, *this, id, targetRow, targetColumn);
	recordEvent("ability name=" + name + " source=" + std::to_string(id) + " target=" + std::to_string(target)
		+ " at=" + GameEvent::position(row, column) + (success ? " success" : " refused: " + reason), !success);
	return success;
}

const Robot& Field::robot(int id) const { return robots_.at(id); }

bool Field::prepareAbility(int id) {
	return id >= 0 && id < robotCount() && robots_[id].prepareAbility();
}

bool Field::useItem(int id, Inventory::Item item) {
	bool success = id == Robot::PlayerId && id < robotCount() && robots_[id].useItem(item);
	recordEvent("item robot=" + std::to_string(id) + " name=" + (Inventory::valid(item) ? Inventory::name(item) : "invalid")
		+ (success ? " success" : " refused: unavailable item, full resource or boost limit"), !success);
	return success;
}

void Field::addStatus(int id, std::unique_ptr<Status> value) {
	robots_.at(id).addStatus(std::move(value));
}

void Field::damageFrom(int actor, int target, int amount) {
	int rank = robot(actor).rank(), health = robot(target).health();
	robots_.at(target).damageFrom(robots_.at(actor), amount);
	recordEvent("damage source=" + std::to_string(actor) + " target=" + std::to_string(target)
		+ " health=" + std::to_string(health) + "->" + std::to_string(robot(target).health()));
	recordRank(actor, rank);
	removeDead();
}

void Field::addCellStatus(int row, int column, std::unique_ptr<Status> value) {
	cells_.at(row).at(column).addStatus(std::move(value));
}

void Field::enterCell(int id) {
	Cell& destination = cells_[row(id)][column(id)];
	for (const auto& value : destination.statuses_) {
		robots_[id].addStatus(value->clone());
	}
	if (!destination.statuses_.empty()) {
		int index = std::uniform_int_distribution<int>(0, destination.statusCount() - 1)(generator_);
		destination.statuses_.erase(destination.statuses_.begin() + index);
	}
}

void Field::relocate(int id, int targetRow, int targetColumn) {
	int previousRow = row(id), previousColumn = column(id);
	cells_[row(id)][column(id)].setRobotId(Robot::NoRobotId);
	robotRows_[id] = targetRow;
	robotColumns_[id] = targetColumn;
	cells_[targetRow][targetColumn].setRobotId(id);
	recordEvent("move robot=" + std::to_string(id) + " from=" + GameEvent::position(previousRow, previousColumn)
		+ " to=" + GameEvent::position(targetRow, targetColumn));
	enterCell(id);
	if (id == Robot::PlayerId) {
		remember(id);
	}
}

bool Field::interact(int actor, int target) {
	bool friendly = robot(actor).side() == robot(target).side();
	int health = robot(target).health(), rank = robot(actor).rank();
	std::string reason;
	if (distanceTo(actor, row(target), column(target)) != NeighborDistance) { reason = "target is not adjacent"; }
	else if (!robot(actor).alive() || !robot(target).alive()) { reason = "robot is inactive"; }
	else if (robot(actor).energy() < Robot::InteractionEnergyCost) { reason = "insufficient energy"; }
	else if (robot(actor).remainingMovement() < Robot::InteractionMovementCost) { reason = "insufficient movement"; }
	else if (friendly && health == robot(target).maxHealth()) { reason = "target health is full"; }
	bool success = reason.empty() && robots_.at(actor).interact(robots_.at(target));
	recordEvent(std::string(friendly ? "repair" : "attack") + " source=" + std::to_string(actor)
		+ " target=" + std::to_string(target) + " at=" + GameEvent::position(row(target), column(target))
		+ (success ? " success" : " refused: " + reason) + " health=" + std::to_string(health) + "->" + std::to_string(robot(target).health()), !success);
	recordRank(actor, rank);
	removeDead();
	return success;
}

void Field::takeDamage(int id, int amount) {
	robots_.at(id).takeDamage(amount);
	removeDead();
}

bool Field::spendMovement(int id, int amount) { return robots_.at(id).spendMovement(amount); }

void Field::repair(int id, int amount) { robots_.at(id).repair(amount); }

bool Field::spendEnergy(int id, int amount) { return robots_.at(id).spendEnergy(amount); }

void Field::beginTurn(int id) { robots_.at(id).beginTurn(); }

void Field::endTurn(int id) { robots_.at(id).endTurn(); }

void Field::finishTurn(int id) {
	robots_.at(id).finishTurn(*this, id);
	removeDead();
}

void Field::placeFactory(int topRow, int leftColumn) {
	if (topRow < 0 || leftColumn < 0
		|| topRow > rows_ - RobotFactory::Size || leftColumn > columns_ - RobotFactory::Size) {
		throw std::invalid_argument("Invalid factory coordinates");
	}
	for (int row = topRow; row < topRow + RobotFactory::Size; ++row) {
		for (int column = leftColumn; column < leftColumn + RobotFactory::Size; ++column) {
			if (!free(row, column)) {
				throw std::invalid_argument("Invalid factory placement");
			}
		}
	}
	for (int row = topRow; row < topRow + RobotFactory::Size; ++row) {
		for (int column = leftColumn; column < leftColumn + RobotFactory::Size; ++column) {
			cells_[row][column] = Cell(false);
			cells_[row][column].terrainLocked_ = true;
		}
	}
}

int Field::row(int id) const { return robotRows_.at(id); }

int Field::column(int id) const { return robotColumns_.at(id); }

bool Field::move(int id, int targetRow, int targetColumn) {
	std::string reason;
	if (id < 0 || id >= robotCount()) { reason = "invalid robot ID"; }
	else if (!robot(id).alive()) { reason = "robot is inactive"; }
	else if (!robot(id).canMove()) { reason = "slowing blocks movement"; }
	else if (!contains(targetRow, targetColumn)) { reason = "coordinates outside field"; }
	else if (!cell(targetRow, targetColumn).passable()) { reason = "destination is impassable"; }
	else if (!free(targetRow, targetColumn)) { reason = "destination is occupied"; }
	else if (distanceTo(id, targetRow, targetColumn) != NeighborDistance) { reason = "destination is not adjacent"; }
	else if (robot(id).remainingMovement() < cell(targetRow, targetColumn).cost()) { reason = "insufficient movement"; }
	if (!reason.empty()) {
		recordEvent("move robot=" + std::to_string(id) + " to=" + GameEvent::position(targetRow, targetColumn) + " refused: " + reason, true);
		return false;
	}
	robots_.at(id).spendMovement(cell(targetRow, targetColumn).cost());
	relocate(id, targetRow, targetColumn);
	return true;
}

bool Field::teleport(int id, int targetRow, int targetColumn) {
	if (id < 0 || id >= robotCount() || !robot(id).canMove() || !free(targetRow, targetColumn)) {
		return false;
	}
	relocate(id, targetRow, targetColumn);
	return true;
}

void Field::removeDead() {
	for (int id = 0; id < robotCount(); ++id) {
		if (!robot(id).alive() && cells_[row(id)][column(id)].robotId() == id) {
			cells_[row(id)][column(id)].setRobotId(Robot::NoRobotId);
		}
	}
}

int Field::distanceTo(int id, int targetRow, int targetColumn) const {
	if (!contains(targetRow, targetColumn)) {
		throw std::out_of_range("Target outside field");
	}
	return std::abs(row(id) - targetRow) + std::abs(column(id) - targetColumn);
}

bool Field::visible(int id, int row, int column) const {
	return contains(row, column) && distanceTo(id, row, column) <= robot(id).vision();
}

void Field::remember(int id) {
	for (int row = 0; row < rows_; ++row) {
		for (int column = 0; column < columns_; ++column) {
			if (visible(id, row, column)) {
				cells_[row][column].remember();
			}
		}
	}
}

bool Field::hasEnemies() const {
	for (const Robot& value : robots_) {
		if (value.alive() && value.side() == Robot::Side::Enemy) {
			return true;
		}
	}
	return false;
}

void Field::recordEvent(std::string description, bool error) { events_.push_back({std::move(description), error}); }

std::vector<GameEvent> Field::takeEvents() {
	std::vector<GameEvent> result;
	result.swap(events_);
	return result;
}

bool Field::hasErrorEvent() const {
	for (const auto& event : events_) { if (event.error) { return true; } }
	return false;
}

void Field::recordRank(int id, int previousRank) {
	if (robot(id).rank() != previousRank) {
		recordEvent("rank robot=" + std::to_string(id) + " from=" + std::to_string(previousRank) + " to=" + std::to_string(robot(id).rank()));
	}
}

std::string Field::abilityFailure(int id, int index, int targetRow, int targetColumn) const {
	if (id < 0 || id >= robotCount() || index < 0 || index >= robot(id).abilityCount()) { return "invalid source or ability index"; }
	const Robot& source = robot(id);
	if (!source.alive()) { return "source is inactive"; }
	for (int status = 0; status < source.statusCount(); ++status) {
		if (dynamic_cast<const Overload*>(&source.status(status))) { return "overload cancels ability"; }
	}
	if (source.energy() < source.ability(index).energyCost()) { return "insufficient energy"; }
	if (source.ability(index).kind() == Ability::Kind::Teleportation && !source.canMove()) { return "slowing blocks teleportation"; }
	if (AbilityCatalog::requiresTarget(source.ability(index))) {
		if (!contains(targetRow, targetColumn)) { return "coordinates outside field"; }
		if (source.ability(index).kind() == Ability::Kind::Teleportation && !free(targetRow, targetColumn)) { return "destination is occupied or impassable"; }
		if (source.ability(index).kind() == Ability::Kind::RangedAttack
			&& (cell(targetRow, targetColumn).robotId() == Robot::NoRobotId || cell(targetRow, targetColumn).robotId() == id)) { return "target must be another robot"; }
		return "target outside ability range";
	}
	return "no eligible target within ability radius";
}
