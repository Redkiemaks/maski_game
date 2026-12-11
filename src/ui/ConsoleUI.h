#pragma once

// Консольный интерфейс: меню, ввод команд, вывод событий.
// Никаких игровых правил здесь нет — только показ и ввод.
// Слушает движок через интерфейс IGameListener.

#include <iosfwd>
#include <string>

#include "core/World.h"

namespace maski {

class GameEngine;
class StatsRepository;

class ConsoleUI final : public IGameListener {
public:
    ConsoleUI(std::istream& in, std::ostream& out, StatsRepository& stats);

    int run();
    void onEvent(const GameEvent& event) override;

private:
    void newGame();
    void loadGame();
    void playLoop(GameEngine& game);
    void spectate(GameEngine& game);
    void finishGame(const GameEngine& game);
    void trySave(const GameEngine& game, const std::string& file);

    void printBanner() const;
    void printStatus(const GameEngine& game) const;
    void printRoom(const GameEngine& game) const;
    void printMap(const GameEngine& game) const;
    void printPlayers(const GameEngine& game) const;
    void printHelp(const GameEngine& game) const;
    void printLog(const GameEngine& game) const;
    void printRules() const;
    void printStats() const;

    bool readLine(std::string& line);
    int askInt(const std::string& prompt, int lo, int hi, int fallback);
    bool askYesNo(const std::string& prompt, bool fallback);

    std::istream& in_;
    std::ostream& out_;
    StatsRepository& stats_;
};

}
