#pragma once
#include <istream>
#include <random>
#include <string>

class RandomState {
public:
	static void read(std::istream& stream, std::mt19937& generator);
	static std::mt19937 restore(const std::string& data);
};
