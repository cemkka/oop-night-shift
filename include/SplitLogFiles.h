#pragma once
#include <fstream>
#include <string>

class SplitLogFiles {
public:
	explicit SplitLogFiles(std::string prefix = "night_shift") : prefix_(std::move(prefix)) {}
	void write(bool error, const std::string& line) const {
		std::ofstream stream(prefix_ + (error ? ".error.log" : ".info.log"), std::ios::app | std::ios::binary);
		stream << line << '\n';
	}
private:
	std::string prefix_;
};
