#include "GameTests.h"
#include "EnemyController.h"
#include "abilities/AbilityCatalog.h"
#include "abilities/Healing.h"
#include "abilities/Teleportation.h"
#include "abilities/AreaAttack.h"
#include "abilities/RangedAttack.h"
#include "statuses/Slowing.h"
#include "statuses/Overload.h"
#include "statuses/Burning.h"
#include "statuses/Shield.h"
#include "statuses/ItemGrant.h"
#include <cassert>
#include <iostream>
#include <limits>
#include <sstream>
#include <type_traits>
#include <utility>

void TestSuite::ownership() {
	static_assert(!std::is_copy_constructible_v<Robot>);
	static_assert(std::is_nothrow_move_constructible_v<Robot>);
	static_assert(std::is_abstract_v<Status>);
	static_assert(std::has_virtual_destructor_v<Status>);
	Robot first(Robot::Side::Friendly);
	Robot second(Robot::Side::Friendly);
	first.addAbility(std::make_unique<Teleportation>());
	second.addAbility(std::make_unique<Teleportation>());
	Field field(12, 12, false);
	int a = field.addRobot(std::move(first), 1, 1);
	int b = field.addRobot(std::move(second), 1, 2);
	field.upgradeAbility(a, 0);
	assert(field.robot(a).ability(0).energyCost() == 4);
	assert(field.robot(b).ability(0).energyCost() == 5);
	for (int row = 2; row < 10; ++row) {
		field.addRobot(Robot(Robot::Side::Enemy), row, 1);
	}
	assert(field.robot(a).ability(0).energyCost() == 4);
	assert(field.robot(b).ability(0).energyCost() == 5);
	assert(!field.applyAbility(a, -1, 1, 3));
	assert(!field.applyAbility(-1, 0, 1, 3));
}

void TestSuite::playerAbilities() {
	for (int choice = 1; choice <= AbilityCatalog::Count; ++choice) {
		auto game = create(false);
		assert(send(game, "bad"));
		assert(send(game, "1 trailing"));
		assert(send(game, "5"));
		assert(game.state().field().robot(0).abilityCount() == 0);
		assert(send(game, std::to_string(choice)));
		assert(game.state().field().robot(0).ability(0).kind() == AbilityCatalog::create(choice)->kind());
	}
	auto healing = create(false);
	assert(send(healing, "1"));
	healing.state_->field_.takeDamage(0, 40);
	healing.state_->field_.spendMovement(0, 3);
	assert(send(healing, "r"));
	assert(send(healing, "0"));
	assert(send(healing, "1"));
	assert(healing.state().field().robot(0).health() == 80);
	assert(healing.state().field().robot(0).energy() == 7);
	assert(healing.state().field().robot(0).remainingMovement() == 0);
	assert(healing.state().turn() == 1);
	auto teleportation = create(false);
	assert(send(teleportation, "2"));
	assert(send(teleportation, "r"));
	assert(send(teleportation, "1"));
	assert(send(teleportation, "not coordinates"));
	assert(send(teleportation, "3 4"));
	assert(teleportation.state().field().robot(0).energy() == 10);
	for (const auto& target : {"1 6", "1 5", "1 4"}) {
		assert(send(teleportation, "r"));
		assert(send(teleportation, "1"));
		assert(send(teleportation, target));
	}
	assert(teleportation.state().field().column(0) == 5);
	assert(teleportation.state().field().robot(0).energy() == 0);
	assert(teleportation.state().field().robot(0).remainingMovement() == 3);
	assert(teleportation.state().turn() == 1);
	auto ranged = create(false);
	assert(send(ranged, "4"));
	assert(send(ranged, "r"));
	assert(send(ranged, "1"));
	assert(send(ranged, "2 1"));
	assert(ranged.state().field().robot(1).health() == 60);
	assert(ranged.state().field().robot(0).energy() == 7);
	assert(ranged.state().turn() == 1);
}

void TestSuite::commandsAndRewards() {
	auto game = create(false);
	assert(send(game, "1"));
	assert(send(game, "d"));
	assert(game.state().field().column(0) == 2);
	assert(send(game, "w"));
	assert(game.state().field().row(0) == 1);
	assert(send(game, "s"));
	assert(game.state().field().row(0) == 2);
	assert(send(game, "a"));
	assert(game.state().field().column(0) == 2);
	assert(send(game, "f"));
	assert(game.state().factory().active());
	assert(send(game, "e"));
	assert(game.state().turn() == 2);
	assert(!send(game, "q"));
	auto rewards = create(false);
	assert(send(rewards, "3"));
	assert(rewards.state_->field_.teleport(0, 4, 2));
	for (const auto& position : {std::pair<int, int>{3, 2}, {4, 1}, {4, 3}}) {
		rewards.state_->field_.addRobot(Robot(Robot::Side::Enemy, 1), position.first, position.second);
	}
	assert(send(rewards, "r"));
	assert(send(rewards, "1"));
	assert(rewards.state().field().robot(0).rank() == 3);
	assert(rewards.state_->menu_.rewardsPending());
	assert(send(rewards, "bad"));
	assert(rewards.state_->menu_.rewardsPending());
	assert(send(rewards, "4"));
	assert(rewards.state_->menu_.rewardsPending());
	assert(send(rewards, "3"));
	assert(!rewards.state_->menu_.active());
	assert(rewards.state().field().robot(0).abilityCount() == 2);
	assert(rewards.state().turn() == 1);
	auto deferred = create(false);
	assert(send(deferred, "2"));
	deferred.state_->field_.takeDamage(2, 40);
	deferred.state_->field_.takeDamage(3, 40);
	deferred.state_->field_.addRobot(Robot(Robot::Side::Enemy, 1), 1, 2);
	deferred.state_->field_.spendMovement(0, 2);
	assert(send(deferred, "d"));
	assert(deferred.state_->menu_.rewardsPending());
	assert(deferred.state().turn() == 1 && deferred.state_->endTurnPending_);
	for (int i = 0; i < 4; ++i) {
		deferred.state_->field_.upgradeAbility(0, 0);
	}
	assert(send(deferred, "2"));
	assert(deferred.state_->menu_.rewardsPending());
	assert(deferred.state().field().robot(0).ability(0).energyCost() == 1);
	assert(send(deferred, "1"));
	assert(deferred.state().turn() == 2);
	assert(!deferred.state_->menu_.active());
	assert(deferred.state_->field_.teleport(0, 5, 6));
	assert(send(deferred, "f"));
	assert(!deferred.state().factory().active());
}

