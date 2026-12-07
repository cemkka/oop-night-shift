#include "Robot.h"
#include "abilities/Healing.h"
#include "abilities/Teleportation.h"
#include <algorithm>
#include <stdexcept>
#include <limits>
#include <random>
#include <utility>

Robot::Robot(Side side, int health, int attack, int speed, int vision, bool randomAbility)
	: side_(side), health_(health), maxHealth_(health), attack_(attack),
	speed_(speed), vision_(vision), remainingMovement_(speed) {
	if (health <= 0 || attack <= 0 || speed <= 0 || vision <= 0
		|| (side != Side::Friendly && side != Side::Enemy)) {
		throw std::invalid_argument("Invalid robot characteristics");
	}
	if (side_ == Side::Enemy && randomAbility) {
		static std::mt19937 generator(std::random_device{}());
		if (std::uniform_int_distribution<int>(0, 1)(generator) == 0) {
			addAbility(std::make_unique<Healing>());
		} else {
			addAbility(std::make_unique<Teleportation>());
		}
	}
}

int Robot::abilityCount() const { return static_cast<int>(abilities_.size()); }

const Ability& Robot::ability(int index) const { return *abilities_.at(index); }

void Robot::addAbility(std::unique_ptr<Ability> value) {
	if (!value) {
		throw std::invalid_argument("Null ability");
	}
	abilities_.push_back(std::move(value));
}

void Robot::upgradeAbility(int index) { abilities_.at(index)->upgrade(); }

bool Robot::applyAbility(int index, Field& field, int id, int row, int column) {
	return alive() && index >= 0 && index < abilityCount()
		&& abilities_[index]->apply(field, id, row, column);
}

int Robot::statusCount() const {
	return static_cast<int>(std::count_if(statuses_.begin(), statuses_.end(),
		[](const auto& status) { return !status->expired(); }));
}

const Status& Robot::status(int index) const {
	if (index < 0) {
		throw std::out_of_range("Invalid status index");
	}
	for (const auto& value : statuses_) {
		if (!value->expired()) {
			if (index == 0) {
				return *value;
			}
			--index;
		}
	}
	throw std::out_of_range("Invalid status index");
}

void Robot::removeExpiredStatuses() {
	statuses_.erase(std::remove_if(statuses_.begin(), statuses_.end(),
		[](const auto& value) { return value->expired(); }), statuses_.end());
}

void Robot::addStatus(std::unique_ptr<Status> value) {
	if (!value) {
		throw std::invalid_argument("Null status");
	}
	if (!alive() || value->expired()) {
		return;
	}
	removeExpiredStatuses();
	value->onApply(*this);
	if (value->expired()) {
		return;
	}
	for (auto& existing : statuses_) {
		if (existing->merge(*value)) {
			return;
		}
	}
	statuses_.push_back(std::move(value));
}

bool Robot::canMove() const {
	return alive() && std::none_of(statuses_.begin(), statuses_.end(),
		[](const auto& value) { return !value->expired() && value->blocksMovement(); });
}

bool Robot::prepareAbility() {
	if (!alive()) {
		return false;
	}
	bool cancelled = false;
	for (auto& value : statuses_) {
		if (!value->expired() && value->cancelsAbility()) {
			cancelled = true;
		}
	}
	removeExpiredStatuses();
	return !cancelled;
}

void Robot::damageFrom(Robot& actor, int amount) {
	bool wasAlive = alive();
	takeDamage(amount);
	if (wasAlive && !alive() && actor.side() != side_) {
		actor.gainExperience(ExperiencePerDefeatedEnemy);
	}
}

int Robot::health() const { return health_; }

int Robot::maxHealth() const { return maxHealth_; }

int Robot::energy() const { return energy_; }

int Robot::maxEnergy() const { return maxEnergy_; }

int Robot::attack() const { return inventory_ ? cappedAdd(attack_, inventory_->attackBonus()) : attack_; }

bool Robot::hasInventory() const { return static_cast<bool>(inventory_); }

const Inventory& Robot::inventory() const {
	if (!hasInventory()) {
		throw std::logic_error("Robot has no inventory");
	}
	return *inventory_;
}

void Robot::setPlayer(bool player) {
	if (player) {
		if (!inventory_) {
			inventory_ = std::make_unique<Inventory>();
		}
	} else {
		inventory_.reset();
	}
}

bool Robot::receiveItem(Inventory::Item item) {
	return alive() && inventory_ && inventory_->add(item);
}

