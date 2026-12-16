cmake_minimum_required(VERSION 3.20)
project(MegaManBattleNetwork3BlueRecomp VERSION 0.1.0 LANGUAGES C CXX)

set(GBARECOMP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/gbarecomp" CACHE PATH "GBA engine")
include("${GBARECOMP_ROOT}/cmake/GbaGame.cmake")

gbarecomp_add_game(${PROJECT_NAME}
    CONFIG game.toml
    SYMBOLS config/entries.tsv
    SOURCES src/blue.cpp src/field.cpp src/white.cpp
    WINDOW_TITLE "Mega Man Battle Network 3 Blue")
