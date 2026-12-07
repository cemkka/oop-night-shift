#pragma once
#include "LevelBuilder.h"
#include "RandomState.h"
#include <sstream>
#include <stdexcept>

template<int Count>
class RandomLevels {
public:
	static_assert(Count >= 0 && Count <= LevelBuilder::MaximumLevel);
	static constexpr const char* Mode = Count == 0 ? "endless" : "random";
	explicit RandomLevels(unsigned seed = std::random_device{}()) : generator_(seed) {}
	int count() const { return Count; }
	std::unique_ptr<GameState> create(int level) {
		if (level < 1 || level > LevelBuilder::MaximumLevel || (Count != 0 && level > Count)) { throw std::invalid_argument("Invalid level"); }
		return LevelBuilder::random(level, generator_);
	}
	std::string data() const {
		std::ostringstream stream;
		stream << generator_;
		return stream.str();
	}
	static RandomLevels restore(const std::string& data, int count) {
		if (count != Count) { throw std::runtime_error("Level count differs from template parameter"); }
		RandomLevels result(0);
		result.generator_ = RandomState::restore(data);
		return result;
	}
private:
	std::mt19937 generator_;
};
