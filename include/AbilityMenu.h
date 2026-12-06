#pragma once
#include "Field.h"
#include "Command.h"
#include <string>

class AbilityMenu {
public:
	explicit AbilityMenu(Field& field);
	bool active() const;
	bool rewardsPending() const;
	bool offerRewards();
	void startUse();
	void handle(const Command& input, std::string& message);
	std::string prompt() const;
	void cancel();
	bool failed() const;
private:
	bool failed_ = false;
	template<class> friend class Game;
	friend class SaveSystem;
	friend class LevelBuilder;
	enum class Mode { Initial, Command, Selection, Target, Reward };
	Field& field_;
	Mode mode_ = Mode::Initial;
	int selected_ = 0;
	int awardedRank_ = 1;
	void choose(const Command& input, std::string& message);
	void use(const Command& input, std::string& message);
	void apply(int row, int column, std::string& message);
};
