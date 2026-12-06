#pragma once
#include <map>
#include <string>
#include <utility>

class DisplayStyle {
public:
	bool load(const std::string& path);
	std::string render(int mode, char symbol, bool status, const std::string& fallback) const;
	const std::string& notice() const;
private:
	std::map<std::pair<int, char>, std::pair<char, int>> entries_;
	std::string notice_;
};
