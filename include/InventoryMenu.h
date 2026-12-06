#pragma once
#include "Field.h"
#include "Command.h"
#include <string>

class InventoryMenu {
public:
	explicit InventoryMenu(Field& field);
	bool active() const;
	void open();
	void handle(const Command& input, std::string& message);
	std::string prompt() const;
	void cancel();
	bool failed() const;
private:
	bool failed_ = false;
	friend class SaveSystem;
	Field& field_;
	bool active_ = false;
};
