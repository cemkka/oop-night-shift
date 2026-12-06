#pragma once
#include "Game.h"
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
			logger_.write(LogCategory::Game, game.won() ? "victory" : "defeat");
			return false;
		}
		view_.message(state.prompt());
		Command command;
		if (!input_.read(std::cin, command, state.selecting())) { logger_.write(LogCategory::Program, "end of input"); return false; }
		if (command.kind == Command::Kind::Save || command.kind == Command::Kind::Load) {
			try {
				if (command.kind == Command::Kind::Save) {
					game.save("night_shift.save");
					view_.message("Игра сохранена в night_shift.save.");
					logger_.write(LogCategory::Program, "saved night_shift.save");
				} else {
					auto loaded = std::make_unique<SaveSystem>(SaveSystem::read("night_shift.save"));
					if (loaded->mode == "random" && loaded->count != FiniteLevelCount) { throw std::runtime_error("Unsupported finite level count"); }
					pending_ = std::move(loaded);
					logger_.write(LogCategory::Program, "loaded night_shift.save");
					return false;
				}
			} catch (const std::exception& error) { view_.message(error.what()); logger_.write(LogCategory::ProgramError, error.what()); }
			return true;
		}
		int rank = state.field().robot(Robot::PlayerId).rank(), turn = state.turn(), level = game.level();
		bool running = game.command(command);
		if (!running) { logger_.write(LogCategory::Program, "return to menu"); return false; }
		const auto& after = game.state();
		logger_.write(after.actionFailed() ? LogCategory::GameError : LogCategory::Game,
			"command=" + std::to_string(static_cast<int>(command.kind)) + " " + after.message());
		if (after.field().robot(Robot::PlayerId).rank() != rank) { logger_.write(LogCategory::Game, "rank=" + std::to_string(after.field().robot(Robot::PlayerId).rank())); }
		if (after.turn() != turn) { logger_.write(LogCategory::Game, "turn=" + std::to_string(after.turn())); }
		if (game.level() != level) { logger_.write(LogCategory::Game, "level=" + std::to_string(game.level())); }
		return true;
	}
	static constexpr int FiniteLevelCount = 3;
private:
	InputSystem& input_;
	View& view_;
	Logger<LogOutput>& logger_;
	std::unique_ptr<SaveSystem>& pending_;
};
