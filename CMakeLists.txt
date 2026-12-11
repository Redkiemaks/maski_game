cmake_minimum_required(VERSION 3.16)
project(Maski LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Вся логика — в библиотеке; игра и тесты линкуются с ней.
add_library(maski_lib
    src/core/Types.cpp
    src/core/Mansion.cpp
    src/core/Player.cpp
    src/core/Roles.cpp
    src/logic/RoleAssigner.cpp
    src/logic/Bots.cpp
    src/logic/GameEngine.cpp
    src/logic/Persistence.cpp
    src/ui/CommandParser.cpp
    src/ui/ConsoleUI.cpp
)
target_include_directories(maski_lib PUBLIC src)

add_executable(maski src/main.cpp)
target_link_libraries(maski PRIVATE maski_lib)

enable_testing()
add_executable(maski_tests tests/tests.cpp)
target_link_libraries(maski_tests PRIVATE maski_lib)
add_test(NAME maski_tests COMMAND maski_tests)
