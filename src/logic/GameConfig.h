#pragma once

#include <optional>
#include <string>

#include "core/Errors.h"
#include "core/Types.h"

namespace maski {

struct GameConfig {
    static constexpr int kMinPlayers = 4;
    static constexpr int kMaxPlayers = 12;

    int playerCount = 8;
    int roundTurns = 30;
    int graceTurns = 2;
    Difficulty difficulty = Difficulty::Normal;
    double ghostChance = 0.35;
    unsigned seed = 0;
    std::string humanName = "Игрок";
    std::optional<RoleKind> forcedHumanRole;
    double rareRoleWeight = 1.0;

    void validate() const {
        if (playerCount < kMinPlayers || playerCount > kMaxPlayers) {
            throw ConfigError("Игроков должно быть от 4 до 12");
        }
        if (roundTurns < 5 || roundTurns > 200) {
            throw ConfigError("Длина раунда должна быть от 5 до 200 ходов");
        }
        if (graceTurns < 0 || graceTurns >= roundTurns) {
            throw ConfigError("Льготный период должен быть короче раунда");
        }
        if (ghostChance < 0.0 || ghostChance > 1.0) {
            throw ConfigError("Шанс призрака должен быть от 0 до 1");
        }
        if (!(rareRoleWeight > 0.0)) {
            throw ConfigError("Вес редкой роли должен быть положительным");
        }
        if (forcedHumanRole == RoleKind::Ghost) {
            throw ConfigError("Призраком нельзя начать — им становятся после гибели");
        }
        if (humanName.empty()) {
            throw ConfigError("Имя игрока не может быть пустым");
        }
    }
};

}