void TestSuite::attacks() {
	Field field(12, 12, false);
	int actor = field.addRobot(Robot(Robot::Side::Friendly), 4, 4);
	int enemy = field.addRobot(Robot(Robot::Side::Enemy, 15), 4, 5);
	int ally = field.addRobot(Robot(Robot::Side::Friendly), 4, 3);
	int diagonal = field.addRobot(Robot(Robot::Side::Enemy, 100), 3, 5);
	AreaAttack area;
	assert(area.apply(field, actor, -999, 999));
	assert(!field.robot(enemy).alive());
	assert(field.cell(4, 5).robotId() == Robot::NoRobotId);
	assert(field.robot(actor).rank() == 2);
	assert(field.robot(actor).health() == field.robot(actor).maxHealth());
	assert(field.robot(ally).health() == 85);
	assert(field.robot(diagonal).health() == 100);
	assert(field.robot(actor).energy() == 8);
	assert(field.robot(actor).remainingMovement() == 3);
	assert(area.apply(field, actor, 0, 0));
	assert(field.robot(ally).health() == 70);
	area.upgrade();
	assert(area.apply(field, actor, 0, 0));
	assert(field.robot(diagonal).health() == 85);
	assert(field.robot(ally).statusCount() == 1);
	assert(dynamic_cast<const Overload*>(&field.robot(ally).status(0)));
	assert(!area.apply(field, actor, 0, 0));
	Field rangedField(12, 12, false);
	int caster = rangedField.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	int target = rangedField.addRobot(Robot(Robot::Side::Enemy, 100), 1, 4);
	rangedField.addRobot(Robot(Robot::Side::Enemy, 100), 1, 5);
	rangedField.setTerrain(1, 2, false);
	RangedAttack ranged;
	assert(!ranged.apply(rangedField, caster, 1, 5));
	assert(!ranged.apply(rangedField, caster, 1, 1));
	assert(!ranged.apply(rangedField, caster, -1, 1));
	assert(!ranged.apply(rangedField, caster, 2, 1));
	assert(rangedField.robot(caster).energy() == 10);
	assert(ranged.apply(rangedField, caster, 1, 4));
	assert(rangedField.robot(target).health() == 80);
	ranged.upgrade();
	assert(ranged.apply(rangedField, caster, 1, 4));
	assert(rangedField.robot(target).health() == 50);
	assert(rangedField.robot(target).statusCount() == 1);
	assert(dynamic_cast<const Burning*>(&rangedField.robot(target).status(0)));
	assert(rangedField.robot(caster).remainingMovement() == 3);
	Field empty(8, 8, false);
	empty.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	assert(!area.apply(empty, 0, 1, 1));
	assert(empty.robot(0).energy() == 10);
	int friendly = empty.addRobot(Robot(Robot::Side::Friendly, 1), 1, 2);
	assert(area.apply(empty, 0, 0, 0));
	assert(!empty.robot(friendly).alive());
	assert(empty.robot(0).experience() == 0 && empty.robot(0).rank() == 1);
}

void TestSuite::statuses() {
	Field field(12, 12, false);
	int id = field.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	field.addAbility(id, std::make_unique<Teleportation>());
	field.beginTurn(id);
	field.addStatus(id, std::make_unique<Slowing>());
	assert(!field.move(id, 1, 2));
	assert(!field.applyAbility(id, 0, 1, 6));
	assert(field.robot(id).energy() == 10);
	field.finishTurn(id);
	assert(field.robot(id).canMove());
	field.beginTurn(id);
	field.finishTurn(id);
	assert(field.robot(id).canMove());
	field.addStatus(id, std::make_unique<Slowing>());
	field.addStatus(id, std::make_unique<Slowing>());
	assert(field.robot(id).statusCount() == 1);
	int neighbor = field.addRobot(Robot(Robot::Side::Enemy, 100), 2, 1);
	assert(field.interact(id, neighbor));
	assert(field.robot(neighbor).health() == 75);
	field.beginTurn(id);
	field.finishTurn(id);
	assert(!field.robot(id).canMove());
	field.beginTurn(id);
	field.finishTurn(id);
	assert(field.robot(id).canMove());
	field.addStatus(id, std::make_unique<Overload>());
	field.addStatus(id, std::make_unique<Overload>());
	assert(field.robot(id).statusCount() == 1);
	assert(!field.applyAbility(id, 0, 1, 6));
	assert(field.robot(id).energy() == 10);
	assert(field.robot(id).statusCount() == 0);
	assert(field.applyAbility(id, 0, 1, 6));
	assert(field.robot(id).energy() == 5);
	field.addStatus(id, std::make_unique<Shield>(10));
	field.takeDamage(id, 5);
	field.takeDamage(id, 10);
	assert(field.robot(id).health() == 100);
	assert(field.robot(id).statusCount() == 1);
	field.addStatus(id, std::make_unique<Shield>(5));
	field.takeDamage(id, 16);
	assert(field.robot(id).health() == 99);
	assert(field.robot(id).statusCount() == 0);
	field.addStatus(id, std::make_unique<Burning>(1));
	field.addStatus(id, std::make_unique<Burning>(2));
	for (int tick = 0; tick < 3; ++tick) {
		field.finishTurn(id);
		assert(field.robot(id).health() == 99 - (tick + 1) * Burning::Damage);
	}
	assert(field.robot(id).statusCount() == 0);
	field.addStatus(id, std::make_unique<Burning>(2));
	field.addStatus(id, std::make_unique<Shield>(Burning::Damage));
	field.finishTurn(id);
	assert(field.robot(id).health() == 84);
	field.finishTurn(id);
	assert(field.robot(id).health() == 84);
	assert(field.robot(id).statusCount() == 1);
	int attacker = field.addRobot(Robot(Robot::Side::Enemy), 1, 5);
	field.addStatus(id, std::make_unique<Shield>(5));
	assert(field.interact(attacker, id));
	assert(field.robot(id).health() == 69);
	assert(field.robot(id).statusCount() == 0);
	field.addStatus(id, std::make_unique<Shield>(10));
	field.addAbility(attacker, std::make_unique<RangedAttack>());
	assert(field.applyAbility(attacker, 1, 1, 6));
	assert(field.robot(id).health() == 59);
	Robot saturated(Robot::Side::Friendly);
	saturated.addStatus(std::make_unique<Shield>(std::numeric_limits<int>::max()));
	saturated.addStatus(std::make_unique<Shield>(1));
	saturated.takeDamage(std::numeric_limits<int>::max());
	assert(saturated.health() == 100);
	saturated.addStatus(std::make_unique<Slowing>(std::numeric_limits<int>::max()));
	saturated.addStatus(std::make_unique<Slowing>());
	assert(!saturated.canMove());
	saturated.addStatus(std::make_unique<Burning>(std::numeric_limits<int>::max()));
	saturated.addStatus(std::make_unique<Burning>(1));
	Field saturatedField(8, 8, false);
	int saturatedId = saturatedField.addRobot(std::move(saturated), 1, 1);
	saturatedField.finishTurn(saturatedId);
	assert(saturatedField.robot(saturatedId).health() == 100);
	for (int invalid = 0; invalid < 3; ++invalid) {
		bool rejected = false;
		try {
			if (invalid == 0) { Burning status(0); }
			if (invalid == 1) { Shield status(0); }
			if (invalid == 2) { Slowing status(0); }
		} catch (const std::invalid_argument&) {
			rejected = true;
		}
		assert(rejected);
	}
}

