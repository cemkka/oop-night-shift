#include "ConsoleApplication.h"
#include <stdexcept>
#include <sstream>
#include <set>

void ConsoleApplication::playState(GameState& state, std::istream& input, const InputSystem& controls) {
	ConsoleRenderer renderer;
	while (true) {
		renderer.draw(state.field(), state.factory(), state.turn(), state.message(), state.displayMode());
		if (state.won() || state.lost()) { renderer.message(state.won() ? "Победа! Музей в безопасности." : "Поражение. Смотритель вышел из строя."); break; }
		renderer.message(state.prompt());
		Command command;
		if (!controls.read(input, command, state.selecting()) || !state.command(command)) { renderer.message("Смена завершена."); break; }
	}
}

unsigned ConsoleApplication::categories(const std::string& value) {
	if (value == "none") { return 0; }
	if (value == "all") { return LogCategory::All; }
	std::istringstream stream(value);
	std::string name;
	unsigned result = 0;
	std::set<std::string> seen;
	while (std::getline(stream, name, ',')) {
		if (!seen.insert(name).second) { throw std::runtime_error("Repeated logging category"); }
		if (name == "program") { result |= LogCategory::Program; }
		else if (name == "game") { result |= LogCategory::Game; }
		else if (name == "program_error") { result |= LogCategory::ProgramError; }
		else if (name == "game_error") { result |= LogCategory::GameError; }
		else { throw std::runtime_error("Unknown logging category: " + name); }
	}
	if (result == 0 || value.back() == ',') { throw std::runtime_error("Empty logging category"); }
	return result;
}

void ConsoleApplication::run(const std::vector<std::string>& arguments) {
	bool configured = true, split = false;
	unsigned mask = LogCategory::All;
	try {
		for (const auto& argument : arguments) {
			if (argument == "--theme=standard") { configured = false; }
			else if (argument == "--theme=file") { configured = true; }
			else if (argument == "--logs=single") { split = false; }
			else if (argument == "--logs=split") { split = true; }
			else if (argument.rfind("--categories=", 0) == 0) { mask = categories(argument.substr(std::string("--categories=").size())); }
			else { throw std::runtime_error("Unknown argument: " + argument); }
		}
		if (configured && split) { menu<FileAppearance, SplitLogFiles>(mask); }
		else if (configured) { menu<FileAppearance, SingleLogFile>(mask); }
		else if (split) { menu<DisplayStyle, SplitLogFiles>(mask); }
		else { menu<DisplayStyle, SingleLogFile>(mask); }
	} catch (const std::exception& error) { ConsoleRenderer().message(error.what()); }
}
