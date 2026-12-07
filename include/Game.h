#pragma once
#include "FixedLevels.h"
#include "RandomLevels.h"
#include "SaveSystem.h"
#include <limits>

template<class LevelSource = FixedLevels>
class Game {
public:
	explicit Game(LevelSource source = LevelSource()) : source_(std::move(source)), state_(source_.create(level_)) {}
	bool command(const Command& input) {
		events_.clear();
		if (lost() || won()) { return false; }
		advanceLevel();
		bool running = state_->command(input);
		collectEvents();
		if (running) {
			advanceLevel();
			if (won() || lost()) { events_.push_back({won() ? "victory" : "defeat", false}); }
		}
		return running;
	}
	template<class Controller>
	void run(Controller& controller) { while (controller.update(*this)) {} }
	bool won() const { return state_->won() && !state_->menu_.rewardsPending() && source_.count() != 0 && level_ == source_.count(); }
	bool lost() const { return state_->lost(); }
	int level() const { return level_; }
	const GameState& state() const { return *state_; }
	std::vector<GameEvent> takeEvents() {
		collectEvents();
		std::vector<GameEvent> result;
		result.swap(events_);
		return result;
	}
	void save(const std::string& path) const { SaveSystem::write(path, LevelSource::Mode, source_.count(), level_, source_.data(), *state_); }
	static Game restore(SaveSystem archive) {
		if (archive.mode != LevelSource::Mode || !archive.state) { throw std::runtime_error("Wrong save strategy"); }
		auto source = LevelSource::restore(archive.strategy, archive.count);
		return Game(std::move(source), std::move(archive.state), archive.level);
	}
	void load(const std::string& path) {
		auto replacement = restore(SaveSystem::read(path));
		using std::swap;
		swap(source_, replacement.source_);
		swap(state_, replacement.state_);
		swap(level_, replacement.level_);
		swap(events_, replacement.events_);
	}
private:
	void collectEvents() {
		auto pending = state_->takeEvents();
		for (auto& event : pending) { events_.push_back(std::move(event)); }
	}
	void advanceLevel() {
		if (!state_->won() || state_->menu_.rewardsPending() || (source_.count() != 0 && level_ == source_.count())) { return; }
		if (level_ == LevelBuilder::MaximumLevel) { throw std::runtime_error("Maximum supported level reached: characteristic range exhausted"); }
		collectEvents();
		auto nextSource = source_;
		auto next = nextSource.create(level_ + 1);
		LevelBuilder::transfer(*state_, *next);
		using std::swap;
		swap(source_, nextSource);
		state_ = std::move(next);
		++level_;
		events_.push_back({"level from=" + std::to_string(level_ - 1) + " to=" + std::to_string(level_), false});
	}
	Game(LevelSource source, std::unique_ptr<GameState> state, int level)
		: source_(std::move(source)), level_(level), state_(std::move(state)) {}
	friend class SaveSystem;
	friend class Lab3Tests;
	friend class TestSuite;
	LevelSource source_;
	int level_ = 1;
	std::unique_ptr<GameState> state_;
	std::vector<GameEvent> events_;
};