void TestSuite::cells() {
	Field field(12, 12, false);
	int a = field.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	int b = field.addRobot(Robot(Robot::Side::Friendly), 2, 2);
	field.addCellStatus(1, 2, std::make_unique<Shield>(10));
	field.addCellStatus(1, 2, std::make_unique<Burning>(2));
	assert(field.move(a, 1, 2));
	assert(field.robot(a).statusCount() == 2);
	assert(field.cell(1, 2).statusCount() == 1);
	assert(field.teleport(a, 1, 3));
	assert(field.move(b, 1, 2));
	assert(field.cell(1, 2).statusCount() == 0);
	assert(field.robot(b).statusCount() == 1);
	field.takeDamage(a, 11);
	assert(field.robot(b).statusCount() == 1);
	assert(field.robot(b).health() == 100);
	std::string independent = field.robot(b).status(0).name();
	field.finishTurn(a);
	assert(field.robot(b).status(0).name() == independent);
	field.addCellStatus(1, 4, std::make_unique<Slowing>());
	Teleportation teleportation;
	assert(teleportation.apply(field, a, 1, 4));
	assert(!field.robot(a).canMove());
	assert(field.cell(1, 4).statusCount() == 0);
	assert(field.row(a) == 1 && field.column(a) == 4);
	assert(field.cell(1, 3).robotId() == Robot::NoRobotId);
	assert(field.cell(1, 4).robotId() == a);
	bool rejected = false;
	try {
		field.addCellStatus(0, 0, std::make_unique<Overload>());
	} catch (const std::invalid_argument&) { rejected = true; }
	assert(rejected);
	field.addCellStatus(4, 4, std::make_unique<Shield>(10));
	field.addCellStatus(5, 5, std::make_unique<Shield>(1));
	field.addCellStatus(5, 5, std::make_unique<Overload>());
	rejected = false;
	try {
		field.addCellStatus(5, 5, std::make_unique<Slowing>());
	} catch (const std::invalid_argument&) { rejected = true; }
	assert(rejected);
	field.setTerrain(4, 4, false);
	assert(field.cell(4, 4).statusCount() == 0);
	int counts[3] = {0, 0, 0};
	for (int sample = 0; sample < 12; ++sample) {
		Field random(30, 30);
		for (int row = 0; row < random.rows(); ++row) {
			for (int column = 0; column < random.columns(); ++column) {
				int count = random.cell(row, column).statusCount();
				assert(count >= 0 && count <= 2);
				if (!random.cell(row, column).passable()) {
					assert(count == 0);
				} else {
					++counts[count];
				}
			}
		}
	}
	assert(counts[0] > counts[1] && counts[1] > counts[2]);
	auto game = create();
	for (int row = 0; row < game.state().field().rows(); ++row) {
		for (int column = 0; column < game.state().field().columns(); ++column) {
			if (!game.state().field().cell(row, column).passable()) {
				assert(game.state().field().cell(row, column).statusCount() == 0);
			}
		}
	}
}

void TestSuite::enemies() {
	Field field(30, 30, false);
	field.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	Robot healer(Robot::Side::Enemy, 100);
	if (healer.ability(0).kind() != Ability::Kind::Healing) {
		healer.addAbility(std::make_unique<Healing>());
	}
	int healing = field.addRobot(std::move(healer), 20, 20);
	field.takeDamage(healing, 60);
	EnemyController::useAbilities(field, healing);
	assert(field.robot(healing).health() == 100);
	assert(field.robot(healing).energy() == 1);
	Robot teleporter(Robot::Side::Enemy, 100, 5, 1, 30);
	if (teleporter.ability(0).kind() != Ability::Kind::Teleportation) {
		teleporter.addAbility(std::make_unique<Teleportation>());
	}
	int teleport = field.addRobot(std::move(teleporter), 1, 20);
	int index = AbilityCatalog::find(field.robot(teleport), Ability::Kind::Teleportation);
	for (int i = 0; i < 4; ++i) {
		field.upgradeAbility(teleport, index);
	}
	EnemyController::useAbilities(field, teleport);
	assert(field.distanceTo(teleport, 1, 1) == 1);
	assert(field.robot(teleport).energy() == 6);
	assert(field.robot(teleport).remainingMovement() == 1);
	EnemyController::useAbilities(field, teleport);
	assert(field.robot(teleport).energy() == 6);
	auto game = create(false);
	for (int id = 2; id < game.state().field().robotCount(); ++id) {
		const Robot& robot = game.state().field().robot(id);
		assert(robot.abilityCount() == 1);
		assert(robot.ability(0).kind() == Ability::Kind::Healing
			|| robot.ability(0).kind() == Ability::Kind::Teleportation);
	}
	int count = game.state().field().robotCount();
	for (int tick = 0; tick < 5; ++tick) {
		game.state_->factory_.advance();
	}
	assert(game.state().field().robotCount() == count + 1);
	assert(game.state().field().robot(count).abilityCount() == 1);
	assert(game.state().field().robot(count).ability(0).kind() == Ability::Kind::Healing
		|| game.state().field().robot(count).ability(0).kind() == Ability::Kind::Teleportation);
	game.state_->computerTurn();
}

std::string TestSuite::runGame(Game<FixedLevels>& game, const std::string& input) {
	std::istringstream source(input);
	std::ostringstream output;
	auto* previousInput = std::cin.rdbuf(source.rdbuf());
	auto* previousOutput = std::cout.rdbuf(output.rdbuf());
	std::cin.clear();
	InputSystem controls;
	ConsoleView<> view;
	Logger<> logger(0);
	std::unique_ptr<SaveSystem> pending;
	ConsoleSession<ConsoleView<>, SingleLogFile> controller(controls, view, logger, pending);
	game.run(controller);
	std::cin.rdbuf(previousInput);
	std::cout.rdbuf(previousOutput);
	std::cin.clear();
	return output.str();
}

void TestSuite::streams() {
	for (const auto& input : {"", "1\nr\n", "2\nr\n1\n", "4\nr\n1\n999999999999999999999\n"}) {
		auto game = create(false);
		runGame(game, input);
		assert(game.state().field().robot(0).energy() == 10);
	}
	for (const auto& input : {"Q\n", "2\nr\nq\n", "4\nr\n1\nQ\n"}) {
		auto game = create(false);
		runGame(game, input);
		assert(game.state().field().robot(0).energy() == 10);
	}
	auto output = create(false);
	std::string text = runGame(output, "invalid\n2\nr\n1\n1 6\nq\n");
	assert(text.find("нумерация строк и столбцов с 0") != std::string::npos);
	assert(text.find("Телепортация — 5 энергии") != std::string::npos);
	assert(text.find("4 — Дальний удар") != std::string::npos);
	assert(output.state().field().column(0) == 6);
	assert(output.state().field().robot(0).energy() == 5);
	auto rewardEof = create(false);
	assert(send(rewardEof, "1"));
	rewardEof.state_->field_.addRobot(Robot(Robot::Side::Enemy, 1), 1, 2);
	assert(send(rewardEof, "d"));
	runGame(rewardEof, "");
	assert(rewardEof.state_->menu_.rewardsPending());
	assert(!send(rewardEof, "Q"));
}

