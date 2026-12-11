#pragma once

// Action — одно действие игрока за ход. Его создаёт либо парсер команд (человек),
// либо "мозг" бота. Движок одинаково обрабатывает оба случая.

#include <string>
#include <utility>

#include "core/Types.h"

namespace maski {

struct Action {
    ActionType type = ActionType::Wait;
    std::string room;
    int target = -1;

    static Action wait() { return Action{}; }

    static Action moveTo(std::string room) {
        Action a;
        a.type = ActionType::Move;
        a.room = std::move(room);
        return a;
    }

    static Action secret() {
        Action a;
        a.type = ActionType::Secret;
        return a;
    }

    static Action ability(ActionType type, int target = -1) {
        Action a;
        a.type = type;
        a.target = target;
        return a;
    }
};

}
