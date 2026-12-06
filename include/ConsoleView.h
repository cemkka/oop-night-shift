#pragma once
#include "ConsoleRenderer.h"
#include "DisplayStyle.h"

template<class Appearance = DisplayStyle>
class ConsoleView : public ConsoleRenderer {
public:
	explicit ConsoleView(Appearance appearance = Appearance()) : ConsoleRenderer(std::move(appearance)) {}
};