void TestSuite::endings() {
	auto lost = create(false);
	assert(send(lost, "1"));
	lost.state_->field_.takeDamage(2, 40);
	lost.state_->field_.takeDamage(3, 40);
	lost.state_->field_.takeDamage(1, 80);
	lost.state_->field_.takeDamage(0, 96);
	lost.state_->field_.addStatus(0, std::make_unique<Burning>(1));
	assert(send(lost, "e"));
	assert(lost.state().lost());
	assert(!lost.state().won());
	assert(lost.state().field().cell(1, 1).robotId() == Robot::NoRobotId);
	assert(runGame(lost, "").find("Поражение") != std::string::npos);
	auto won = create(false);
	assert(send(won, "1"));
	won.state_->field_.takeDamage(2, 40);
	won.state_->field_.takeDamage(3, 40);
	assert(won.state_->field_.teleport(0, 5, 6));
	assert(send(won, "f"));
	assert(won.state().won());
	assert(runGame(won, "").find("Победа") != std::string::npos);
	auto burnVictory = create(false);
	assert(send(burnVictory, "1"));
	burnVictory.state_->field_.takeDamage(2, 39);
	burnVictory.state_->field_.spendEnergy(2, 10);
	burnVictory.state_->field_.takeDamage(3, 40);
	burnVictory.state_->field_.addStatus(2, std::make_unique<Burning>(1));
	assert(burnVictory.state_->field_.teleport(0, 5, 6));
	assert(send(burnVictory, "f"));
	assert(send(burnVictory, "e"));
	assert(burnVictory.state().won());
	assert(burnVictory.state().field().cell(2, 6).robotId() == Robot::NoRobotId);
	auto attackVictory = create(false);
	assert(send(attackVictory, "3"));
	attackVictory.state_->field_.takeDamage(2, 40);
	attackVictory.state_->field_.takeDamage(3, 40);
	assert(attackVictory.state_->field_.teleport(0, 5, 6));
	assert(send(attackVictory, "f"));
	attackVictory.state_->field_.addRobot(Robot(Robot::Side::Enemy, 1), 5, 5);
	assert(send(attackVictory, "r"));
	assert(send(attackVictory, "1"));
	assert(attackVictory.state().won());
	assert(attackVictory.state_->menu_.rewardsPending());
	assert(send(attackVictory, "4"));
	assert(!attackVictory.state_->menu_.active());
	assert(runGame(attackVictory, "").find("Победа") != std::string::npos);
}

void TestSuite::inventoryOwnership() {
	using Item = Inventory::Item;
	Field field(12, 12, false);
	int player = field.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	int guide = field.addRobot(Robot(Robot::Side::Friendly), 2, 1);
	int enemy = field.addRobot(Robot(Robot::Side::Enemy), 3, 1);
	assert(field.robot(player).hasInventory());
	assert(!field.robot(guide).hasInventory());
	assert(!field.robot(enemy).hasInventory());
	bool missingInventoryRejected = false;
	try {
		field.robot(guide).inventory();
	} catch (const std::logic_error&) {
		missingInventoryRejected = true;
	}
	assert(missingInventoryRejected);
	field.addCellStatus(2, 2, std::make_unique<ItemGrant>(Item::Health));
	field.addCellStatus(3, 2, std::make_unique<ItemGrant>(Item::Energy));
	assert(field.move(guide, 2, 2));
	assert(field.move(enemy, 3, 2));
	assert(field.cell(2, 2).statusCount() == 0);
	assert(field.cell(3, 2).statusCount() == 0);
	assert(!field.robot(guide).hasInventory() && !field.robot(enemy).hasInventory());
	assert(!field.useItem(guide, Item::Health));
	assert(!field.useItem(enemy, Item::Energy));
	assert(field.robot(player).inventory().count(Item::Health) == 0);
	field.addCellStatus(1, 2, std::make_unique<ItemGrant>(Item::Health));
	assert(field.move(player, 1, 2));
	assert(field.robot(player).inventory().count(Item::Health) == 1);
	assert(field.robot(player).statusCount() == 0);
	assert(field.cell(1, 2).statusCount() == 0);
	field.addCellStatus(1, 6, std::make_unique<ItemGrant>(Item::Energy));
	Teleportation teleportation;
	assert(teleportation.apply(field, player, 1, 6));
	assert(field.robot(player).inventory().count(Item::Energy) == 1);
	assert(field.cell(1, 6).statusCount() == 0);
	ItemGrant source(Item::Attack);
	auto first = source.clone();
	auto second = source.clone();
	assert(first->name() == source.name() && second->name() == source.name());
	assert(!source.merge(*first));
	field.addStatus(player, std::move(first));
	field.addStatus(player, std::move(second));
	assert(field.robot(player).inventory().count(Item::Attack) == 2);
	assert(!source.expired());
	Robot nobody(Robot::Side::Friendly);
	source.onApply(nobody);
	source.onApply(nobody);
	assert(source.expired());
	assert(!nobody.hasInventory());
	auto exhausted = source.clone();
	assert(exhausted->expired());
	field.addStatus(player, std::move(exhausted));
	assert(field.robot(player).inventory().count(Item::Attack) == 2);
	for (int turn = 0; turn < 4; ++turn) {
		field.beginTurn(player);
		field.finishTurn(player);
	}
	assert(field.robot(player).inventory().count(Item::Attack) == 2);
	field.addCellStatus(1, 7, std::make_unique<ItemGrant>(Item::Attack));
	field.addCellStatus(1, 7, std::make_unique<ItemGrant>(Item::Attack));
	assert(field.move(player, 1, 7));
	assert(field.robot(player).inventory().count(Item::Attack) == 4);
	assert(field.cell(1, 7).statusCount() == 1);
	assert(field.teleport(player, 1, 8));
	assert(field.move(player, 1, 7));
	assert(field.robot(player).inventory().count(Item::Attack) == 5);
	assert(field.cell(1, 7).statusCount() == 0);
	int observed = 0;
	for (int sample = 0; sample < 4; ++sample) {
		Field generated(30, 30);
		for (int row = 1; row < 29; ++row) {
			for (int column = 1; column < 29; ++column) {
				const Cell& cell = generated.cell(row, column);
				assert(cell.statusCount() <= 2);
				for (int index = 0; index < cell.statusCount(); ++index) {
					if (dynamic_cast<const ItemGrant*>(&cell.status(index))) {
						for (int type = 0; type < Inventory::ItemCount; ++type) {
							if (cell.status(index).name() == ItemGrant(static_cast<Item>(type)).name()) {
								observed |= 1 << type;
							}
						}
					}
				}
			}
		}
	}
	assert(observed == 7);
	auto game = create(false);
	for (int tick = 0; tick < 5; ++tick) {
		game.state_->factory_.advance();
	}
	for (int id = 1; id < game.state().field().robotCount(); ++id) {
		assert(!game.state().field().robot(id).hasInventory());
	}
}

