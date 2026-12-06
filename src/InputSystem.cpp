#include "InputSystem.h"
#include <cctype>
#include <fstream>
#include <set>
#include <sstream>

InputSystem::InputSystem() { defaults(); }

std::map<std::string, Command::Kind> InputSystem::names() {
	return {{"up", Command::Kind::Up}, {"down", Command::Kind::Down}, {"left", Command::Kind::Left},
		{"right", Command::Kind::Right}, {"end_turn", Command::Kind::EndTurn}, {"shutdown", Command::Kind::Shutdown},
		{"ability", Command::Kind::Ability}, {"inventory", Command::Kind::Inventory}, {"display", Command::Kind::Display},
		{"menu", Command::Kind::Menu}, {"save", Command::Kind::Save}, {"load", Command::Kind::Load}, {"cancel", Command::Kind::Cancel}};
}

void InputSystem::defaults() {
	bindings_ = {{'w', Command::Kind::Up}, {'s', Command::Kind::Down}, {'a', Command::Kind::Left},
		{'d', Command::Kind::Right}, {'e', Command::Kind::EndTurn}, {'f', Command::Kind::Shutdown},
		{'r', Command::Kind::Ability}, {'i', Command::Kind::Inventory}, {'v', Command::Kind::Display},
		{'q', Command::Kind::Menu}, {'k', Command::Kind::Save}, {'l', Command::Kind::Load}, {'c', Command::Kind::Cancel}};
}

bool InputSystem::load(const std::string& path) {
	std::ifstream file(path);
	std::map<char, Command::Kind> replacement;
	std::set<Command::Kind> assigned;
	const auto commands = names();
	bool valid = file.is_open();
	std::string line;
	while (valid && std::getline(file, line)) {
		std::istringstream row(line);
		row >> std::ws;
		if (row.eof() || row.peek() == '#') { continue; }
		std::string name, key, extra;
		if (!(row >> name >> key) || (row >> extra) || commands.count(name) == 0 || key.size() != 1
			|| !std::isalpha(static_cast<unsigned char>(key[0])) || static_cast<unsigned char>(key[0]) > 127) {
			valid = false;
			break;
		}
		char value = static_cast<char>(std::tolower(static_cast<unsigned char>(key[0])));
		valid = replacement.emplace(value, commands.at(name)).second && assigned.insert(commands.at(name)).second;
	}
	valid = valid && !file.bad() && assigned.size() == commands.size();
	if (!valid) {
		defaults();
		notice_ = "Файл управления недоступен или некорректен. Используется полный стандартный набор клавиш.";
		return false;
	}
	bindings_ = std::move(replacement);
	notice_.clear();
	return true;
}

Command InputSystem::decode(const std::string& line, bool selection) const {
	std::istringstream stream(line);
	std::string text;
	std::getline(stream >> std::ws, text);
	while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) { text.pop_back(); }
	if (text.size() == 1) {
		char key = static_cast<char>(std::tolower(static_cast<unsigned char>(text[0])));
		auto found = bindings_.find(key);
		if (found != bindings_.end()) { return {found->second}; }
	}
	if (selection) {
		std::istringstream numbers(text);
		int first = 0, second = 0;
		if (numbers >> first) {
			if ((numbers >> std::ws).eof()) { return {Command::Kind::Choice, first}; }
			if ((numbers >> second) && (numbers >> std::ws).eof()) { return {Command::Kind::Target, first, second}; }
		}
	}
	return {};
}

bool InputSystem::read(std::istream& stream, Command& command, bool selection) const {
	std::string line;
	if (!std::getline(stream, line)) { return false; }
	command = decode(line, selection);
	return true;
}

std::string InputSystem::help() const {
	const std::map<Command::Kind, std::string> descriptions{
		{Command::Kind::Up, "вверх"}, {Command::Kind::Down, "вниз"}, {Command::Kind::Left, "влево"}, {Command::Kind::Right, "вправо"},
		{Command::Kind::EndTurn, "конец хода"}, {Command::Kind::Shutdown, "отключить станок"}, {Command::Kind::Ability, "способность"},
		{Command::Kind::Inventory, "инвентарь"}, {Command::Kind::Display, "режим карты"}, {Command::Kind::Menu, "главное меню"},
		{Command::Kind::Save, "сохранить"}, {Command::Kind::Load, "загрузить"}, {Command::Kind::Cancel, "отмена выбора"}
	};
	std::string result;
	for (const auto& entry : names()) {
		for (const auto& binding : bindings_) {
			if (binding.second == entry.second) { result += binding.first + std::string(": ") + descriptions.at(entry.second) + "; "; }
		}
	}
	return result;
}

const std::string& InputSystem::notice() const { return notice_; }
