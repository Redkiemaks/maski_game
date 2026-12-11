#pragma once

// Интерфейсы, через которые разные части программы общаются с игрой.
// Разделение по принципу Interface Segregation (буква I в SOLID):
//  - IGameView   — только чтение (нужен ботам);
//  - IWorld      — чтение + действия над миром (нужен ролям);
//  - IGameListener — подписчик на события (реализует консольный UI).
// Роли и боты зависят от абстракций, а не от конкретного GameEngine
// (Dependency Inversion — буква D).

#include <optional>
#include <string>
#include <vector>

#include "core/GameEvent.h"
#include "core/Types.h"

namespace maski {

class Mansion;
class Player;

class IGameView {
public:
    virtual ~IGameView() = default;

    virtual int turn() const = 0;
    virtual bool attacksAllowed() const = 0;
    virtual const Mansion& mansion() const = 0;
    virtual const Player& playerById(int id) const = 0;
    virtual std::vector<const Player*> allPlayers() const = 0;
    virtual std::vector<const Player*> alivePlayersIn(const std::string& room) const = 0;
    virtual std::optional<std::string> lastSignalRoom() const = 0;
};

class IWorld : public IGameView {
public:
    virtual Rng& rng() = 0;

    virtual bool attack(Player& attacker, Player& victim, const std::string& weapon) = 0;

    virtual void eliminate(Player& victim, const std::string& reason) = 0;

    virtual void emit(GameEvent event) = 0;
    virtual void emitToRoom(const std::string& room, std::string text) = 0;
    virtual void setSignalRoom(std::string room) = 0;
    virtual Player* randomAliveKiller() = 0;
};

class IGameListener {
public:
    virtual ~IGameListener() = default;
    virtual void onEvent(const GameEvent& event) = 0;
};

}
