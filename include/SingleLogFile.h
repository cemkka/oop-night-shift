#pragma once
#include <fstream>
#include <string>

class SingleLogFile {
public:
	explicit SingleLogFile(std::string prefix = "night_shift") : prefix_(std::move(prefix)) {}
	void write(bool, const std::string& line) const {
		std::ofstream stream(prefix_ + ".log", std::ios::app | std::ios::binary);
		stream << line << '\n';
	}
private:
	std::string prefix_;
};
