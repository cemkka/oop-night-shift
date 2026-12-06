#pragma once

class Command {
public:
	enum class Kind { Up, Down, Left, Right, EndTurn, Shutdown, Ability, Inventory, Display, Menu, Save, Load, Cancel, Choice, Target, Invalid };
	Kind kind = Kind::Invalid;
	int first = 0;
	int second = 0;
};