void TestSuite::inventoryResources() {
	using Item = Inventory::Item;
	Field field(12, 12, false);
	field.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	field.addStatus(0, std::make_unique<ItemGrant>(Item::Health));
	field.addStatus(0, std::make_unique<ItemGrant>(Item::Health));
	field.addStatus(0, std::make_unique<ItemGrant>(Item::Energy));
	field.addStatus(0, std::make_unique<ItemGrant>(Item::Energy));
	assert(field.robot(0).hasInventory());
	const Inventory& inventory = field.robot(0).inventory();
	assert(!field.useItem(0, Item::Health));
	assert(!field.useItem(0, Item::Energy));
	assert(inventory.count(Item::Health) == 2 && inventory.count(Item::Energy) == 2);
	field.takeDamage(0, 50);
	assert(field.useItem(0, Item::Health));
	assert(field.robot(0).health() == 80);
	assert(inventory.count(Item::Health) == 1);
	assert(field.useItem(0, Item::Health));
	assert(field.robot(0).health() == 100);
	assert(inventory.count(Item::Health) == 0);
	field.spendEnergy(0, 9);
	field.spendMovement(0, 3);
	assert(field.useItem(0, Item::Energy));
	assert(field.robot(0).energy() == 6);
	assert(field.useItem(0, Item::Energy));
	assert(field.robot(0).energy() == 10);
	assert(inventory.count(Item::Energy) == 0);
	assert(field.robot(0).remainingMovement() == 0);
	assert(!field.useItem(0, Item::Energy));
	field.addStatus(0, std::make_unique<Overload>());
	field.addStatus(0, std::make_unique<ItemGrant>(Item::Health));
	field.takeDamage(0, 30);
	assert(field.useItem(0, Item::Health));
	assert(field.robot(0).health() == 100);
	assert(field.robot(0).statusCount() == 1);
	field.addAbility(0, std::make_unique<Healing>());
	assert(!field.applyAbility(0, 0, 0, 0));
	assert(field.robot(0).statusCount() == 0);
	assert(field.robot(0).energy() == 10);
	field.addStatus(0, std::make_unique<ItemGrant>(Item::Health));
	field.addStatus(0, std::make_unique<ItemGrant>(Item::Energy));
	field.addStatus(0, std::make_unique<ItemGrant>(Item::Attack));
	field.takeDamage(0, std::numeric_limits<int>::max());
	for (auto item : {Item::Health, Item::Energy, Item::Attack}) {
		assert(!field.useItem(0, item));
		assert(inventory.count(item) == 1);
	}
	assert(!field.robot(0).alive());
	Inventory quantities;
	assert(quantities.add(Item::Health, std::numeric_limits<int>::max()));
	assert(!quantities.add(Item::Health));
	assert(quantities.count(Item::Health) == std::numeric_limits<int>::max());
	assert(!quantities.add(Item::Health, -1));
	assert(!quantities.add(Item::Count));
	Robot outsider(Robot::Side::Friendly);
	assert(!quantities.use(Item::Health, outsider));
	assert(!field.useItem(0, static_cast<Item>(-1)));
}

void TestSuite::inventoryBoost() {
	using Item = Inventory::Item;
	Field field(12, 12, false);
	field.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	int guide = field.addRobot(Robot(Robot::Side::Friendly), 1, 2);
	int enemy = field.addRobot(Robot(Robot::Side::Enemy, 200, 5), 2, 1);
	field.beginTurn(0);
	field.addStatus(0, std::make_unique<ItemGrant>(Item::Attack));
	field.addStatus(0, std::make_unique<ItemGrant>(Item::Attack));
	field.takeDamage(guide, 60);
	assert(field.useItem(0, Item::Attack));
	assert(field.robot(0).hasInventory());
	const Inventory& inventory = field.robot(0).inventory();
	assert(inventory.attackTurns() == Inventory::AttackDuration);
	assert(inventory.attackBonus() == Inventory::AttackIncrease);
	assert(field.robot(0).attack() == 35);
	assert(field.interact(0, guide));
	assert(field.robot(guide).health() == 75);
	assert(field.interact(0, enemy));
	assert(field.robot(enemy).health() == 165);
	field.addAbility(0, std::make_unique<RangedAttack>());
	field.addAbility(0, std::make_unique<Healing>());
	field.takeDamage(0, 40);
	assert(field.applyAbility(0, 0, 2, 1));
	assert(field.robot(enemy).health() == 145);
	assert(field.applyAbility(0, 1, 0, 0));
	assert(field.robot(0).health() == 80);
	field.beginTurn(guide);
	field.finishTurn(guide);
	assert(inventory.attackTurns() == 3);
	field.finishTurn(0);
	assert(inventory.attackTurns() == 2);
	field.finishTurn(0);
	assert(inventory.attackTurns() == 2);
	field.beginTurn(0);
	assert(field.useItem(0, Item::Attack));
	assert(inventory.attackTurns() == 5 && inventory.attackBonus() == 10);
	field.damageFrom(0, enemy, std::numeric_limits<int>::max());
	assert(field.robot(0).rank() == 2);
	assert(field.robot(0).attack() == 40);
	field.finishTurn(0);
	assert(inventory.attackTurns() == 4);
	for (int turn = 0; turn < 4; ++turn) {
		field.beginTurn(0);
		field.finishTurn(0);
	}
	assert(inventory.attackTurns() == 0 && inventory.attackBonus() == 0);
	assert(field.robot(0).attack() == 30);
	Field capped(8, 8, false);
	capped.addRobot(Robot(Robot::Side::Friendly, 100, std::numeric_limits<int>::max() - 5), 1, 1);
	capped.addStatus(0, std::make_unique<ItemGrant>(Item::Attack));
	assert(capped.useItem(0, Item::Attack));
	assert(capped.robot(0).attack() == std::numeric_limits<int>::max());
	capped.addRobot(Robot(Robot::Side::Enemy, 1), 1, 2);
	capped.damageFrom(0, 1, 1);
	assert(capped.robot(0).attack() == std::numeric_limits<int>::max());
	for (int turn = 0; turn < 3; ++turn) {
		capped.beginTurn(0);
		capped.finishTurn(0);
	}
	assert(capped.robot(0).attack() == std::numeric_limits<int>::max());
	capped.addStatus(0, std::make_unique<ItemGrant>(Item::Attack));
	assert(!capped.useItem(0, Item::Attack));
	assert(capped.robot(0).inventory().count(Item::Attack) == 1);
}

