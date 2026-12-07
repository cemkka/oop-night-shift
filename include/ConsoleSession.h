#pragma once
#include "Game.h"
#include "GameSettings.h"
#include "InputSystem.h"
#include "Logger.h"
#include <iostream>

template<class View, class LogOutput>
class ConsoleSession {
public:
	ConsoleSession(InputSystem& input, View& view, Logger<LogOutput>& logger, std::unique_ptr<SaveSystem>& pending)
		: input_(input), view_(view), logger_(logger), pending_(pending) {}
	template<class Source>
	bool update(Game<Source>& game) {
		const auto& state = game.state();
		view_.draw(state.field(), state.factory(), state.turn(), state.message(), state.displayMode(), input_.help());
		view_.message("Уровень " + std::to_string(game.level()));
		if (game.won() || game.lost()) {
			view_.message(game.won() ? "Победа! Музей в безопасности." : "Поражение. Смотритель вышел из строя.");
			return false;
		}
		view_.message(state.prompt());
		Command command;
		if (!input_.read(std::cin, command, state.selecting())) { logger_.write(LogCategory::Program, "end of input"); view_.message("Смена завершена."); return false; }
		if (command.kind == Command::Kind::Save || command.kind == Command::Kind::Load) {
			logger_.write(LogCategory::Program, command.kind == Command::Kind::Save ? "save attempt night_shift.save" : "load attempt night_shift.save");
			try {
				if (command.kind == Command::Kind::Save) {
					game.save("night_shift.save");
					view_.message("Игра сохранена в night_shift.save.");
					logger_.write(LogCategory::Program, "saved night_shift.save");
				} else {
					auto loaded = std::make_unique<SaveSystem>(SaveSystem::read("night_shift.save"));
					if (loaded->mode == "random" && loaded->count != GameSettings::FiniteLevelCount) { throw std::runtime_error("Unsupported finite level count"); }
					pending_ = std::move(loaded);
					logger_.write(LogCategory::Program, "loaded night_shift.save");
					return false;
				}
			} catch (const std::exception& error) { view_.message(error.what()); logger_.write(LogCategory::ProgramError, std::string(command.kind == Command::Kind::Save ? "save failed: " : "load failed: ") + error.what()); }
			return true;
		}
		bool running = game.command(command);
		for (const auto& event : game.takeEvents()) {
			logger_.write(event.error ? LogCategory::GameError : LogCategory::Game, event.description);
		}
		if (!running) { logger_.write(LogCategory::Program, "return to menu"); view_.message("Смена завершена."); return false; }
		return true;
	}
private:
	InputSystem& input_;
	View& view_;
	Logger<LogOutput>& logger_;
	std::unique_ptr<SaveSystem>& pending_;
};
