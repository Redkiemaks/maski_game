// Простые автотесты без сторонних библиотек. Запуск: ./maski_tests

#include <algorithm>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "core/Algorithms.h"
#include "core/Errors.h"
#include "core/RingBuffer.h"
#include "core/WeightedLottery.h"
#include "logic/GameEngine.h"
#include "logic/RoleAssigner.h"
#include "ui/CommandParser.h"

using namespace maski;

namespace {

int failures = 0;

#define CHECK(cond)                                                                   \
    do {                                                                              \
        if (!(cond)) {                                                                \
            ++failures;                                                               \
            std::cerr << "FAIL " << __FILE__ << ':' << __LINE__ << ": " #cond << '\n'; \
        }                                                                             \
    } while (false)

template <typename Ex, typename Func>
bool throws(Func&& func) {
    try {
        func();
    } catch (const Ex&) {
        return true;
    } catch (...) {
        return false;
    }
    return false;
}

struct TestPlayer {
    std::string role;
    std::string room;
    std::string state = "";
};

std::unique_ptr<GameEngine> makeScenario(const std::vector<TestPlayer>& players, int turn = 5, double ghost = 0.0) {
    std::ostringstream s;
    s << "MASKI_SAVE 1\nconfig " << players.size() << " 30 2 1 " << ghost << " 42\n"
      << "turn " << turn << "\noutcome 0\nsignal -\nrng -\nplayers " << players.size() << '\n';
    for (std::size_t i = 0; i < players.size(); ++i) {
        s << "player " << i << ' ' << (i == 0 ? 1 : 0) << " 0 " << players[i].room << " 0 " << players[i].role << ' '
          << players[i].role << "\nP" << i << "\nstate " << players[i].state << "\nknown 0\nseen 0\n";
    }
    s << "history 0\n";
    std::istringstream in(s.str());
    return GameEngine::load(in);
}

void testRingBuffer() {
    RingBuffer<std::string> buf(3);
    for (std::string s : {"a", "b", "c", "d"}) buf.push(std::move(s));
    CHECK(buf.size() == 3);
    CHECK(buf[0] == "b" && buf[2] == "d");

    RingBuffer<std::string> copy(buf);
    copy.push(std::string("e"));
    CHECK(buf[0] == "b" && copy[0] == "c");

    RingBuffer<std::string> moved(std::move(copy));
    CHECK(moved.size() == 3 && copy.size() == 0);
    CHECK(throws<std::logic_error>([&] { copy.push(std::string("x")); }));

    RingBuffer<std::string> assigned(1);
    assigned = buf;
    CHECK(assigned.capacity() == 3 && assigned[1] == "c");
    assigned = std::move(moved);
    CHECK(assigned[2] == "e");
    CHECK(throws<std::out_of_range>([&] { (void)assigned.at(5); }));
    CHECK(throws<std::invalid_argument>([] { RingBuffer<int> bad(0); }));
}

void testLotteryAndAlgorithms() {
    Rng rng(1);
    WeightedLottery<int> lottery;
    for (int i = 0; i < 5; ++i) lottery.add(i, 1.0 + i);
    std::vector<int> drawn;
    while (!lottery.empty()) drawn.push_back(lottery.extract(rng));
    std::sort(drawn.begin(), drawn.end());
    CHECK((drawn == std::vector<int>{0, 1, 2, 3, 4}));
    CHECK(throws<std::invalid_argument>([&] { lottery.add(1, 0.0); }));

    const std::vector<int> nums{1, 2, 3, 4, 5, 6};
    const auto even = collectIf(nums, [](int x) { return x % 2 == 0; });
    CHECK((even == std::vector<int>{2, 4, 6}));
    CHECK(joinMapped(even, "-", [](int x) { return std::to_string(x * 10); }) == "20-40-60");
    CHECK(throws<std::invalid_argument>([&] { pickRandom(std::vector<int>{}, rng); }));
}

void testRoleAssigner() {
    Rng rng(7);
    for (int n = 4; n <= 12; ++n) {
        const auto roles = RoleAssigner{}.assign(n, rng, std::nullopt, 1.0);
        const auto murderers = std::count(roles.begin(), roles.end(), RoleKind::Murderer);
        CHECK(static_cast<int>(roles.size()) == n);
        CHECK(murderers == (n >= 10 ? 2 : 1));
        CHECK(std::count(roles.begin(), roles.end(), RoleKind::Sheriff) == 1);
    }
    const auto forced = RoleAssigner{}.assign(6, rng, RoleKind::Detective, 1.0);
    CHECK(forced[0] == RoleKind::Detective);
    CHECK(std::count(forced.begin(), forced.end(), RoleKind::Detective) == 1);
}

void testMansionAndParser() {
    const Mansion m = Mansion::createDefault();
    CHECK(m.adjacent("hall", "kitchen"));
    CHECK(!m.adjacent("hall", "attic"));
    CHECK(m.nextStepTowards("bedroom", "garage") == std::optional<std::string>("corridor"));
    CHECK(!m.nextStepTowards("hall", "attic").has_value());
    CHECK(m.resolveRoom("KITCHEN") == std::optional<std::string>("kitchen"));
    CHECK(m.resolveRoom("1") == std::optional<std::string>("hall"));

    const CommandParser parser(m);
    CHECK(parser.parse("go 3").action.room == "kitchen");
    CHECK(parser.parse("shoot #4").action.target == 4);
    CHECK(parser.parse("save my.txt").argument == "my.txt");
    CHECK(throws<ParseError>([&] { parser.parse("shoot abc"); }));
    CHECK(throws<ParseError>([&] { parser.parse("go nowhere"); }));
    CHECK(throws<ParseError>([&] { parser.parse("dance"); }));
    CHECK(throws<ParseError>([&] { parser.parse("   "); }));
}

void testRules() {
    {
        auto g = makeScenario({{"sheriff", "hall", "3"}, {"innocent", "hall"}, {"murderer", "garden"}, {"innocent", "attic"}});
        g->playTurn(Action::ability(ActionType::Shoot, 1));
        CHECK(!g->playerById(1).isAlive());
        CHECK(!g->human().isAlive());
    }
    {
        auto g = makeScenario({{"sheriff", "hall", "3"}, {"murderer", "hall"}, {"innocent", "attic"}, {"innocent", "attic"}});
        g->playTurn(Action::ability(ActionType::Shoot, 1));
        CHECK(g->outcome() == Outcome::InnocentsWin);
    }
    {
        auto g = makeScenario({{"murderer", "hall"}, {"innocent", "hall"}, {"sheriff", "attic", "3"}, {"innocent", "attic"}}, 1);
        CHECK(throws<InvalidAction>([&] { g->playTurn(Action::ability(ActionType::Melee, 1)); }));
        CHECK(g->playerById(1).isAlive() && g->turn() == 1);
    }
    {
        auto g = makeScenario({{"innocent", "hall"}, {"murderer", "attic"}, {"sheriff", "attic", "3"}, {"innocent", "attic"}});
        CHECK(throws<InvalidAction>([&] { g->playTurn(Action::moveTo("garage")); }));
        CHECK(g->turn() == 5);
        CHECK(throws<InvalidAction>([&] { g->playTurn(Action::secret()); }));
    }
}

void testShieldAndManiac() {
    {
        auto g = makeScenario({{"innocent", "attic"}, {"murderer", "attic"}, {"sheriff", "garden", "3"}, {"innocent", "bedroom"}});
        const_cast<Player&>(g->human()).setShielded(true);
        CHECK(g->attack(const_cast<Player&>(g->playerById(1)), const_cast<Player&>(g->human()), "нож") == false);
        CHECK(g->human().isAlive() && !g->human().isShielded());
        CHECK(g->human().knowsHostile(1));
    }
    {
        auto g = makeScenario({{"maniac", "attic"}, {"sheriff", "attic", "3"}, {"murderer", "garden"}, {"innocent", "bedroom"}});
        g->playTurn(Action::ability(ActionType::Melee, 1));
        CHECK(g->outcome() == Outcome::KillersWin);
    }
    {
        auto g = makeScenario({{"maniac", "attic"}, {"murderer", "attic"}, {"sheriff", "garden", "3"}, {"innocent", "bedroom"}});
        g->playTurn(Action::ability(ActionType::Melee, 1));
        CHECK(g->human().state() == LifeState::Removed);
        CHECK(g->outcome() == Outcome::InnocentsWin);
    }
}

void testSaveLoadRoundTrip() {
    GameConfig cfg;
    cfg.seed = 123;
    cfg.playerCount = 8;
    auto game = std::make_unique<GameEngine>(cfg, Mansion::createDefault());
    game->start();
    for (int i = 0; i < 4 && !game->finished(); ++i) game->playTurn(Action::wait());

    std::stringstream first;
    game->save(first);
    auto restored = GameEngine::load(first);
    std::stringstream second;
    restored->save(second);
    CHECK(first.str() == second.str());

    std::istringstream garbage("MASKI_SAVE 1\nconfig 99 1 1 1 1 1\n");
    CHECK(throws<PersistenceError>([&] { GameEngine::load(garbage); }));
    std::istringstream wrong("hello world");
    CHECK(throws<PersistenceError>([&] { GameEngine::load(wrong); }));
}

void testFullGamesDoNotCrash() {
    for (unsigned seed = 1; seed <= 300; ++seed) {
        GameConfig cfg;
        cfg.seed = seed;
        cfg.playerCount = 4 + static_cast<int>(seed % 9);
        cfg.difficulty = seed % 2 ? Difficulty::Easy : Difficulty::Normal;
        GameEngine game(cfg, Mansion::createDefault());
        game.start();
        int guard = 0;
        while (!game.finished() && guard++ < 100) {
            if (game.humanCanAct()) game.playTurn(Action::wait());
            else game.playTurnAsSpectator();
        }
        CHECK(game.finished());
    }
}

}

int main() {
    testRingBuffer();
    testLotteryAndAlgorithms();
    testRoleAssigner();
    testMansionAndParser();
    testRules();
    testShieldAndManiac();
    testSaveLoadRoundTrip();
    testFullGamesDoNotCrash();
    if (failures == 0) {
        std::cout << "Все тесты пройдены\n";
        return 0;
    }
    std::cout << "Провалено проверок: " << failures << '\n';
    return 1;
}