void TestSuite::inventoryMenu() {
	using Item = Inventory::Item;
	auto game = create(false);
	assert(send(game, "1"));
	game.state_->field_.takeDamage(2, 40);
	game.state_->field_.takeDamage(3, 40);
	game.state_->field_.takeDamage(0, 40);
	game.state_->field_.spendEnergy(0, 5);
	game.state_->field_.spendMovement(0, 3);
	for (auto item : {Item::Health, Item::Energy, Item::Attack}) {
		game.state_->field_.addStatus(0, std::make_unique<ItemGrant>(item));
	}
	assert(send(game, "I"));
	assert(game.state_->inventoryMenu_.active());
	for (const auto& invalid : {"bad", "-1", "4", "1 trailing", "99999999999999999999999"}) {
		assert(send(game, invalid));
		assert(game.state_->inventoryMenu_.active());
	}
	assert(send(game, "0"));
	assert(!game.state_->inventoryMenu_.active());
	assert(game.state().field().robot(0).health() == 60);
	assert(game.state().field().robot(0).energy() == 5);
	for (const auto& choice : {"1", "2", "3"}) {
		assert(send(game, "i"));
		assert(send(game, choice));
		assert(!game.state_->inventoryMenu_.active());
		assert(game.state().turn() == 1);
		assert(game.state().field().robot(0).remainingMovement() == 0);
	}
	assert(game.state().field().robot(0).health() == 90);
	assert(game.state().field().robot(0).energy() == 10);
	assert(game.state().field().robot(0).attack() == 35);
	assert(game.state().field().robot(0).inventory().attackTurns() == 3);
	std::string output = runGame(game, "i\n0\nQ\n");
	assert(output.find("Инвентарь:") != std::string::npos);
	assert(output.find("Ремкомплект") != std::string::npos);
	assert(output.find("Бонус атаки: +10 (ходов: 3)") != std::string::npos);
	assert(send(game, "e"));
	assert(game.state().turn() == 2);
	assert(game.state().field().robot(0).inventory().attackTurns() == 2);
	assert(send(game, "d"));
	assert(game.state().field().column(0) == 2);
	for (const auto& input : {"", "1\ni\n", "1\ni\ninvalid\n", "1\ni\nQ\n", "1\ni\n0\nq\n"}) {
		auto flow = create(false);
		std::string text = runGame(flow, input);
		assert(text.find("Смена завершена") != std::string::npos);
		assert(flow.state().turn() == 1);
	}
}

void TestSuite::displayModes() {
	using Mode = ConsoleRenderer::Mode;
	Field field(12, 12, false);
	RobotFactory factory(field, 8, 8, 5);
	field.addRobot(Robot(Robot::Side::Friendly), 4, 4);
	field.addRobot(Robot(Robot::Side::Enemy), 4, 5);
	field.addRobot(Robot(Robot::Side::Friendly), 4, 3);
	field.addRobot(Robot(Robot::Side::Enemy), 9, 5);
	field.setTerrain(4, 6, false);
	field.setTerrain(1, 7, false);
	field.setTerrain(10, 1, false);
	field.setTerrain(1, 6, true, Cell::SlowMovementCost);
	ConsoleRenderer renderer;
	assert(renderer.styledSymbol(field, factory, 8, 8, Mode::Impassable) == "?");
	assert(field.teleport(0, 1, 5));
	assert(field.teleport(0, 8, 7));
	assert(field.teleport(0, 4, 4));
	field.addCellStatus(4, 4, std::make_unique<Overload>());
	field.addCellStatus(4, 5, std::make_unique<Overload>());
	field.addCellStatus(4, 3, std::make_unique<Overload>());
	field.addCellStatus(4, 7, std::make_unique<Overload>());
	field.addCellStatus(1, 6, std::make_unique<Overload>());
	field.addCellStatus(1, 10, std::make_unique<Overload>());
	assert(renderer.styledSymbol(field, factory, 4, 5, Mode::Enemies) == "\x1b[31mE\x1b[0m");
	assert(renderer.styledSymbol(field, factory, 4, 4, Mode::Enemies) == "@");
	assert(renderer.styledSymbol(field, factory, 4, 3, Mode::Enemies) == "+");
	assert(renderer.styledSymbol(field, factory, 4, 6, Mode::Impassable) == "\x1b[33m#\x1b[0m");
	assert(!field.visible(0, 1, 7) && field.cell(1, 7).known());
	assert(renderer.styledSymbol(field, factory, 1, 7, Mode::Impassable) == "\x1b[33m#\x1b[0m");
	assert(!field.visible(0, 8, 8) && field.cell(8, 8).known());
	assert(renderer.styledSymbol(field, factory, 8, 8, Mode::Impassable) == "\x1b[33mF\x1b[0m");
	assert(factory.disable(8, 7));
	assert(renderer.styledSymbol(field, factory, 8, 8, Mode::Impassable) == "\x1b[33mF\x1b[0m");
	assert(renderer.styledSymbol(field, factory, 4, 4, Mode::Statuses) == "\x1b[36m@\x1b[0m");
	assert(renderer.styledSymbol(field, factory, 4, 5, Mode::Statuses) == "\x1b[36mE\x1b[0m");
	assert(renderer.styledSymbol(field, factory, 4, 3, Mode::Statuses) == "\x1b[36m+\x1b[0m");
	assert(renderer.styledSymbol(field, factory, 4, 7, Mode::Statuses) == "\x1b[36m.\x1b[0m");
	assert(!field.visible(0, 1, 6) && field.cell(1, 6).known());
	assert(renderer.styledSymbol(field, factory, 1, 6, Mode::Statuses) == "~");
	for (Mode mode : {Mode::Standard, Mode::Enemies, Mode::Impassable, Mode::Statuses}) {
		assert(!renderer.modeName(mode).empty());
		assert(renderer.styledSymbol(field, factory, 9, 5, mode) == "?");
		assert(renderer.styledSymbol(field, factory, 1, 10, mode) == "?");
		assert(renderer.styledSymbol(field, factory, 10, 1, mode) == "?");
	}
	auto draw = [&](Mode mode) {
		std::ostringstream output;
		auto* previous = std::cout.rdbuf(output.rdbuf());
		renderer.draw(field, factory, 1, "", mode);
		std::cout.rdbuf(previous);
		return output.str();
	};
	auto map = [](const std::string& text) {
		auto start = text.find("Координаты:");
		auto end = text.find("Здоровье:", start);
		assert(start != std::string::npos && end != std::string::npos);
		std::string result;
		bool escape = false;
		for (char value : text.substr(start, end - start)) {
			if (value == '\x1b') {
				escape = true;
			} else if (escape) {
				if (value == 'm') {
					escape = false;
				}
			} else {
				result += value;
			}
		}
		assert(!escape);
		return result;
	};
	std::string standard = draw(Mode::Standard);
	assert(standard.find('\x1b') == std::string::npos);
	for (Mode mode : {Mode::Enemies, Mode::Impassable, Mode::Statuses}) {
		std::string output = draw(mode);
		assert(map(output) == map(standard));
		assert(output.find("Режим карты: " + renderer.modeName(mode)) != std::string::npos);
		assert(output.find("V: режим карты") != std::string::npos);
		for (int row = 0; row < field.rows(); ++row) {
			for (int column = 0; column < field.columns(); ++column) {
				std::string styled = renderer.styledSymbol(field, factory, row, column, mode);
				if (styled.find('\x1b') != std::string::npos) {
					assert(styled.substr(styled.size() - 4) == "\x1b[0m");
				}
			}
		}
	}
	assert(field.teleport(0, 4, 7));
	assert(field.cell(4, 7).statusCount() == 0);
	assert(field.robot(0).statusCount() == 1);
	assert(renderer.styledSymbol(field, factory, 4, 7, Mode::Statuses) == "@");
}

