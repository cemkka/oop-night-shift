#pragma once
#include "GameState.h"
#include <random>

class LevelBuilder {
public:
	static constexpr int MapSize = 10;
	static constexpr int FactoryRow = 6;
	static constexpr int FactoryColumn = 6;
	static constexpr int FactoryPeriod = 5;
	static constexpr int InitialStatusPercent = 30;
	static constexpr int StatusPercentIncrease = 5;
	static constexpr int MaximumStatusPercent = 70;
	static constexpr int LevelsPerEnemyRank = 2;
	static constexpr int MaximumEnemyRank = 10;
	static constexpr int MaximumLevel = 1000000;
	static std::unique_ptr<GameState> fixed(const std::vector<std::string>& layout);
	static std::unique_ptr<GameState> random(int level, std::mt19937& generator);
	static void transfer(GameState& previous, GameState& next);
	static int statusPercent(int level);
	static int enemyRank(int level);
	static bool connected(const std::vector<std::string>& layout);
};
