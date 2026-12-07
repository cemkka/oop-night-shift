#include "FixedLevels.h"
#include <fstream>
#include <sstream>
#include <stdexcept>

FixedLevels::FixedLevels(const std::string& path) {
	std::ifstream file(path);
	if (!file) { throw std::runtime_error("Cannot open level file: " + path); }
	std::string contents, line;
	constexpr std::size_t MaximumFileSize = 65536;
	while (std::getline(file, line)) {
		if (line.size() > MaximumFileSize || contents.size() + line.size() + 1 > MaximumFileSize) {
			throw std::runtime_error("Level file too large");
		}
		contents += line + '\n';
	}
	if (file.bad()) { throw std::runtime_error("Cannot read levels"); }
	std::istringstream stream(contents);
	parse(stream);
}

FixedLevels::FixedLevels(std::istream& stream) { parse(stream); }

void FixedLevels::parse(std::istream& stream) {
	std::string magic;
	int version = 0, quantity = 0;
	constexpr int MaximumLevels = 32;
	if (!(stream >> magic >> version >> quantity) || magic != "NIGHT_SHIFT_LEVELS" || version != 1
		|| quantity < 1 || quantity > MaximumLevels) { throw std::runtime_error("Invalid level header"); }
	for (int index = 0; index < quantity; ++index) {
		int rows = 0, columns = 0;
		if (!(stream >> rows >> columns) || rows < Field::MinSize || rows > Field::MaxSize || columns < Field::MinSize || columns > Field::MaxSize) {
			throw std::runtime_error("Invalid level dimensions");
		}
		std::vector<std::string> layout;
		for (int row = 0; row < rows; ++row) {
			std::string line;
			if (!(stream >> line) || static_cast<int>(line.size()) != columns) { throw std::runtime_error("Invalid level row"); }
			layout.push_back(std::move(line));
		}
		LevelBuilder::fixed(layout);
		layouts_.push_back(std::move(layout));
	}
	if (!(stream >> std::ws).eof()) { throw std::runtime_error("Unexpected level data"); }
}

int FixedLevels::count() const { return static_cast<int>(layouts_.size()); }

std::unique_ptr<GameState> FixedLevels::create(int level) {
	if (level < 1 || level > count()) { throw std::out_of_range("Invalid fixed level"); }
	return LevelBuilder::fixed(layouts_.at(level - 1));
}

std::string FixedLevels::data() const {
	std::ostringstream stream;
	stream << "NIGHT_SHIFT_LEVELS 1\n" << count() << '\n';
	for (const auto& layout : layouts_) {
		stream << layout.size() << ' ' << layout.front().size() << '\n';
		for (const auto& row : layout) { stream << row << '\n'; }
	}
	return stream.str();
}

FixedLevels FixedLevels::restore(const std::string& data, int count) {
	std::istringstream stream(data);
	FixedLevels result(stream);
	if (count != result.count()) { throw std::runtime_error("Invalid fixed level count"); }
	return result;
}