void TestSuite::displayCommand() {
	using Mode = ConsoleRenderer::Mode;
	auto game = create(false);
	assert(game.state_->displayMode_ == Mode::Standard);
	assert(send(game, "1"));
	game.state_->field_.spendMovement(0, 3);
	game.state_->field_.addStatus(0, std::make_unique<Burning>(2));
	game.state_->field_.addStatus(0, std::make_unique<Overload>());
	game.state_->field_.addStatus(0, std::make_unique<ItemGrant>(Inventory::Item::Attack));
	assert(game.state_->field_.useItem(0, Inventory::Item::Attack));
	auto state = [&]() {
		std::ostringstream result;
		result << game.state().turn() << ' ' << game.state().factory().active() << ' ' << game.state().field().robotCount();
		for (int id = 0; id < game.state().field().robotCount(); ++id) {
			const Robot& robot = game.state().field().robot(id);
			result << ' ' << game.state().field().row(id) << ' ' << game.state().field().column(id)
				<< ' ' << robot.health() << ' ' << robot.energy() << ' ' << robot.remainingMovement()
				<< ' ' << robot.attack() << ' ' << robot.experience() << ' ' << robot.rank();
			for (int index = 0; index < robot.statusCount(); ++index) {
				result << ' ' << robot.status(index).name();
			}
			if (robot.hasInventory()) {
				result << ' ' << robot.inventory().attackTurns();
				for (int type = 0; type < Inventory::ItemCount; ++type) {
					result << ' ' << robot.inventory().count(static_cast<Inventory::Item>(type));
				}
			}
		}
		for (int row = 0; row < game.state().field().rows(); ++row) {
			for (int column = 0; column < game.state().field().columns(); ++column) {
				const Cell& cell = game.state().field().cell(row, column);
				result << ' ' << cell.robotId() << ' ' << cell.known() << ' ' << cell.statusCount();
			}
		}
		return result.str();
	};
	std::string before = state();
	for (Mode expected : {Mode::Enemies, Mode::Impassable, Mode::Statuses, Mode::Standard}) {
		assert(send(game, expected == Mode::Enemies ? "V" : "v"));
		assert(game.state_->displayMode_ == expected);
		assert(state() == before);
	}
	auto menus = create(false);
	assert(send(menus, "V"));
	assert(menus.state_->menu_.active());
	assert(send(menus, "2"));
	assert(send(menus, "i"));
	assert(send(menus, "V"));
	assert(menus.state_->inventoryMenu_.active());
	assert(send(menus, "0"));
	assert(send(menus, "r"));
	assert(send(menus, "v"));
	assert(send(menus, "1"));
	assert(send(menus, "v"));
	assert(send(menus, "1 6"));
	assert(menus.state().field().column(0) == 6);
	assert(menus.state().field().robot(0).energy() == 5);
	assert(menus.state().turn() == 1);
	assert(menus.state_->displayMode_ == Mode::Standard);
	std::string output = runGame(menus, "V\nQ\n");
	assert(output.find("Режим карты: Подсветка врагов") != std::string::npos);
}

void TestSuite::slowingTurns() {
	Field field(12, 12, false);
	field.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	field.addRobot(Robot(Robot::Side::Enemy), 4, 4);
	field.addAbility(0, std::make_unique<Teleportation>());
	field.beginTurn(0);
	field.addCellStatus(1, 2, std::make_unique<Slowing>());
	assert(field.move(0, 1, 2));
	assert(!field.move(0, 1, 3));
	assert(!field.applyAbility(0, 0, 1, 6));
	assert(field.robot(0).energy() == 10);
	field.endTurn(0);
	assert(!field.robot(0).turnActive());
	field.beginTurn(1);
	field.endTurn(1);
	field.finishTurn(1);
	assert(!field.robot(0).canMove());
	field.finishTurn(0);
	assert(field.robot(0).canMove());
	field.addStatus(0, std::make_unique<Slowing>());
	field.finishTurn(0);
	assert(!field.robot(0).canMove());
	field.beginTurn(0);
	assert(!field.move(0, 1, 3));
	field.addStatus(0, std::make_unique<Slowing>());
	field.endTurn(0);
	field.finishTurn(0);
	assert(!field.robot(0).canMove());
	field.finishTurn(0);
	assert(!field.robot(0).canMove());
	field.beginTurn(0);
	field.endTurn(0);
	field.finishTurn(0);
	assert(field.robot(0).canMove());
	field.beginTurn(1);
	field.addCellStatus(4, 5, std::make_unique<Slowing>());
	assert(field.move(1, 4, 5));
	assert(!field.teleport(1, 4, 6));
	field.endTurn(1);
	field.addStatus(1, std::make_unique<Slowing>());
	field.finishTurn(1);
	assert(!field.robot(1).canMove());
	field.finishTurn(1);
	assert(!field.robot(1).canMove());
	field.beginTurn(1);
	field.endTurn(1);
	field.finishTurn(1);
	assert(field.robot(1).canMove());
	auto game = create(false);
	assert(send(game, "1"));
	game.state_->field_.takeDamage(2, 40);
	game.state_->field_.takeDamage(3, 40);
	game.state_->field_.addCellStatus(1, 2, std::make_unique<Slowing>());
	assert(send(game, "d"));
	assert(!game.state().field().robot(0).canMove());
	assert(send(game, "e"));
	assert(game.state().field().robot(0).turnActive());
	assert(game.state().field().robot(0).canMove());
	assert(send(game, "d"));
	assert(game.state().field().column(0) == 3);
	auto enemy = create(false);
	assert(send(enemy, "1"));
	enemy.state_->field_.takeDamage(3, 40);
	enemy.state_->field_.spendEnergy(2, 10);
	enemy.state_->field_.addCellStatus(1, 6, std::make_unique<Slowing>());
	enemy.state_->computerTurn();
	assert(!enemy.state().field().robot(2).turnActive());
	assert(!enemy.state().field().robot(2).canMove());
	enemy.state_->field_.finishTurn(2);
	assert(enemy.state().field().robot(2).canMove());
}

