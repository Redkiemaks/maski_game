// Консоль: меню, игровой цикл, вывод событий и состояния игры.

#include "ui/ConsoleUI.h"

#include <algorithm>
#include <charconv>
#include <iomanip>
#include <istream>
#include <ostream>

#include "core/Algorithms.h"
#include "core/Errors.h"
#include "logic/GameEngine.h"
#include "logic/Persistence.h"
#include "ui/CommandParser.h"

namespace maski {
namespace {

const char* const kDefaultSave = "maski_save.txt";

std::string trim(const std::string& s) {
    const auto begin = s.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return {};
    const auto end = s.find_last_not_of(" \t\r\n");
    return s.substr(begin, end - begin + 1);
}

std::string padRight(const std::string& text, std::size_t width) {
    const auto symbols = static_cast<std::size_t>(std::count_if(
        text.begin(), text.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
    return symbols >= width ? text : text + std::string(width - symbols, ' ');
}

std::string stateText(const Player& p) {
    switch (p.state()) {
        case LifeState::Alive: return "жив(а)";
        case LifeState::Dead: return p.role().kind() == RoleKind::Ghost ? "погиб(ла), бродит призраком" : "погиб(ла)";
        case LifeState::Removed: return "изгнан(а)";
    }
    return "?";
}

std::string abilityHelp(ActionType type) {
    switch (type) {
        case ActionType::Melee: return "kill <№>    — напасть на игрока в своей комнате";
        case ActionType::Throw: return "throw <№>   — бросить нож в игрока из соседней комнаты (60%)";
        case ActionType::Shoot: return "shoot <№>   — выстрелить в игрока в своей комнате";
        case ActionType::Shield: return "shield <№>  — поставить щит (можно на себя)";
        case ActionType::Reveal: return "reveal <№>  — тайно узнать роль игрока в своей комнате";
        case ActionType::Signal: return "signal      — мигнуть светом там, где прячется убийца";
        default: return {};
    }
}

}

ConsoleUI::ConsoleUI(std::istream& in, std::ostream& out, StatsRepository& stats)
    : in_(in), out_(out), stats_(stats) {}

int ConsoleUI::run() {
    printBanner();
    while (true) {
        out_ << "\n=========== ГЛАВНОЕ МЕНЮ ===========\n"
             << "  1) Новая игра\n  2) Загрузить игру\n  3) Статистика\n  4) Правила и роли\n  0) Выход\n> ";
        std::string line;
        if (!readLine(line)) {
            out_ << "\nДо встречи в особняке!\n";
            return 0;
        }
        line = trim(line);
        try {
            if (line == "1") newGame();
            else if (line == "2") loadGame();
            else if (line == "3") printStats();
            else if (line == "4") printRules();
            else if (line == "0") {
                out_ << "До встречи в особняке!\n";
                return 0;
            } else {
                out_ << "Введите число от 0 до 4.\n";
            }
        } catch (const GameError& e) {
            out_ << "Ошибка: " << e.what() << '\n';
        }
    }
}

void ConsoleUI::onEvent(const GameEvent& event) {
    if (event.visibleTo(GameEngine::kHumanId)) {
        out_ << "  * " << event.text << '\n';
    }
}

void ConsoleUI::newGame() {
    GameConfig config;
    out_ << "Ваше имя (Enter — «" << config.humanName << "»): ";
    std::string name;
    if (!readLine(name)) throw GameError("ввод закрыт");
    name = trim(name);
    if (!name.empty()) config.humanName = name.substr(0, 40);

    config.playerCount = askInt("Сколько игроков в раунде (4-12)?", GameConfig::kMinPlayers, GameConfig::kMaxPlayers, 8);
    config.difficulty = askInt("Сложность ботов: 1 — лёгкая (случайные действия), 2 — нормальная", 1, 2, 2) == 1
                            ? Difficulty::Easy
                            : Difficulty::Normal;
    const int roleChoice = askInt(
        "Роль: 0 — случайная, 1 — Невиновный, 2 — Убийца, 3 — Шериф, 4 — Доктор, 5 — Детектив, 6 — Маньяк", 0, 6, 0);
    if (roleChoice > 0) {
        static constexpr RoleKind kChoices[] = {RoleKind::Innocent, RoleKind::Murderer, RoleKind::Sheriff,
                                                RoleKind::Doctor,   RoleKind::Detective, RoleKind::Maniac};
        config.forcedHumanRole = kChoices[roleChoice - 1];
    } else if (askYesNo("Включить буст редкой роли (шанс на Детектива/Маньяка x3)?", false)) {
        config.rareRoleWeight = 3.0;
    }

    auto game = std::make_unique<GameEngine>(std::move(config), Mansion::createDefault());
    game->setListener(this);
    out_ << '\n';
    game->start();
    playLoop(*game);
}

void ConsoleUI::loadGame() {
    out_ << "Файл сохранения (Enter — " << kDefaultSave << "): ";
    std::string file;
    if (!readLine(file)) throw GameError("ввод закрыт");
    file = trim(file);
    if (file.empty()) file = kDefaultSave;
    auto game = SaveManager::loadFromFile(file);
    game->setListener(this);
    out_ << "Игра загружена. Последние события:\n";
    const auto& history = game->history();
    const std::size_t from = history.size() > 5 ? history.size() - 5 : 0;
    for (std::size_t i = from; i < history.size(); ++i) out_ << "  " << history[i] << '\n';
    playLoop(*game);
}

void ConsoleUI::playLoop(GameEngine& game) {
    const CommandParser parser(game.mansion());
    printRoom(game);
    while (!game.finished()) {
        if (!game.humanCanAct()) {
            spectate(game);
            break;
        }
        printStatus(game);
        out_ << "> ";
        std::string line;
        if (!readLine(line)) {
            out_ << "\nВвод закрыт — выходим в меню.\n";
            return;
        }
        if (trim(line).empty()) continue;

        Command cmd;
        try {
            cmd = parser.parse(line);
        } catch (const ParseError& e) {
            out_ << "Не понял: " << e.what() << '\n';
            continue;
        }

        switch (cmd.kind) {
            case CommandKind::Help: printHelp(game); break;
            case CommandKind::Look: printRoom(game); break;
            case CommandKind::Map: printMap(game); break;
            case CommandKind::Players: printPlayers(game); break;
            case CommandKind::Log: printLog(game); break;
            case CommandKind::Rules: printRules(); break;
            case CommandKind::Save: trySave(game, cmd.argument.empty() ? kDefaultSave : cmd.argument); break;
            case CommandKind::Quit:
                if (askYesNo("Сохранить игру перед выходом?", true)) trySave(game, kDefaultSave);
                return;
            case CommandKind::GameAction:
                try {
                    game.playTurn(cmd.action);
                    if (!game.finished() && game.humanCanAct()) printRoom(game);
                } catch (const InvalidAction& e) {
                    out_ << "Нельзя: " << e.what() << '\n';
                }
                break;
        }
    }
    finishGame(game);
}

void ConsoleUI::spectate(GameEngine& game) {
    out_ << "\nВы выбыли. Раунд продолжается без вас.\n";
    bool fast = false;
    while (!game.finished()) {
        if (!fast) {
            out_ << "[Enter — следующий ход, skip — досмотреть до конца] ";
            std::string line;
            if (!readLine(line) || trim(line) == "skip") fast = true;
        }
        out_ << "--- ход " << game.turn() << " ---\n";
        game.playTurnAsSpectator();
    }
}

void ConsoleUI::finishGame(const GameEngine& game) {
    const Outcome outcome = game.outcome();
    const Team winner = outcome == Outcome::KillersWin ? Team::Killers : Team::Innocents;
    const Player& me = game.human();
    const bool won = teamOf(me.originalRole()) == winner;

    out_ << "\n=========== РАУНД ОКОНЧЕН ===========\n"
         << "Победили: " << teamName(winner) << ". " << (won ? "Вы победили!" : "Вы проиграли.") << "\n\nРоли:\n";
    for (const Player* p : game.allPlayers()) {
        out_ << "  #" << p->id() << ' ' << padRight(p->name(), 12) << " — "
             << roleName(p->originalRole()) << ", " << stateText(*p) << '\n';
    }
    stats_.record(me.originalRole(), won);
    try {
        stats_.save();
    } catch (const PersistenceError& e) {
        out_ << "Внимание: статистику сохранить не удалось (" << e.what() << ")\n";
    }
}

void ConsoleUI::trySave(const GameEngine& game, const std::string& file) {
    try {
        SaveManager::saveToFile(game, file);
        out_ << "Игра сохранена в файл " << file << '\n';
    } catch (const PersistenceError& e) {
        out_ << "Не удалось сохранить: " << e.what() << '\n';
    }
}

void ConsoleUI::printBanner() const {
    out_ << "  __  __    _    ____  _  _____\n"
            " |  \\/  |  / \\  / ___|| |/ /_ _|\n"
            " | |\\/| | / _ \\ \\___ \\| ' / | |\n"
            " | |  | |/ ___ \\ ___) | . \\ | |\n"
            " |_|  |_/_/   \\_\\____/|_|\\_\\___|\n"
            "     Murder Mystery: Особняк\n";
}

void ConsoleUI::printStatus(const GameEngine& game) const {
    const Player& me = game.human();
    out_ << "\n-- Ход " << game.turn() << '/' << game.maxTurns() << " | " << me.name() << " | " << me.role().name();
    if (const auto status = me.role().status(); !status.empty()) out_ << " (" << status << ')';
    if (me.isShielded()) out_ << " | под щитом";
    out_ << " | " << game.mansion().room(me.room()).name;
    if (!game.attacksAllowed()) out_ << " | льготный период";
    out_ << " --\n";
}

void ConsoleUI::printRoom(const GameEngine& game) const {
    const Player& me = game.human();
    const Room& room = game.mansion().room(me.room());
    out_ << "\nВы в комнате: " << room.name << '\n';

    const auto others = collectIf(game.alivePlayersIn(room.id), [&me](const Player* p) { return p->id() != me.id(); });
    out_ << "Здесь: "
         << (others.empty() ? "никого"
                            : joinMapped(others, ", ", [&me](const Player* p) {
                                  return "#" + std::to_string(p->id()) + " " + p->name() +
                                         (me.knowsHostile(p->id()) ? " [ОПАСЕН]" : "");
                              }))
         << '\n';

    if (me.role().canFly()) {
        out_ << "Вы призрак: можно лететь в любую комнату (go <комната>), список — map\n";
    } else {
        out_ << "Выходы: " << joinMapped(room.exits, ", ", [&game](const std::string& id) {
            return std::to_string(game.mansion().numberOf(id)) + ") " + game.mansion().room(id).name + " [" + id + "]";
        }) << '\n';
    }
    if (!room.secretHint.empty()) {
        out_ << "Вы замечаете: " << room.secretHint << " (команда secret)\n";
    }
}

void ConsoleUI::printMap(const GameEngine& game) const {
    const auto& mansion = game.mansion();
    out_ << "\nКарта особняка:\n";
    for (const Room& room : mansion.rooms()) {
        const bool here = room.id == game.human().room();
        out_ << (here ? " >" : "  ") << std::setw(2) << mansion.numberOf(room.id) << ") " << room.name << " [" << room.id
             << "] -> "
             << (room.exits.empty() ? "(обычного входа нет)"
                                    : joinMapped(room.exits, ", ",
                                                 [&mansion](const std::string& id) { return mansion.room(id).name; }))
             << (here ? "   <- вы здесь" : "") << '\n';
    }
}

void ConsoleUI::printPlayers(const GameEngine& game) const {
    const Player& me = game.human();
    out_ << "\nИгроки:\n";
    for (const Player* p : game.allPlayers()) {
        out_ << "  #" << p->id() << ' ' << padRight(p->name(), 12) << " — " << stateText(*p);
        if (p->id() == me.id()) {
            out_ << " (это вы)";
        } else {
            if (me.role().team() == Team::Killers && p->role().team() == Team::Killers) {
                out_ << " [союзник: " << p->role().name() << ']';
            }
            if (me.knowsHostile(p->id())) out_ << " [ОПАСЕН]";
            if (p->isAlive()) {
                if (const auto seen = me.lastSeenRoom(p->id())) {
                    out_ << ", видели: " << game.mansion().room(*seen).name;
                }
            }
        }
        out_ << '\n';
    }
}

void ConsoleUI::printHelp(const GameEngine& game) const {
    const Role& role = game.human().role();
    out_ << "\nКоманды (номера игроков — в списке players, номера комнат — в map):\n"
         << "  go <комната>  — перейти (go kitchen или go 3)\n"
         << "  secret        — пройти тайным ходом, если он здесь есть\n"
         << "  wait          — пропустить ход\n";
    for (ActionType ability : role.abilities()) {
        out_ << "  " << abilityHelp(ability) << '\n';
    }
    out_ << "  look, map, players, log, rules — осмотреться / карта / игроки / журнал / правила\n"
         << "  save [файл]   — сохранить игру,  quit — выйти в меню\n";
}

void ConsoleUI::printLog(const GameEngine& game) const {
    const auto& history = game.history();
    out_ << "\nЖурнал (последние события):\n";
    if (history.empty()) out_ << "  пока пусто\n";
    const std::size_t from = history.size() > 20 ? history.size() - 20 : 0;
    for (std::size_t i = from; i < history.size(); ++i) out_ << "  " << history[i] << '\n';
}

void ConsoleUI::printRules() const {
    out_ << "\nПРАВИЛА. Раунд идёт ограниченное число ходов. Каждый ход вы делаете одно действие,\n"
            "затем ходят боты. Невиновные побеждают, если все убийцы обезврежены или время вышло.\n"
            "Убийцы побеждают, если невиновных не осталось. Видно только то, что происходит в вашей комнате.\n"
            "Первые ходы — льготный период: нападать нельзя.\n\nРОЛИ:\n";
    for (RoleKind kind : {RoleKind::Innocent, RoleKind::Murderer, RoleKind::Sheriff, RoleKind::Doctor,
                          RoleKind::Detective, RoleKind::Maniac, RoleKind::Ghost}) {
        out_ << "  " << roleName(kind) << " (" << teamName(teamOf(kind)) << "): " << makeRole(kind)->description() << '\n';
    }
}

void ConsoleUI::printStats() const {
    const RoleStats total = stats_.total();
    out_ << "\nСтатистика: игр " << total.games() << ", побед " << total.wins << ", поражений " << total.losses << '\n';
    for (const auto& [key, stats] : stats_.byRole()) {
        const auto kind = roleFromKey(key);
        const int percent = stats.games() > 0 ? stats.wins * 100 / stats.games() : 0;
        out_ << "  " << padRight(kind ? roleName(*kind) : key, 12) << " побед "
             << stats.wins << ", поражений " << stats.losses << " (" << percent << "%)\n";
    }
}

bool ConsoleUI::readLine(std::string& line) { return static_cast<bool>(std::getline(in_, line)); }

int ConsoleUI::askInt(const std::string& prompt, int lo, int hi, int fallback) {
    while (true) {
        out_ << prompt << " [" << fallback << "]: ";
        std::string line;
        if (!readLine(line)) throw GameError("ввод закрыт");
        line = trim(line);
        if (line.empty()) return fallback;
        int value = 0;
        const auto [ptr, ec] = std::from_chars(line.data(), line.data() + line.size(), value);
        if (ec == std::errc{} && ptr == line.data() + line.size() && value >= lo && value <= hi) {
            return value;
        }
        out_ << "Нужно целое число от " << lo << " до " << hi << ".\n";
    }
}

bool ConsoleUI::askYesNo(const std::string& prompt, bool fallback) {
    while (true) {
        out_ << prompt << (fallback ? " [Y/n]: " : " [y/N]: ");
        std::string line;
        if (!readLine(line)) return fallback;
        line = trim(line);
        if (line.empty()) return fallback;
        if (line == "y" || line == "Y" || line == "д" || line == "да") return true;
        if (line == "n" || line == "N" || line == "н" || line == "нет") return false;
        out_ << "Ответьте y или n.\n";
    }
}

}
