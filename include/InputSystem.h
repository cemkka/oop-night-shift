#pragma once
#include "Command.h"
#include <istream>
#include <map>
#include <string>

class InputSystem {
public:
	InputSystem();
	bool load(const std::string& path);
	Command decode(const std::string& line, bool selection = false) const;
	bool read(std::istream& stream, Command& command, bool selection = false) const;
	std::string help() const;
	const std::string& notice() const;
private:
	std::map<char, Command::Kind> bindings_;
	std::string notice_;
	static std::map<std::string, Command::Kind> names();
	void defaults();
};
