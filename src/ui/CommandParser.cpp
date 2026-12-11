// Разбор команд: строка -> Command, ошибки ввода -> ParseError.

#include "ui/CommandParser.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <map>
#include <sstream>
#include <vector>

#include "core/Errors.h"
#include "core/Mansion.h"

namespace maski {
namespace {

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

int parsePlayerId(std::string token) {
    if (!token.empty() && token.front() == '#') {
        token.erase(token.begin());
    }
    int value = -1;
    const auto [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), value);
    if (token.empty() || ec != std::errc{} || ptr != token.data() + token.size() || value < 0) {
        throw ParseError("«" + token + "» — не номер игрока. Номера смотрите командой players");
    }
    return value;
}

const std::map<std::string, CommandKind> kMetaCommands{
    {"help", CommandKind::Help},       {"h", CommandKind::Help},      {"?", CommandKind::Help},
    {"look", CommandKind::Look},       {"l", CommandKind::Look},      {"map", CommandKind::Map},
    {"m", CommandKind::Map},           {"players", CommandKind::Players}, {"p", CommandKind::Players},
    {"who", CommandKind::Players},     {"log", CommandKind::Log},     {"rules", CommandKind::Rules},
    {"quit", CommandKind::Quit},       {"q", CommandKind::Quit},      {"exit", CommandKind::Quit},
};

const std::map<std::string, ActionType> kTargetedActions{
    {"kill", ActionType::Melee},   {"k", ActionType::Melee},     {"throw", ActionType::Throw},
    {"t", ActionType::Throw},      {"shoot", ActionType::Shoot}, {"shield", ActionType::Shield},
    {"reveal", ActionType::Reveal}, {"check", ActionType::Reveal},
};

}

Command CommandParser::parse(const std::string& line) const {
    std::istringstream stream(line);
    std::vector<std::string> tokens;
    for (std::string token; stream >> token;) {
        tokens.push_back(std::move(token));
    }
    if (tokens.empty()) {
        throw ParseError("пустая команда");
    }
    const std::string verb = toLower(tokens.front());
    const std::size_t argCount = tokens.size() - 1;
    const auto requireArgs = [&](std::size_t expected, const std::string& usage) {
        if (argCount != expected) {
            throw ParseError("неверное число аргументов. Пример: " + usage);
        }
    };

    Command cmd;
    if (const auto it = kMetaCommands.find(verb); it != kMetaCommands.end()) {
        requireArgs(0, verb);
        cmd.kind = it->second;
        return cmd;
    }
    if (verb == "save") {
        if (argCount > 1) throw ParseError("пример: save или save моя_игра.txt");
        cmd.kind = CommandKind::Save;
        cmd.argument = argCount == 1 ? tokens[1] : "";
        return cmd;
    }

    cmd.kind = CommandKind::GameAction;
    if (verb == "wait" || verb == "w") {
        requireArgs(0, "wait");
        cmd.action = Action::wait();
    } else if (verb == "go" || verb == "g") {
        requireArgs(1, "go kitchen  или  go 3");
        const auto room = mansion_.resolveRoom(tokens[1]);
        if (!room) {
            throw ParseError("нет комнаты «" + tokens[1] + "». Список комнат: map");
        }
        cmd.action = Action::moveTo(*room);
    } else if (verb == "secret" || verb == "s") {
        requireArgs(0, "secret");
        cmd.action = Action::secret();
    } else if (verb == "signal") {
        requireArgs(0, "signal");
        cmd.action = Action::ability(ActionType::Signal);
    } else if (const auto it = kTargetedActions.find(verb); it != kTargetedActions.end()) {
        requireArgs(1, verb + " 3");
        cmd.action = Action::ability(it->second, parsePlayerId(tokens[1]));
    } else {
        throw ParseError("неизвестная команда «" + tokens.front() + "». Список команд: help");
    }
    return cmd;
}

}
