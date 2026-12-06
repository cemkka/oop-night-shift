#pragma once
#include "DisplayStyle.h"

class FileAppearance : public DisplayStyle {
public:
	explicit FileAppearance(const std::string& path = "config/display.txt") { load(path); }
};
