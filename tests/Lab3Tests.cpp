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
	assert(LevelBuilder::enemyRank(1) == 1 && LevelBuilder::enemyRank(3) == 2);
	assert(LevelBuilder::enemyRank(1000000) == LevelBuilder::MaximumEnemyRank);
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
	std::cout << "All lab3 tests passed\n";
}

int main() { Lab3Tests::run(); }
