#pragma once
#include "LogCategory.h"
#include "SingleLogFile.h"

template<class Output = SingleLogFile>
class Logger {
public:
	explicit Logger(unsigned categories = LogCategory::All, Output output = Output())
		: categories_(categories), output_(std::move(output)) {}
	void write(LogCategory::Value category, const std::string& message) const noexcept {
		if ((categories_ & category) == 0) { return; }
		try { output_.write(category == LogCategory::ProgramError || category == LogCategory::GameError,
			std::string("[") + LogCategory::name(category) + "] " + message); }
		catch (...) {}
	}
private:
	unsigned categories_;
	Output output_;
};
