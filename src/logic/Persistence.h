#pragma once

// Работа с файлами: сохранение партии и статистика побед/поражений.
// Файлы открываются через std::ifstream/std::ofstream — они закрываются
// в деструкторе (RAII), даже если по пути вылетит исключение.

#include <filesystem>
#include <map>
#include <memory>
#include <string>

#include "core/Types.h"

namespace maski {

class GameEngine;

class SaveManager final {
public:
    static void saveToFile(const GameEngine& game, const std::filesystem::path& path);
    static std::unique_ptr<GameEngine> loadFromFile(const std::filesystem::path& path);
};

struct RoleStats {
    int wins = 0;
    int losses = 0;
    int games() const noexcept { return wins + losses; }
};

class StatsRepository final {
public:
    explicit StatsRepository(std::filesystem::path file);

    void load();
    void save() const;
    void record(RoleKind role, bool won);

    const std::map<std::string, RoleStats>& byRole() const noexcept { return byRole_; }
    RoleStats total() const;

private:
    std::filesystem::path file_;
    std::map<std::string, RoleStats> byRole_;
};

}