bool Robot::useItem(Inventory::Item item) {
	return inventory_ && inventory_->use(item, *this);
}

int Robot::experience() const { return experience_; }

int Robot::experienceToNextRank() const { return experienceToNextRank_; }

int Robot::rank() const { return rank_; }

int Robot::speed() const { return speed_; }

int Robot::vision() const { return vision_; }

int Robot::remainingMovement() const { return remainingMovement_; }

Robot::Side Robot::side() const { return side_; }

bool Robot::alive() const { return health_ > 0; }

bool Robot::spendEnergy(int amount) {
	if (!alive() || amount <= 0 || energy_ < amount) {
		return false;
	}
	energy_ -= amount;
	return true;
}

bool Robot::spendMovement(int amount) {
	if (!alive() || amount <= 0 || remainingMovement_ < amount) {
		return false;
	}
	remainingMovement_ -= amount;
	return true;
}

bool Robot::interact(Robot& target) {
	if (this == &target || !alive() || !target.alive() || energy_ < InteractionEnergyCost) {
		return false;
	}
	if (side_ == target.side_ && target.health_ == target.maxHealth_) {
		return false;
	}
	if (!spendMovement(InteractionMovementCost)) {
		return false;
	}
	energy_ -= InteractionEnergyCost;
	if (side_ == target.side_) {
		target.repair(attack());
	} else {
		target.damageFrom(*this, attack());
	}
	return true;
}

void Robot::takeDamage(int amount) {
	amount = std::max(0, amount);
	for (auto& value : statuses_) {
		if (!value->expired()) {
			amount = value->absorbDamage(amount);
		}
	}
	health_ -= std::min(health_, std::max(0, amount));
}

void Robot::repair(int amount) {
	if (alive()) {
		health_ += std::min(maxHealth_ - health_, std::max(0, amount));
	}
}

void Robot::gainExperience(int amount) {
	if (amount <= 0 || !alive()) {
		return;
	}
	long long total = static_cast<long long>(experience_) + amount;
	while (total >= experienceToNextRank_ && rank_ < MaximumRank) {
		total -= experienceToNextRank_;
		advanceRanks(1);
	}
	experience_ = static_cast<int>(std::min<long long>(total, experienceToNextRank_ - 1));
}

void Robot::restoreEnergy(int amount) {
	if (alive()) {
		energy_ += std::min(maxEnergy_ - energy_, std::max(0, amount));
	}
}

int Robot::cappedAdd(int value, long long amount) const {
	const int limit = std::numeric_limits<int>::max();
	return value + static_cast<int>(std::min<long long>(amount, limit - value));
}

void Robot::finishTurn(Field& field, int id) {
	endTurn();
	for (auto& value : statuses_) {
		if (!value->expired()) {
			value->finishTurn(*this, field, id);
		}
	}
	removeExpiredStatuses();
	if (inventory_) {
		inventory_->finishTurn();
	}
	if (alive()) {
		energy_ += std::min(EnergyRestoredPerTurn, maxEnergy_ - energy_);
	}
}

void Robot::beginTurn() {
	turnActive_ = true;
	remainingMovement_ = speed_;
	if (inventory_) {
		inventory_->beginTurn();
	}
	for (auto& value : statuses_) {
		if (!value->expired()) {
			value->beginTurn();
		}
	}
}

void Robot::endTurn() { turnActive_ = false; }

bool Robot::turnActive() const { return turnActive_; }

void Robot::advanceRanks(int count) {
	rank_ += count;
	experienceToNextRank_ = experienceForRank(rank_);
	maxHealth_ = cappedAdd(maxHealth_, static_cast<long long>(count) * HealthIncreasePerRank);
	health_ = cappedAdd(health_, static_cast<long long>(count) * HealthIncreasePerRank);
	attack_ = cappedAdd(attack_, static_cast<long long>(count) * AttackIncreasePerRank);
	maxEnergy_ = energyForRank(rank_);
	energy_ = cappedAdd(energy_, static_cast<long long>(count) * EnergyIncreasePerRank);
}

void Robot::raiseRank(int targetRank) {
	if (targetRank < rank_ || targetRank > MaximumRank) { throw std::invalid_argument("Rank exceeds supported characteristic range"); }
	advanceRanks(targetRank - rank_);
}

int Robot::energyForRank(int rank) { return InitialEnergy + (rank - 1) * EnergyIncreasePerRank; }
int Robot::experienceForRank(int rank) { return InitialExperienceToNextRank + (rank - 1) * ExperienceRequirementIncrease; }
