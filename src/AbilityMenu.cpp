#include "AbilityMenu.h"
#include "abilities/AbilityCatalog.h"
#include "statuses/Overload.h"

AbilityMenu::AbilityMenu(Field& field) : field_(field) {}

bool AbilityMenu::active() const { return mode_ != Mode::Command; }

bool AbilityMenu::rewardsPending() const { return mode_ == Mode::Reward; }

bool AbilityMenu::offerRewards() {
	if (field_.robot(Robot::PlayerId).rank() > awardedRank_) {
		mode_ = Mode::Reward;
		return true;
	}
	return false;
}

void AbilityMenu::startUse() { mode_ = Mode::Selection; }

void AbilityMenu::handle(const Command& input, std::string& message) {
	failed_ = false;
	if (mode_ == Mode::Initial || mode_ == Mode::Reward) {
		choose(input, message);
	} else {
		use(input, message);
	}
}

void AbilityMenu::choose(const Command& input, std::string& message) {
	int choice = input.first;
	if (input.kind != Command::Kind::Choice || choice < 1 || choice > AbilityCatalog::Count) {
		failed_ = true;
		message = "Введите номер от 1 до " + std::to_string(AbilityCatalog::Count) + "; возврат в главное меню — см. команды.";
		return;
	}
	auto ability = AbilityCatalog::create(choice);
	int index = AbilityCatalog::find(field_.robot(Robot::PlayerId), ability->kind());
	if (index < 0) {
		field_.addAbility(Robot::PlayerId, std::move(ability));
		message = "Способность получена.";
	} else {
		if (!field_.robot(Robot::PlayerId).ability(index).canUpgrade()) {
			failed_ = true;
		message = "Достигнут предел улучшения. Награда сохранена; выберите другую способность.";
			return;
		}
		field_.upgradeAbility(Robot::PlayerId, index);
		message = "Способность улучшена.";
	}
	bool reward = mode_ == Mode::Reward;
	mode_ = Mode::Command;
	if (reward) {
		++awardedRank_;
		offerRewards();
	}
}

void AbilityMenu::apply(int row, int column, std::string& message) {
	const Robot& player = field_.robot(Robot::PlayerId);
	const Ability& ability = player.ability(selected_);
	bool overloaded = false;
	for (int index = 0; index < player.statusCount(); ++index) {
		overloaded = overloaded || dynamic_cast<const Overload*>(&player.status(index)) != nullptr;
	}
	bool success = field_.applyAbility(Robot::PlayerId, selected_, row, column);
	failed_ = !success;
	if (success) {
		message = "Способность применена.";
	} else if (overloaded) {
		message = "Перегрузка отменила способность и снялась. Энергия не потрачена.";
	} else if (player.energy() < ability.energyCost()) {
		message = "Недостаточно энергии.";
	} else if (ability.kind() == Ability::Kind::Teleportation && !player.canMove()) {
		message = "Замедление запрещает телепортацию.";
	} else {
		message = "Недопустимая цель: проверьте границы и радиус. Для удара нужен другой робот, для телепортации — свободная проходимая клетка.";
	}
	mode_ = Mode::Command;
	offerRewards();
}

void AbilityMenu::use(const Command& input, std::string& message) {
	if (mode_ == Mode::Target) {
		if (input.kind != Command::Kind::Target) {
			failed_ = true;
		message = "Введите два целых числа: строку и столбец; возврат в главное меню — см. команды.";
			return;
		}
		apply(input.first, input.second, message);
		return;
	}
	int choice = input.first;
	const Robot& player = field_.robot(Robot::PlayerId);
	if (input.kind != Command::Kind::Choice || choice < 1 || choice > player.abilityCount()) {
		failed_ = true;
		message = "Неверный номер способности; возврат в главное меню — см. команды.";
		return;
	}
	selected_ = choice - 1;
	if (AbilityCatalog::requiresTarget(player.ability(selected_))) {
		mode_ = Mode::Target;
		message = "Выберите цель.";
	} else {
		apply(0, 0, message);
	}
}

std::string AbilityMenu::prompt() const {
	if (mode_ == Mode::Selection) {
		return "Введите номер способности из списка; возврат в главное меню — см. команды.";
	}
	if (mode_ == Mode::Target) {
		return "Введите строку и столбец через пробел. Нумерация с 0; возврат в главное меню — см. команды.";
	}
	if (mode_ == Mode::Command) {
		return "";
	}
	std::string text = mode_ == Mode::Initial ? "Выберите начальную способность:\n"
		: "Награда за ранг " + std::to_string(awardedRank_ + 1) + ":\n";
	for (int choice = 1; choice <= AbilityCatalog::Count; ++choice) {
		auto ability = AbilityCatalog::create(choice);
		int index = AbilityCatalog::find(field_.robot(Robot::PlayerId), ability->kind());
		text += std::to_string(choice) + " — " + ability->name() + ": ";
		if (index < 0) {
			text += "получить, " + std::to_string(ability->energyCost()) + " энергии";
		} else {
			text += field_.robot(Robot::PlayerId).ability(index).canUpgrade() ? "улучшить" : "предел улучшений";
		}
		text += '\n';
	}
	return text + "Введите номер; возврат в главное меню — см. команды.";
}

void AbilityMenu::cancel() { if (mode_ == Mode::Selection || mode_ == Mode::Target) { mode_ = Mode::Command; } }

bool AbilityMenu::failed() const { return failed_; }
