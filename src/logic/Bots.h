#pragma once

// "Мозги" ботов — паттерн Стратегия. Движок не знает, как думает бот:
// он просит IBotBrain решить, что делать. Добавить новую стратегию можно,
// не трогая движок (буква O в SOLID — открыт для расширения).

#include <memory>
#include <string>

#include "core/Action.h"
#include "core/Types.h"

namespace maski {

class IGameView;
class Player;

class IBotBrain {
public:
    virtual ~IBotBrain() = default;
    virtual Action decide(const Player& self, const IGameView& game, Rng& rng) = 0;
    virtual std::string name() const = 0;
};

class RandomBrain final : public IBotBrain {
public:
    Action decide(const Player& self, const IGameView& game, Rng& rng) override;
    std::string name() const override { return "случайный"; }
};

class SmartBrain final : public IBotBrain {
public:
    Action decide(const Player& self, const IGameView& game, Rng& rng) override;
    std::string name() const override { return "умный"; }

private:
    Action decideKiller(const Player& self, const IGameView& game, Rng& rng) const;
    Action decideSheriff(const Player& self, const IGameView& game, Rng& rng) const;
    Action decideSupport(const Player& self, const IGameView& game, Rng& rng) const;
    Action decideGhost(const Player& self, const IGameView& game, Rng& rng) const;
};

std::unique_ptr<IBotBrain> makeBrain(Difficulty difficulty);

}
