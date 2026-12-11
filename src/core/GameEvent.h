#pragma once

// GameEvent — сообщение о произошедшем в игре. Движок не печатает в консоль,
// а только порождает события; UI сам решает, как их показать.
// У события есть "аудитория": все игроки или только некоторые (свидетели,
// сам игрок). Так человек видит лишь то, что его персонаж мог увидеть.

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace maski {

struct GameEvent {
    std::string text;
    bool isPublic = true;
    std::vector<int> audience;

    bool visibleTo(int playerId) const {
        return isPublic || std::find(audience.begin(), audience.end(), playerId) != audience.end();
    }

    static GameEvent everyone(std::string text) {
        GameEvent e;
        e.text = std::move(text);
        return e;
    }

    static GameEvent only(int playerId, std::string text) {
        return group(std::vector<int>{playerId}, std::move(text));
    }

    static GameEvent group(std::vector<int> ids, std::string text) {
        GameEvent e;
        e.text = std::move(text);
        e.isPublic = false;
        e.audience = std::move(ids);
        return e;
    }
};

}
