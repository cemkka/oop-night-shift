#include "ConsoleApplication.h"

int main(int argc, char* argv[]) {
	std::vector<std::string> arguments;
	for (int index = 1; index < argc; ++index) { arguments.emplace_back(argv[index]); }
	ConsoleApplication application;
	application.run(arguments);
	return 0;
}
