#include "DisplayStyle.h"
#include <fstream>
#include <sstream>

bool DisplayStyle::load(const std::string& path) {
	std::ifstream file(path);
	std::map<std::pair<int, char>, std::pair<char, int>> replacement;
	const std::map<std::string, int> modes{{"standard", 0}, {"enemies", 1}, {"impassable", 2}, {"statuses", 3}};
	const std::map<std::string, char> tokens{{"unknown", '?'}, {"player", '@'}, {"enemy", 'E'}, {"ally", '+'},
		{"factory", 'F'}, {"wall", '#'}, {"slow", '~'}, {"floor", '.'}, {"status", '!'}};
	bool valid = file.is_open();
	std::string line;
	while (valid && std::getline(file, line)) {
		std::istringstream row(line);
		row >> std::ws;
		if (row.eof() || row.peek() == '#') { continue; }
		std::string mode, token, glyph, extra;
		int color = 0;
		if (!(row >> mode >> token >> glyph >> color) || (row >> extra) || modes.count(mode) == 0 || tokens.count(token) == 0
			|| glyph.size() != 1 || glyph[0] < '!' || glyph[0] > '~' || (token == "status" && mode != "statuses")
			|| (color != 0 && (color < 30 || color > 37) && (color < 90 || color > 97))) { valid = false; break; }
		valid = replacement.emplace(std::make_pair(modes.at(mode), tokens.at(token)), std::make_pair(glyph[0], color)).second;
	}
	constexpr std::size_t RequiredEntries = 33;
	if (!valid || file.bad() || replacement.size() != RequiredEntries) {
		entries_.clear();
		notice_ = "Файл отображения недоступен или некорректен. Используется стандартное оформление.";
		return false;
	}
	entries_ = std::move(replacement);
	notice_.clear();
	return true;
}

std::string DisplayStyle::render(int mode, char symbol, bool status, const std::string& fallback) const {
	if (entries_.empty()) { return fallback; }
	auto entry = entries_.find({mode, status && mode == 3 ? '!' : symbol});
	if (entry == entries_.end()) { return fallback; }
	char glyph = entry->second.first == '=' ? symbol : entry->second.first;
	int color = entry->second.second;
	return color == 0 ? std::string(1, glyph) : "\x1b[" + std::to_string(color) + "m" + glyph + "\x1b[0m";
}

const std::string& DisplayStyle::notice() const { return notice_; }
