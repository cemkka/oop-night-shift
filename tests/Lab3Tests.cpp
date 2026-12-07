#include "Lab3Tests.h"
#include "ConsoleApplication.h"
#include "statuses/Slowing.h"
#include "statuses/Burning.h"
#include "statuses/Overload.h"
#include "statuses/Shield.h"
#include "statuses/ItemGrant.h"
#include "abilities/AbilityCatalog.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <limits>

std::string Lab3Tests::read(const std::string& path) {
	std::ifstream stream(path, std::ios::binary);
	return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

void Lab3Tests::write(const std::string& path, const std::string& data) {
	std::ofstream stream(path, std::ios::binary);
	stream << data;
	assert(stream.good());
}

void Lab3Tests::replace(std::string& data, const std::string& from, const std::string& to) {
	auto position = data.find(from);
	assert(position != std::string::npos);
	data.replace(position, from.size(), to);
}

void Lab3Tests::complete(GameState& state) {
	for (int id = 1; id < state.field_.robotCount(); ++id) {
		if (state.field_.robot(id).side() == Robot::Side::Enemy) { state.field_.takeDamage(id, std::numeric_limits<int>::max()); }
	}
	state.factory_.active_ = false;
}

void Lab3Tests::levels() {
	FixedLevels fixed;
	assert(fixed.count() == 2);
	auto first = fixed.create(1), same = fixed.create(1);
	for (int id = 0; id < first->field().robotCount(); ++id) {
		assert(first->field().row(id) == same->field().row(id));
		assert(first->field().column(id) == same->field().column(id));
		if (first->field().robot(id).abilityCount()) { assert(first->field().robot(id).ability(0).kind() == same->field().robot(id).ability(0).kind()); }
	}
	Game<FixedLevels> campaign;
	campaign.command({Command::Kind::Choice, 1});
	complete(*campaign.state_);
	assert(!campaign.won());
	assert(campaign.command({Command::Kind::Display}));
	assert(campaign.level() == 2 && !campaign.won());
	complete(*campaign.state_);
	assert(campaign.won() && !campaign.command({Command::Kind::EndTurn}));
	Game<RandomLevels<2>> finite(RandomLevels<2>(7));
	finite.command({Command::Kind::Choice, 2});
	complete(*finite.state_);
	finite.command({Command::Kind::Display});
	assert(finite.level() == 2 && !finite.won());
	complete(*finite.state_);
	assert(finite.won());
	Game<RandomLevels<0>> endless(RandomLevels<0>(7));
	endless.command({Command::Kind::Choice, 1});
	for (int level = 1; level <= 12; ++level) {
		complete(*endless.state_);
		assert(!endless.won());
		endless.command({Command::Kind::Display});
		assert(endless.level() == level + 1);
	}
	endless.state_->field_.takeDamage(0, std::numeric_limits<int>::max());
	assert(endless.lost() && !endless.won() && !endless.command({Command::Kind::EndTurn}));
	assert(LevelBuilder::enemyRank(1) == 1 && LevelBuilder::enemyRank(3) == 3);
	assert(LevelBuilder::enemyRank(1000000) == 1000000);
	assert(LevelBuilder::statusPercent(2) > LevelBuilder::statusPercent(1));
	assert(LevelBuilder::statusPercent(1000000) == LevelBuilder::MaximumStatusPercent);
	for (unsigned seed = 0; seed < 100; ++seed) {
		RandomLevels<0> source(seed);
		auto early = source.create(1), late = source.create(20);
		int earlyStatuses = 0, lateStatuses = 0;
		for (int row = 0; row < early->field().rows(); ++row) {
			for (int column = 0; column < early->field().columns(); ++column) {
				earlyStatuses += early->field().cell(row, column).statusCount() > 0;
				lateStatuses += late->field().cell(row, column).statusCount() > 0;
			}
		}
		assert(lateStatuses > earlyStatuses);
		for (int id = 0; id < late->field().robotCount(); ++id) {
			assert(late->field().cell(late->field().row(id), late->field().column(id)).robotId() == id);
			if (late->field().robot(id).side() == Robot::Side::Enemy) { assert(late->field().robot(id).rank() == LevelBuilder::enemyRank(20)); }
		}
	}
	std::string invalid = fixed.data();
	replace(invalid, "#P.~.....#", "#P#~.....#");
	replace(invalid, "#G.~..E..#", "##.~..E..#");
	bool rejected = false;
	try { FixedLevels::restore(invalid, 2); } catch (const std::exception&) { rejected = true; }
	assert(rejected);
}

void Lab3Tests::transfer() {
	Game<FixedLevels> game;
	game.command({Command::Kind::Choice, 2});
	game.state_->field_.upgradeAbility(0, 0);
	auto& player = game.state_->field_.robots_[0];
	player.gainExperience(25);
	game.state_->menu_.offerRewards();
	game.command({Command::Kind::Choice, 1});
	player.takeDamage(17);
	player.spendEnergy(4);
	player.receiveItem(Inventory::Item::Attack);
	player.receiveItem(Inventory::Item::Energy);
	assert(player.useItem(Inventory::Item::Attack));
	player.addStatus(std::make_unique<Slowing>(2));
	player.addStatus(std::make_unique<Burning>(3, 1));
	player.addStatus(std::make_unique<Shield>(8));
	int health = player.health(), attack = player.attack() - Inventory::AttackIncrease;
	int rank = player.rank(), experience = player.experience(), threshold = player.experienceToNextRank();
	int maxHealth = player.maxHealth(), maxEnergy = player.maxEnergy();
	complete(*game.state_);
	game.command({Command::Kind::Display});
	const auto& next = game.state().field().robot(0);
	assert(game.level() == 2 && next.health() == health && next.maxHealth() == maxHealth);
	assert(next.rank() == rank && next.experience() == experience && next.experienceToNextRank() == threshold);
	assert(next.energy() == maxEnergy && next.maxEnergy() == maxEnergy);
	assert(next.statusCount() == 0 && next.canMove() && next.remainingMovement() == next.speed());
	assert(next.attack() == attack && next.inventory().attackTurns() == 0 && next.inventory().count(Inventory::Item::Energy) == 1);
	assert(next.abilityCount() == 2 && next.ability(0).energyCost() == 4);
}

void Lab3Tests::controls() {
	InputSystem controls;
	assert(controls.load("config/controls.txt"));
	assert(controls.decode("W").kind == Command::Kind::Up);
	assert(controls.decode(" 1 6 ", true).kind == Command::Kind::Target);
	assert(controls.decode("999999999999999999999", true).kind == Command::Kind::Invalid);
	assert(controls.decode("1 junk", true).kind == Command::Kind::Invalid);
	assert(controls.decode("1 2 3", true).kind == Command::Kind::Invalid);
	assert(controls.decode("1", false).kind == Command::Kind::Invalid);
	std::string valid = read("config/controls.txt");
	replace(valid, "up w", "up z");
	write("build/controls.txt", valid);
	assert(controls.load("build/controls.txt"));
	assert(controls.decode("z").kind == Command::Kind::Up && controls.decode("w").kind == Command::Kind::Invalid);
	for (const std::string& invalid : {valid + "up x\n", valid + "wrong x\n", valid + "down z\n", std::string("up z\n"), valid + "left a extra\n"}) {
		write("build/controls.txt", invalid);
		assert(!controls.load("build/controls.txt"));
		assert(!controls.notice().empty() && controls.decode("w").kind == Command::Kind::Up && controls.decode("k").kind == Command::Kind::Save);
	}
	assert(!controls.load("build/missing-controls.txt"));
	Command command;
	std::istringstream eof;
	assert(!controls.read(eof, command));
}

void Lab3Tests::saves() {
	Game<FixedLevels> game;
	game.save("build/initial.save");
	auto initial = Game<FixedLevels>::restore(SaveSystem::read("build/initial.save"));
	assert(snapshot(initial) == snapshot(game));
	game.command({Command::Kind::Choice, 2});
	for (int choice : {1, 3, 4}) { game.state_->field_.addAbility(0, AbilityCatalog::create(choice)); }
	for (int index = 0; index < 4; ++index) { game.state_->field_.upgradeAbility(0, index); }
	game.state_->field_.takeDamage(0, 19);
	game.state_->field_.spendEnergy(0, 3);
	game.state_->field_.spendMovement(0, 1);
	game.state_->field_.addStatus(0, std::make_unique<Slowing>(3));
	game.state_->field_.addStatus(0, std::make_unique<Burning>(2, 2));
	game.state_->field_.addStatus(0, std::make_unique<Overload>());
	game.state_->field_.addStatus(0, std::make_unique<Shield>(7));
	for (int item = 0; item < Inventory::ItemCount; ++item) { game.state_->field_.addStatus(0, std::make_unique<ItemGrant>(static_cast<Inventory::Item>(item))); }
	assert(game.state_->field_.useItem(0, Inventory::Item::Attack));
	game.state_->field_.addCellStatus(4, 4, std::make_unique<ItemGrant>(Inventory::Item::Energy));
	game.state_->field_.addCellStatus(4, 4, std::make_unique<Burning>(4));
	game.state_->factory_.advance(); game.state_->factory_.advance();
	game.command({Command::Kind::Ability});
	game.command({Command::Kind::Choice, 1});
	game.save("build/state.save");
	std::string expected = snapshot(game);
	auto restored = Game<FixedLevels>::restore(SaveSystem::read("build/state.save"));
	assert(snapshot(restored) == expected && restored.state().prompt() == game.state().prompt());
	assert(restored.state().field().robot(0).inventory().attackTurns() == Inventory::AttackDuration);
	game.command({Command::Kind::Target, 1, 6});
	restored.command({Command::Kind::Target, 1, 6});
	assert(snapshot(restored) == snapshot(game));
	game.command({Command::Kind::EndTurn});
	restored.command({Command::Kind::EndTurn});
	assert(snapshot(restored) == snapshot(game));
	int robotCount = game.state().field().robotCount();
	for (int tick = 0; tick < LevelBuilder::FactoryPeriod; ++tick) {
		game.state_->factory_.advance(); restored.state_->factory_.advance();
	}
	assert(game.state().field().robotCount() == robotCount + 1);
	assert(snapshot(restored) == snapshot(game));
	game.command({Command::Kind::Inventory});
	game.save("build/inventory.save");
	auto inventory = Game<FixedLevels>::restore(SaveSystem::read("build/inventory.save"));
	assert(inventory.state().prompt() == game.state().prompt());
	inventory.command({Command::Kind::Choice, 2});
	assert(!inventory.state().selecting());
	Game<FixedLevels> reward;
	reward.command({Command::Kind::Choice, 1});
	reward.state_->field_.robots_[0].gainExperience(55);
	reward.state_->menu_.offerRewards();
	reward.state_->field_.spendMovement(0, 3);
	reward.state_->endTurnPending_ = true;
	reward.save("build/reward.save");
	auto rewardCopy = Game<FixedLevels>::restore(SaveSystem::read("build/reward.save"));
	assert(snapshot(rewardCopy) == snapshot(reward));
	reward.command({Command::Kind::Choice, 2}); rewardCopy.command({Command::Kind::Choice, 2});
	assert(reward.state().selecting() && snapshot(rewardCopy) == snapshot(reward));
	reward.command({Command::Kind::Choice, 3}); rewardCopy.command({Command::Kind::Choice, 3});
	assert(reward.state().turn() == 2 && snapshot(rewardCopy) == snapshot(reward));
	Game<RandomLevels<3>> random(RandomLevels<3>(91));
	random.command({Command::Kind::Choice, 1});
	random.save("build/random.save");
	auto copy = Game<RandomLevels<3>>::restore(SaveSystem::read("build/random.save"));
	complete(*random.state_); complete(*copy.state_);
	random.command({Command::Kind::Display}); copy.command({Command::Kind::Display});
	assert(snapshot(copy) == snapshot(random));
	Game<RandomLevels<0>> endless(RandomLevels<0>(19));
	endless.save("build/endless.save");
	auto endlessCopy = Game<RandomLevels<0>>::restore(SaveSystem::read("build/endless.save"));
	assert(snapshot(endlessCopy) == snapshot(endless));
	std::filesystem::create_directory("build/directory.save");
	bool rejected = false;
	try { game.save("build/directory.save"); } catch (const std::exception&) { rejected = true; }
	assert(rejected && std::filesystem::is_directory("build/directory.save"));
}

void Lab3Tests::corruptSaves() {
	Game<FixedLevels> game;
	game.command({Command::Kind::Choice, 2});
	game.command({Command::Kind::Ability}); game.command({Command::Kind::Choice, 1});
	game.state_->field_.addStatus(0, std::make_unique<Burning>(2, 2));
	game.save("build/valid.save");
	std::string original = read("build/valid.save"), expected = snapshot(game);
	std::vector<std::string> corruptions{original.substr(0, original.size() / 2), original + "junk", "", "NIGHT_SHIFT_SAVE 900"};
	const std::vector<std::pair<std::string, std::string>> changes{
		{"NIGHT_SHIFT_SAVE 1", "NIGHT_SHIFT_SAVE 2"}, {"field 10 10 4", "field 999999999 10 4"},
		{"field 10 10 4", "field 10 10 999999999"}, {"robot 1 2 1", "robot 0 2 1"},
		{"robot 1 2 1", "robot 1 1 1"}, {"robot 1 2 1", "robot 1 -1 1"},
		{"factory 6 6 5 0 1", "factory 8 8 5 0 1"}, {"factory 6 6 5 0 1", "factory 6 6 5 5 1"},
		{"menus 3 0 1 0", "menus 3 3 1 0"}, {"menus 3 0 1 0", "menus 3 0 1 1"},
		{"inventory 1 0 0 0", "inventory 1 -1 0 0"}, {"abilities 1\n1 5", "abilities 1\n9 5"},
		{"abilities 1\n1 5", "abilities 1\n1 99"}, {"session 1 0 0", "session 1 1 0"},
		{"mode \"fixed\" 2 1", "mode \"fixed\" 2 3"}, {"mode \"fixed\" 2 1", "mode \"bad\" 2 1"}
		, {"burning 2 2", "burning 2 999"}, {"burning 2 2", "burning -1 2"}
	};
	for (const auto& change : changes) { std::string broken = original; replace(broken, change.first, change.second); corruptions.push_back(std::move(broken)); }
	auto engineStart = original.find("\nrandom ") + std::string("\nrandom ").size();
	auto engineEnd = original.find('\n', engineStart);
	std::string invalidEngine = original;
	invalidEngine.replace(engineStart, original.find(' ', engineStart) - engineStart, "4294967296");
	corruptions.push_back(invalidEngine);
	invalidEngine = original;
	auto positionStart = original.rfind(' ', engineEnd);
	invalidEngine.replace(positionStart + 1, engineEnd - positionStart - 1, "625");
	corruptions.push_back(invalidEngine);
	for (const auto& broken : corruptions) {
		write("build/broken.save", broken);
		bool rejected = false;
		try { game.load("build/broken.save"); } catch (const std::exception&) { rejected = true; }
		assert(rejected && snapshot(game) == expected);
	}
	bool missing = false;
	try { game.load("build/no-such.save"); } catch (const std::exception&) { missing = true; }
	assert(missing && snapshot(game) == expected);
	Game<RandomLevels<3>> other(RandomLevels<3>(2));
	other.save("build/other.save");
	bool wrongMode = false;
	try { game.load("build/other.save"); } catch (const std::exception&) { wrongMode = true; }
	assert(wrongMode && snapshot(game) == expected);
	game.load("build/valid.save");
	assert(snapshot(game) == expected);
	game.save("build/valid.save");
	assert(read("build/valid.save") == original);
	assert(!std::filesystem::exists("build/valid.save.bak"));
	std::filesystem::create_directory("build/valid.save.tmp");
	bool writeFailure = false;
	try { game.save("build/valid.save"); } catch (const std::exception&) { writeFailure = true; }
	assert(writeFailure && read("build/valid.save") == original);
	std::filesystem::remove("build/valid.save.tmp");
}

void Lab3Tests::appearance() {
	GameState game(false);
	ConsoleView<> standard;
	ConsoleView<FileAppearance> configured;
	for (int mode = 0; mode < 4; ++mode) {
		for (int row = 0; row < game.field().rows(); ++row) {
			for (int column = 0; column < game.field().columns(); ++column) {
				assert(standard.styledSymbol(game.field(), game.factory(), row, column, static_cast<ConsoleRenderer::Mode>(mode))
					== configured.styledSymbol(game.field(), game.factory(), row, column, static_cast<ConsoleRenderer::Mode>(mode)));
			}
		}
	}
	std::string settings = read("config/display.txt");
	replace(settings, "standard player @ 0", "standard player X 32");
	replace(settings, "standard unknown ? 0", "standard unknown _ 0");
	write("build/display.txt", settings);
	ConsoleView<FileAppearance> custom{FileAppearance("build/display.txt")};
	assert(custom.styledSymbol(game.field(), game.factory(), 1, 1, ConsoleRenderer::Mode::Standard) == "\x1b[32mX\x1b[0m");
	game.field_.addCellStatus(8, 8, std::make_unique<Shield>(5));
	assert(custom.styledSymbol(game.field(), game.factory(), 8, 8, ConsoleRenderer::Mode::Standard) == "_");
	assert(custom.styledSymbol(game.field(), game.factory(), 8, 8, ConsoleRenderer::Mode::Statuses) == "?");
	for (int mode = 0; mode < 4; ++mode) {
		assert(custom.styledSymbol(game.field(), game.factory(), 2, 6, static_cast<ConsoleRenderer::Mode>(mode)) == (mode == 0 ? "_" : "?"));
	}
	for (const auto& invalid : {settings + "standard player Y 33\n", std::string("standard player X 32\n"), settings + "bogus floor . 0\n"}) {
		write("build/display.txt", invalid);
		ConsoleView<FileAppearance> fallback{FileAppearance("build/display.txt")};
		assert(!fallback.notice().empty());
		assert(fallback.styledSymbol(game.field(), game.factory(), 1, 1, ConsoleRenderer::Mode::Standard) == "@");
	}
	ConsoleView<FileAppearance> missing{FileAppearance("build/missing-display.txt")};
	assert(!missing.notice().empty());
}

void Lab3Tests::logs() {
	const LogCategory::Value categories[] = {LogCategory::Program, LogCategory::Game, LogCategory::ProgramError, LogCategory::GameError};
	for (unsigned mask = 0; mask <= LogCategory::All; ++mask) {
		std::string prefix = "build/log-" + std::to_string(mask);
		std::filesystem::remove(prefix + ".log");
		std::filesystem::remove(prefix + ".info.log");
		std::filesystem::remove(prefix + ".error.log");
		Logger<SingleLogFile> single(mask, SingleLogFile(prefix));
		Logger<SplitLogFiles> split(mask, SplitLogFiles(prefix));
		for (auto category : categories) { single.write(category, "event"); split.write(category, "event"); }
		for (auto category : categories) {
			std::string marker = "[" + std::string(LogCategory::name(category)) + "] event\n";
			bool enabled = (mask & category) != 0;
			assert((read(prefix + ".log").find(marker) != std::string::npos) == enabled);
			bool error = category == LogCategory::ProgramError || category == LogCategory::GameError;
			assert((read(prefix + (error ? ".error.log" : ".info.log")).find(marker) != std::string::npos) == enabled);
			assert(read(prefix + (error ? ".info.log" : ".error.log")).find(marker) == std::string::npos);
		}
		if (mask == 0) { assert(!std::filesystem::exists(prefix + ".log")); }
	}
	Logger<SingleLogFile> failure(LogCategory::All, SingleLogFile("build/no-directory/log"));
	failure.write(LogCategory::ProgramError, "write failure must be harmless");
}

void Lab3Tests::console() {
	auto previousDirectory = std::filesystem::current_path();
	std::filesystem::create_directories("build/console/config");
	for (const auto& file : {"levels.txt", "controls.txt", "display.txt"}) {
		std::filesystem::copy_file(std::filesystem::path("config") / file, std::filesystem::path("build/console/config") / file, std::filesystem::copy_options::overwrite_existing);
	}
	std::filesystem::current_path("build/console");
	std::string script = "1\n1\nk\n2\nr\nk\n1\nk\nl\n1 6\ni\nk\nc\nq\n2\nq\n0\n";
	std::istringstream input(script);
	std::ostringstream output;
	auto* previousInput = std::cin.rdbuf(input.rdbuf());
	auto* previousOutput = std::cout.rdbuf(output.rdbuf());
	std::cin.clear();
	ConsoleApplication application;
	application.run({"--theme=standard", "--categories=none"});
	std::cin.rdbuf(previousInput); std::cout.rdbuf(previousOutput); std::cin.clear();
	assert(output.str().find("Игра сохранена") != std::string::npos);
	assert(output.str().find("Cannot") == std::string::npos && output.str().find("Invalid") == std::string::npos);
	auto archive = SaveSystem::read("night_shift.save");
	assert(archive.state->inventoryMenu_.active());
	std::filesystem::remove("night_shift.save");
	std::filesystem::current_path(previousDirectory);
}

void Lab3Tests::run() {
	levels(); transfer(); controls(); saves(); corruptSaves(); appearance(); logs(); console();
	progression(); startingAbilities(); savePhases(); eventLogs();
	std::cout << "All lab3 tests passed\n";
}

int main() { Lab3Tests::run(); }

int Lab3Tests::occurrences(const std::string& text, const std::string& fragment) {
	int count = 0;
	std::size_t position = 0;
	while ((position = text.find(fragment, position)) != std::string::npos) { ++count; position += fragment.size(); }
	return count;
}

std::string Lab3Tests::descriptions(const std::vector<GameEvent>& events) {
	std::string result;
	for (const auto& event : events) { result += event.description + '\n'; }
	return result;
}

void Lab3Tests::progression() {
	int previousRank = 0, previousHealth = 0, previousAttack = 0;
	for (int level : {1, 2, 18, 19, 20, 21, 100, 1000000, LevelBuilder::MaximumLevel - 1, LevelBuilder::MaximumLevel}) {
		RandomLevels<0> source(17);
		auto state = source.create(level);
		assert(LevelBuilder::enemyRank(level) == level);
		for (int id = 1; id < state->field().robotCount(); ++id) {
			const Robot& robot = state->field().robot(id);
			if (robot.side() != Robot::Side::Enemy) { continue; }
			assert(robot.rank() == level && robot.health() > 0 && robot.maxEnergy() > 0 && robot.experienceToNextRank() > 0);
			assert(robot.rank() > previousRank && robot.maxHealth() > previousHealth && robot.attack() > previousAttack);
		}
		for (int id = 1; id < state->field().robotCount(); ++id) {
			const Robot& robot = state->field().robot(id);
			if (robot.side() == Robot::Side::Enemy) {
				previousRank = robot.rank(); previousHealth = robot.maxHealth(); previousAttack = robot.attack(); break;
			}
		}
	}
	Robot earned(Robot::Side::Enemy, 40, 6, 1, 12, false);
	Robot direct(Robot::Side::Enemy, 40, 6, 1, 12, false);
	earned.takeDamage(7); direct.takeDamage(7); earned.spendEnergy(3); direct.spendEnergy(3);
	for (int rank = 2; rank <= 50; ++rank) { earned.gainExperience(earned.experienceToNextRank()); }
	direct.raiseRank(50);
	assert(earned.health() == direct.health() && earned.maxHealth() == direct.maxHealth());
	assert(earned.attack() == direct.attack() && earned.energy() == direct.energy() && earned.maxEnergy() == direct.maxEnergy());
	assert(earned.rank() == direct.rank() && earned.experienceToNextRank() == direct.experienceToNextRank());
	bool rejected = false;
	try { RandomLevels<0>(0).create(LevelBuilder::MaximumLevel + 1); } catch (const std::invalid_argument&) { rejected = true; }
	assert(rejected);
}

void Lab3Tests::startingAbilities() {
	bool combinations[2][2]{};
	for (unsigned seed = 0; seed < 64; ++seed) {
		RandomLevels<0> source(seed);
		auto state = source.create(1);
		std::vector<int> choices;
		for (int id = 0; id < state->field().robotCount(); ++id) {
			const Robot& robot = state->field().robot(id);
			if (robot.side() == Robot::Side::Enemy) {
				assert(robot.abilityCount() == 1);
				int kind = static_cast<int>(robot.ability(0).kind());
				assert(kind == static_cast<int>(Ability::Kind::Healing) || kind == static_cast<int>(Ability::Kind::Teleportation));
				choices.push_back(kind);
			}
		}
		assert(choices.size() == 2);
		combinations[choices[0]][choices[1]] = true;
	}
	for (const auto& row : combinations) { for (bool observed : row) { assert(observed); } }
	Game<RandomLevels<0>> game(RandomLevels<0>(25));
	game.level_ = 20;
	game.state_ = game.source_.create(game.level_);
	game.command({Command::Kind::Choice, 1});
	game.save("build/late.save");
	auto copy = Game<RandomLevels<0>>::restore(SaveSystem::read("build/late.save"));
	assert(copy.takeEvents().empty());
	for (int level = 21; level <= 23; ++level) {
		complete(*game.state_); complete(*copy.state_);
		game.command({Command::Kind::Display}); copy.command({Command::Kind::Display});
		assert(game.level() == level && snapshot(game) == snapshot(copy));
		assert(descriptions(game.takeEvents()) == descriptions(copy.takeEvents()));
	}
}

void Lab3Tests::savePhases() {
	Game<FixedLevels> game;
	game.command({Command::Kind::Choice, 1});
	game.state_->field_.addStatus(0, std::make_unique<ItemGrant>(Inventory::Item::Attack));
	assert(game.state_->field_.useItem(0, Inventory::Item::Attack));
	game.state_->field_.addStatus(0, std::make_unique<Slowing>(2));
	game.state_->field_.addStatus(2, std::make_unique<Slowing>(3));
	game.save("build/phases.save");
	std::string valid = read("build/phases.save"), expected = snapshot(game);
	game.takeEvents();
	const std::vector<std::pair<std::string, std::string>> contradictions{
		{"inventory 1 0 0 0 3 1", "inventory 1 0 0 0 3 0"},
		{"slowing 2 1", "slowing 2 0"},
		{"slowing 3 0", "slowing 3 1"},
		{"inventory 1 0 0 0 3 1", "inventory 1 0 0 0 0 0"},
		{"menus 1 0 1 0", "menus 0 0 1 0"},
		{"menus 1 0 1 0", "menus 3 0 1 0"},
		{"session 1 0 0", "session 1 1 0"}
	};
	for (const auto& contradiction : contradictions) {
		std::string broken = valid;
		replace(broken, contradiction.first, contradiction.second);
		write("build/bad-phase.save", broken);
		game.state_->field_.recordEvent("pending marker");
		bool rejected = false;
		try { game.load("build/bad-phase.save"); } catch (const std::runtime_error& error) { rejected = true; assert(std::string(error.what()).size() > 5); }
		assert(rejected && snapshot(game) == expected && descriptions(game.takeEvents()) == "pending marker\n");
	}
	auto restored = Game<FixedLevels>::restore(SaveSystem::read("build/phases.save"));
	game.command({Command::Kind::EndTurn}); restored.command({Command::Kind::EndTurn});
	assert(snapshot(game) == snapshot(restored));
	assert(game.state().field().robot(0).inventory().attackTurns() == Inventory::AttackDuration - 1);
	assert(!descriptions(game.takeEvents()).empty());
	assert(game.takeEvents().empty());
	game.load("build/phases.save");
	assert(game.takeEvents().empty() && snapshot(game) == expected);
	Game<FixedLevels> initial;
	initial.save("build/initial-phase.save");
	std::string wrongInitial = read("build/initial-phase.save");
	replace(wrongInitial, "session 1 0 0", "session 2 0 0");
	write("build/bad-initial.save", wrongInitial);
	expected = snapshot(initial);
	bool rejected = false;
	try { initial.load("build/bad-initial.save"); } catch (const std::exception&) { rejected = true; }
	assert(rejected && snapshot(initial) == expected);
}

void Lab3Tests::eventLogs() {
	Field field(12, 12, false);
	field.addRobot(Robot(Robot::Side::Friendly), 1, 1);
	field.addRobot(Robot(Robot::Side::Friendly, 80, 15, 1, 4), 2, 3);
	field.addRobot(Robot(Robot::Side::Enemy, 40, 6, 1, 12, false), 1, 4);
	field.beginTurn(0);
	field.takeEvents();
	assert(field.move(0, 1, 2));
	assert(field.move(1, 2, 2));
	assert(field.move(2, 1, 3));
	field.beginTurn(2);
	assert(field.interact(2, 0));
	field.takeDamage(1, 10);
	field.beginTurn(1);
	assert(field.interact(1, 0));
	field.addAbility(0, AbilityCatalog::create(4));
	field.upgradeAbility(0, 0);
	assert(field.applyAbility(0, 0, 1, 3));
	field.addAbility(2, AbilityCatalog::create(1));
	field.beginTurn(2);
	assert(field.applyAbility(2, 0, 0, 0));
	assert(!field.applyAbility(0, 0, 999, 999));
	std::string events = descriptions(field.takeEvents());
	assert(events.find("move robot=0 from=(1,1) to=(1,2)") != std::string::npos);
	assert(events.find("move robot=1 from=(2,3) to=(2,2)") != std::string::npos);
	assert(events.find("move robot=2 from=(1,4) to=(1,3)") != std::string::npos);
	assert(events.find("attack source=2 target=0 at=(1,2) success health=100->94") != std::string::npos);
	assert(events.find("repair source=1 target=0 at=(1,2) success") != std::string::npos);
	assert(events.find("ability name=Дальний удар source=0 target=2 at=(1,3) success") != std::string::npos);
	assert(events.find("ability name=Лечение source=2 target=2 at=(1,3) success") != std::string::npos);
	assert(events.find("ability received robot=0 name=Дальний удар") != std::string::npos);
	assert(events.find("ability upgraded robot=0 name=Дальний удар") != std::string::npos);
	assert(events.find("at=(999,999) refused: coordinates outside field") != std::string::npos);
	assert(occurrences(events, "move robot=0 ") == 1 && field.takeEvents().empty());
	Game<FixedLevels> game;
	game.command({Command::Kind::Choice, 1});
	game.takeEvents();
	game.state_->field_.takeDamage(2, 15);
	game.state_->field_.takeDamage(0, 20);
	game.command({Command::Kind::EndTurn});
	events = descriptions(game.takeEvents());
	assert(events.find("ability name=Лечение source=2") != std::string::npos);
	assert(events.find("move robot=3 ") != std::string::npos);
	assert(events.find("repair source=1 target=0") != std::string::npos);
	assert(events.find("command=") == std::string::npos);
	game.save("build/events.save");
	auto loaded = Game<FixedLevels>::restore(SaveSystem::read("build/events.save"));
	assert(loaded.takeEvents().empty());
	assert(game.state_->field_.teleport(0, 5, 6));
	game.takeEvents();
	game.command({Command::Kind::Shutdown});
	assert(occurrences(descriptions(game.takeEvents()), "factory disabled source=0 at=(6,6)") == 1);
	Game<FixedLevels> victory;
	victory.command({Command::Kind::Choice, 1});
	victory.state_->field_.takeDamage(2, 40); victory.state_->field_.takeDamage(3, 40);
	assert(victory.state_->field_.teleport(0, 5, 6));
	victory.command({Command::Kind::Shutdown});
	assert(victory.level() == 2);
	events = descriptions(victory.takeEvents());
	assert(occurrences(events, "factory disabled") == 1 && occurrences(events, "level from=1 to=2") == 1);
	victory.state_->field_.takeDamage(2, 40); victory.state_->field_.takeDamage(3, 40);
	assert(victory.state_->field_.teleport(0, 5, 6));
	victory.command({Command::Kind::Shutdown});
	assert(victory.won() && occurrences(descriptions(victory.takeEvents()), "victory") == 1);
	assert(victory.takeEvents().empty());
	Game<FixedLevels> defeat;
	defeat.command({Command::Kind::Choice, 1});
	defeat.state_->field_.takeDamage(1, 80);
	defeat.state_->field_.takeDamage(0, 99);
	defeat.state_->field_.addStatus(0, std::make_unique<Burning>(1));
	defeat.command({Command::Kind::EndTurn});
	assert(defeat.lost() && occurrences(descriptions(defeat.takeEvents()), "defeat") == 1);
	Game<FixedLevels> spawning;
	spawning.takeEvents();
	for (int tick = 0; tick < LevelBuilder::FactoryPeriod; ++tick) { spawning.state_->factory_.advance(); }
	assert(occurrences(descriptions(spawning.takeEvents()), "spawn robot=4") == 1);
	Game<FixedLevels> ranked;
	ranked.command({Command::Kind::Choice, 1});
	ranked.state_->field_.addRobot(Robot(Robot::Side::Enemy, 1, 6, 1, 12, false), 1, 2);
	ranked.command({Command::Kind::Right});
	assert(occurrences(descriptions(ranked.takeEvents()), "rank robot=0 from=1 to=2") == 1);
	loggedSession<SingleLogFile>("build/real-single");
	loggedSession<SplitLogFiles>("build/real-split");
}

template<class Output>
void Lab3Tests::loggedSession(const std::string& prefix) {
	for (const auto& extension : {".log", ".info.log", ".error.log"}) { std::filesystem::remove(prefix + extension); }
	Game<FixedLevels> game;
	game.state_->field_.takeDamage(0, 20); game.state_->field_.takeDamage(2, 15);
	std::istringstream input("1\ne\nw\nq\n");
	std::ostringstream output;
	auto* previousInput = std::cin.rdbuf(input.rdbuf());
	auto* previousOutput = std::cout.rdbuf(output.rdbuf());
	std::cin.clear();
	InputSystem controls;
	ConsoleView<> view;
	Logger<Output> logger(LogCategory::All, Output(prefix));
	std::unique_ptr<SaveSystem> pending;
	ConsoleSession<ConsoleView<>, Output> controller(controls, view, logger, pending);
	game.run(controller);
	std::cin.rdbuf(previousInput); std::cout.rdbuf(previousOutput); std::cin.clear();
	std::string info = read(prefix + ".log") + read(prefix + ".info.log");
	std::string errors = read(prefix + ".log") + read(prefix + ".error.log");
	assert(occurrences(info, "ability received robot=0 name=Лечение") == 1);
	assert(occurrences(info, "ability name=Лечение source=2 target=2 at=(2,6) success") == 1);
	assert(occurrences(info, "repair source=1 target=0 at=(1,1) success") == 1);
	assert(info.find("move robot=3 from=(5,7)") != std::string::npos);
	assert(errors.find("[game_error] move robot=0 to=(0,1) refused: path blocked") != std::string::npos);
	assert(info.find("command=") == std::string::npos && errors.find("command=") == std::string::npos);
	assert(output.str().find("[game]") == std::string::npos && game.takeEvents().empty());
}