void TestSuite::burningExperience() {
	Field field(12, 12, false);
	field.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	int target = field.addRobot(Robot(Robot::Side::Enemy, 25), 1, 3);
	RangedAttack ranged;
	assert(ranged.apply(field, 0, 1, 3));
	assert(field.robot(target).health() == 5);
	field.addRobot(Robot(Robot::Side::Friendly), 2, 1);
	RobotFactory factory(field, 8, 8, 1);
	assert(factory.advance());
	for (int row = 3; row < 7; ++row) {
		for (int column = 1; column < 7; ++column) {
			field.addRobot(Robot(Robot::Side::Friendly), row, column);
		}
	}
	field.finishTurn(target);
	assert(!field.robot(target).alive());
	assert(field.robot(0).rank() == 2 && field.robot(0).experience() == 0);
	for (int tick = 0; tick < 4; ++tick) {
		field.finishTurn(target);
	}
	assert(field.robot(0).rank() == 2 && field.robot(0).experience() == 0);
	Field ally(8, 8, false);
	ally.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	ally.addRobot(Robot(Robot::Side::Friendly, 25), 1, 2);
	assert(ranged.apply(ally, 0, 1, 2));
	ally.finishTurn(1);
	assert(!ally.robot(1).alive());
	assert(ally.robot(0).rank() == 1 && ally.robot(0).experience() == 0);
	Field cell(8, 8, false);
	cell.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	cell.addRobot(Robot(Robot::Side::Enemy, 5), 3, 3);
	cell.addCellStatus(3, 4, std::make_unique<Burning>(3));
	assert(cell.move(1, 3, 4));
	cell.finishTurn(1);
	assert(!cell.robot(1).alive());
	assert(cell.robot(0).rank() == 1 && cell.robot(0).experience() == 0);
	Field dead(8, 8, false);
	dead.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	dead.addRobot(Robot(Robot::Side::Enemy, 25), 1, 2);
	assert(ranged.apply(dead, 0, 1, 2));
	dead.takeDamage(0, 100);
	dead.finishTurn(1);
	assert(!dead.robot(1).alive());
	assert(dead.robot(0).rank() == 1 && dead.robot(0).experience() == 0);
	Field invalid(8, 8, false);
	invalid.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	invalid.addRobot(Robot(Robot::Side::Enemy, 10), 2, 2);
	invalid.addStatus(1, std::make_unique<Burning>(2, 999));
	invalid.finishTurn(1);
	invalid.finishTurn(1);
	assert(!invalid.robot(1).alive() && invalid.robot(0).rank() == 1);
	Field shield(8, 8, false);
	shield.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	shield.addRobot(Robot(Robot::Side::Enemy, 5), 1, 2);
	shield.addStatus(1, std::make_unique<Shield>(5));
	shield.addStatus(1, std::make_unique<Burning>(1, 0));
	shield.finishTurn(1);
	assert(shield.robot(1).alive() && shield.robot(1).health() == 5);
	assert(shield.robot(0).rank() == 1);
	shield.takeDamage(1, 6);
	shield.addStatus(1, std::make_unique<Burning>(1, 0));
	shield.finishTurn(1);
	assert(!shield.robot(1).alive() && shield.robot(0).rank() == 2);
	Field merged(8, 8, false);
	merged.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	merged.addRobot(Robot(Robot::Side::Friendly), 1, 2);
	merged.addRobot(Robot(Robot::Side::Enemy, 10), 2, 2);
	merged.addStatus(2, std::make_unique<Burning>(1, 0));
	merged.addStatus(2, std::make_unique<Burning>(1, 1));
	assert(merged.robot(2).statusCount() == 1);
	merged.finishTurn(2);
	merged.finishTurn(2);
	assert(!merged.robot(2).alive());
	assert(merged.robot(0).rank() == 1 && merged.robot(0).experience() == 0);
	assert(merged.robot(1).rank() == 2);
	int sourceLess = merged.addRobot(Robot(Robot::Side::Enemy, 10), 2, 3);
	merged.addStatus(sourceLess, std::make_unique<Burning>(1, 0));
	merged.addStatus(sourceLess, std::make_unique<Burning>(1));
	merged.finishTurn(sourceLess);
	merged.finishTurn(sourceLess);
	assert(!merged.robot(sourceLess).alive() && merged.robot(0).rank() == 1);
	int attributed = merged.addRobot(Robot(Robot::Side::Enemy, 10), 2, 4);
	merged.addStatus(attributed, std::make_unique<Burning>(1));
	merged.addStatus(attributed, std::make_unique<Burning>(1, 0));
	merged.finishTurn(attributed);
	merged.finishTurn(attributed);
	assert(!merged.robot(attributed).alive() && merged.robot(0).rank() == 2);
	auto rewards = create(false);
	assert(send(rewards, "4"));
	rewards.state_->field_.spendEnergy(2, 10);
	rewards.state_->field_.takeDamage(2, 15);
	assert(rewards.state_->field_.teleport(0, 1, 6));
	assert(send(rewards, "r"));
	assert(send(rewards, "1"));
	assert(send(rewards, "2 6"));
	assert(!rewards.state_->menu_.rewardsPending());
	assert(send(rewards, "e"));
	assert(!rewards.state().field().robot(2).alive());
	assert(rewards.state().field().robot(0).rank() == 2);
	assert(rewards.state_->menu_.rewardsPending());
	assert(send(rewards, "1"));
	assert(!rewards.state_->menu_.rewardsPending());
}

void TestSuite::run() {
	ownership();
	playerAbilities();
	commandsAndRewards();
	attacks();
	statuses();
	cells();
	enemies();
	streams();
	endings();
	inventoryOwnership();
	inventoryResources();
	inventoryBoost();
	inventoryMenu();
	displayModes();
	displayCommand();
	slowingTurns();
	burningExperience();
	std::cout << "All mandatory lab2 tests passed\n";
}

int main() {
	TestSuite::run();
}

bool TestSuite::send(Game<FixedLevels>& state, const std::string& line) { return state.command(InputSystem().decode(line, state.state().selecting())); }

Game<FixedLevels> TestSuite::create(bool statuses) {
	auto source = FixedLevels::restore("NIGHT_SHIFT_LEVELS 1\n1\n10 10\n"
		"##########\n#P.~.....#\n#G.~..E..#\n#...##...#\n#........#\n#...~..T.#\n#.....FF.#\n#.....FF.#\n#........#\n##########\n", 1);
	return Game<FixedLevels>(std::move(source), std::make_unique<GameState>(statuses), 1);
}
