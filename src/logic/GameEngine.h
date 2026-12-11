#pragma once

// GameEngine — бизнес-логика раунда. Ничего не печатает и ничего не читает
// с клавиатуры: принимает Action, возвращает результат через события
// (IGameListener). Поэтому тот же движок можно подключить к GUI или тестам.

#include <iosfwd>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/Action.h"
#include "core/Mansion.h"
#include "core/Player.h"
#include "core/RingBuffer.h"
#include "core/World.h"
#include "logic/Bots.h"
#include "logic/GameConfig.h"

namespace maski {

class GameEngine final : public IWorld {
public:
    static constexpr int kHumanId = 0;
    static constexpr int kSaveVersion = 1;

    GameEngine(GameConfig config, Mansion mansion);

    void setListener(IGameListener* listener) noexcept { listener_ = listener; }
    void start();

    void playTurn(const Action& humanAction);
    void playTurnAsSpectator();

    bool finished() const noexcept { return outcome_ != Outcome::None; }
    Outcome outcome() const noexcept { return outcome_; }
    int maxTurns() const noexcept { return config_.roundTurns; }
    const GameConfig& config() const noexcept { return config_; }
    const Player& human() const { return playerById(kHumanId); }
    bool humanCanAct() const { return canAct(human()); }
    const RingBuffer<std::string>& history() const noexcept { return history_; }

    void save(std::ostream& out) const;
    static std::unique_ptr<GameEngine> load(std::istream& in);

    int turn() const override { return turn_; }
    bool attacksAllowed() const override { return turn_ > config_.graceTurns; }
    const Mansion& mansion() const override { return mansion_; }
    const Player& playerById(int id) const override;
    std::vector<const Player*> allPlayers() const override;
    std::vector<const Player*> alivePlayersIn(const std::string& room) const override;
    std::optional<std::string> lastSignalRoom() const override { return signalRoom_; }

    Rng& rng() override { return rng_; }
    bool attack(Player& attacker, Player& victim, const std::string& weapon) override;
    void eliminate(Player& victim, const std::string& reason) override;
    void emit(GameEvent event) override;
    void emitToRoom(const std::string& room, std::string text) override;
    void setSignalRoom(std::string room) override { signalRoom_ = std::move(room); }
    Player* randomAliveKiller() override;

private:
    Player& mutablePlayer(int id);
    bool canAct(const Player& player) const;
    void apply(Player& actor, const Action& action);
    void runBots();
    void endTurn();
    void updateSightings();
    void shareRumours();
    void updateOutcome();
    void kill(Player& victim, Player* killer, const std::string& how, const std::vector<int>& witnesses);
    void maybeBecomeGhost(Player& victim);
    void createBrains();
    std::vector<int> idsInRoom(const std::string& room, const std::vector<int>& exclude) const;
    const std::string& roomName(const std::string& id) const { return mansion_.room(id).name; }
    static std::unique_ptr<Player> readPlayer(std::istream& in, const Mansion& mansion, int expectedId);

    GameConfig config_;
    Mansion mansion_;
    Rng rng_;
    std::vector<std::unique_ptr<Player>> players_;
    std::unordered_map<int, std::unique_ptr<IBotBrain>> brains_;
    RingBuffer<std::string> history_;
    IGameListener* listener_ = nullptr;
    int turn_ = 1;
    Outcome outcome_ = Outcome::None;
    std::optional<std::string> signalRoom_;
    bool started_ = false;
};

}
