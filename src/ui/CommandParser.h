#pragma once

// Разбор текстовых команд. Относится к UI: превращает строку в Command.
// Игровой смысл (можно ли так ходить) проверяет уже движок.

#include <string>

#include "core/Action.h"

namespace maski {

class Mansion;

enum class CommandKind { GameAction, Help, Look, Map, Players, Log, Rules, Save, Quit };

struct Command {
    CommandKind kind = CommandKind::Help;
    Action action;
    std::string argument;
};

class CommandParser final {
public:
    explicit CommandParser(const Mansion& mansion) : mansion_(mansion) {}
    Command parse(const std::string& line) const;

private:
    const Mansion& mansion_;
};

}
