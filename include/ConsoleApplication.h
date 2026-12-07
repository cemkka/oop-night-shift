#pragma once
#include "ConsoleSession.h"
#include "GameSettings.h"
#include "ConsoleView.h"
#include "FileAppearance.h"
#include "SplitLogFiles.h"

class ConsoleApplication {
public:
	void run(const std::vector<std::string>& arguments = {});
private:
	InputSystem input_;
	std::unique_ptr<SaveSystem> pending_;
	static unsigned categories(const std::string& value);
	template<class Appearance, class LogOutput>
	void menu(unsigned mask) {
		ConsoleView<Appearance> view;
		Logger<LogOutput> logger(mask);
		ConsoleSession<ConsoleView<Appearance>, LogOutput> session(input_, view, logger, pending_);
		input_.load("config/controls.txt");
		for (const auto& notice : {input_.notice(), view.notice()}) {
			if (!notice.empty()) { view.message(notice); logger.write(LogCategory::ProgramError, notice); }
		}
		while (true) {
			if (pending_) {
				try {
					std::string mode = pending_->mode;
					SaveSystem archive = std::move(*pending_);
					pending_.reset();
					if (mode == FixedLevels::Mode) { auto game = Game<FixedLevels>::restore(std::move(archive)); game.run(session); }
					else if (mode == RandomLevels<0>::Mode) { auto game = Game<RandomLevels<0>>::restore(std::move(archive)); game.run(session); }
					else { auto game = Game<RandomLevels<GameSettings::FiniteLevelCount>>::restore(std::move(archive)); game.run(session); }
				} catch (const std::exception& error) { view.message(error.what()); logger.write(LogCategory::ProgramError, error.what()); }
				continue;
			}
			view.message("Главное меню: 1 — новая игра, 2 — загрузка, 0 — выход.");
			logger.write(LogCategory::Program, "main menu");
			Command choice;
			if (!input_.read(std::cin, choice, true)) { break; }
			if (choice.kind == Command::Kind::Menu || (choice.kind == Command::Kind::Choice && choice.first == 0)) { break; }
			if (choice.kind == Command::Kind::Choice && choice.first == 2) {
				logger.write(LogCategory::Program, "load attempt night_shift.save");
				try {
					auto loaded = std::make_unique<SaveSystem>(SaveSystem::read("night_shift.save"));
					if (loaded->mode == "random" && loaded->count != GameSettings::FiniteLevelCount) { throw std::runtime_error("Unsupported finite level count"); }
					pending_ = std::move(loaded);
					logger.write(LogCategory::Program, "loaded night_shift.save");
				} catch (const std::exception& error) { view.message(error.what()); logger.write(LogCategory::ProgramError, error.what()); }
				continue;
			}
			if (choice.kind != Command::Kind::Choice || choice.first != 1) { view.message("Выберите пункт меню."); continue; }
			view.message("Уровни: 1 — из файла, 2 — случайная кампания, 3 — бесконечные. 0 — отмена.");
			if (!input_.read(std::cin, choice, true)) { break; }
			if (choice.kind != Command::Kind::Choice) { continue; }
			try {
				if (choice.first == 1) { Game<FixedLevels> game; logger.write(LogCategory::Program, "new fixed game"); game.run(session); }
				else if (choice.first == 2) { Game<RandomLevels<GameSettings::FiniteLevelCount>> game; logger.write(LogCategory::Program, "new random game"); game.run(session); }
				else if (choice.first == 3) { Game<RandomLevels<0>> game; logger.write(LogCategory::Program, "new endless game"); game.run(session); }
				else if (choice.first != 0) { view.message("Неизвестный вариант уровней."); }
			} catch (const std::exception& error) { view.message(error.what()); logger.write(LogCategory::ProgramError, error.what()); }
		}
	}
};
