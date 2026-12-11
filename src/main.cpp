// Точка входа: загружает статистику и запускает консольное меню.

#include <exception>
#include <iostream>

#include "core/Errors.h"
#include "logic/Persistence.h"
#include "ui/ConsoleUI.h"

#ifdef _WIN32
#include <windows.h>
#endif

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    try {
        maski::StatsRepository stats("maski_stats.txt");
        try {
            stats.load();
        } catch (const maski::PersistenceError& e) {
            std::cout << "Внимание: " << e.what() << ". Статистика начнётся заново.\n";
        }
        maski::ConsoleUI ui(std::cin, std::cout, stats);
        return ui.run();
    } catch (const std::exception& e) {
        std::cerr << "Критическая ошибка: " << e.what() << '\n';
        return 1;
    }
}
