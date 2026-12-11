// Файлы: атомарное сохранение через TempFileGuard (RAII) и статистика побед.

#include "logic/Persistence.h"

#include <fstream>
#include <numeric>
#include <system_error>
#include <utility>

#include "core/Errors.h"
#include "logic/GameEngine.h"

namespace maski {
namespace {

class TempFileGuard final {
public:
    explicit TempFileGuard(std::filesystem::path path) : path_(std::move(path)) {}
    ~TempFileGuard() {
        if (active_) {
            std::error_code ignored;
            std::filesystem::remove(path_, ignored);
        }
    }
    TempFileGuard(const TempFileGuard&) = delete;
    TempFileGuard& operator=(const TempFileGuard&) = delete;
    TempFileGuard(TempFileGuard&&) = delete;
    TempFileGuard& operator=(TempFileGuard&&) = delete;

    const std::filesystem::path& path() const noexcept { return path_; }
    void release() noexcept { active_ = false; }

private:
    std::filesystem::path path_;
    bool active_ = true;
};

void atomicWrite(const std::filesystem::path& target, const auto& writer) {
    TempFileGuard temp(std::filesystem::path(target).concat(".tmp"));
    {
        std::ofstream out(temp.path(), std::ios::trunc);
        if (!out) {
            throw PersistenceError("Не удалось открыть файл для записи: " + target.string());
        }
        writer(out);
        out.flush();
        if (!out) {
            throw PersistenceError("Ошибка записи в файл: " + target.string());
        }
    }
    std::error_code ec;
    std::filesystem::rename(temp.path(), target, ec);
    if (ec) {
        throw PersistenceError("Не удалось сохранить файл " + target.string() + ": " + ec.message());
    }
    temp.release();
}

}

void SaveManager::saveToFile(const GameEngine& game, const std::filesystem::path& path) {
    if (game.finished()) {
        throw PersistenceError("Раунд уже закончен — сохранять нечего");
    }
    atomicWrite(path, [&game](std::ostream& out) { game.save(out); });
}

std::unique_ptr<GameEngine> SaveManager::loadFromFile(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in) {
        throw PersistenceError("Не удалось открыть файл: " + path.string());
    }
    auto game = GameEngine::load(in);
    if (game->finished()) {
        throw PersistenceError("В этом сохранении раунд уже закончен");
    }
    return game;
}

StatsRepository::StatsRepository(std::filesystem::path file) : file_(std::move(file)) {}

void StatsRepository::load() {
    byRole_.clear();
    std::ifstream in(file_);
    if (!in) {
        return;
    }
    std::map<std::string, RoleStats> loaded;
    std::string key;
    RoleStats stats;
    while (in >> key >> stats.wins >> stats.losses) {
        if (!roleFromKey(key) || stats.wins < 0 || stats.losses < 0) {
            throw PersistenceError("Файл статистики повреждён: " + file_.string());
        }
        loaded[key] = stats;
    }
    if (!in.eof()) {
        throw PersistenceError("Файл статистики повреждён: " + file_.string());
    }
    byRole_ = std::move(loaded);
}

void StatsRepository::save() const {
    atomicWrite(file_, [this](std::ostream& out) {
        for (const auto& [key, stats] : byRole_) {
            out << key << ' ' << stats.wins << ' ' << stats.losses << '\n';
        }
    });
}

void StatsRepository::record(RoleKind role, bool won) {
    RoleStats& stats = byRole_[roleKey(role)];
    (won ? stats.wins : stats.losses) += 1;
}

RoleStats StatsRepository::total() const {
    return std::accumulate(byRole_.begin(), byRole_.end(), RoleStats{},
                           [](RoleStats acc, const auto& entry) {
                               acc.wins += entry.second.wins;
                               acc.losses += entry.second.losses;
                               return acc;
                           });
}

}
