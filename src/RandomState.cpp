#include "RandomState.h"
#include <limits>
#include <sstream>
#include <stdexcept>

void RandomState::read(std::istream& stream, std::mt19937& generator) {
	std::ostringstream validated;
	bool nonzero = false;
	for (std::size_t index = 0; index < std::mt19937::state_size; ++index) {
		long long value = 0;
		if (!(stream >> value) || value < 0 || static_cast<unsigned long long>(value) > std::mt19937::max()) {
			throw std::runtime_error("Invalid generator word");
		}
		nonzero = nonzero || value != 0;
		validated << value << ' ';
	}
	int position = 0;
	if (!(stream >> position) || position < 0 || position > static_cast<int>(std::mt19937::state_size) || !nonzero) {
		throw std::runtime_error("Invalid generator position or state");
	}
	validated << position;
	std::istringstream input(validated.str());
	if (!(input >> generator)) { throw std::runtime_error("Cannot restore generator"); }
}

std::mt19937 RandomState::restore(const std::string& data) {
	std::istringstream stream(data);
	std::mt19937 generator;
	read(stream, generator);
	if (!(stream >> std::ws).eof()) { throw std::runtime_error("Unexpected generator data"); }
	return generator;
}
