cmake_minimum_required(VERSION 3.21)

project(KlondikeGUI LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.12 REQUIRED COMPONENTS Widgets)

add_executable(KlondikeGUI
    main.cpp
    MainWindow.h
    MainWindow.cpp
    BoardLayout.h
    TerminalFrame.h
    TerminalFrame.cpp
    TerminalGeometry.h
    ../src/Deck.cpp
    ../src/GameBoard.cpp
)

# Terminal background artwork, compiled into the executable.
# Available at runtime as :/terminal/terminal_background.png
qt_add_resources(KlondikeGUI terminal_assets
    PREFIX "/terminal"
    BASE "resources"
    FILES resources/terminal_background.png
    OPTIONS -no-compress
)

target_include_directories(KlondikeGUI PRIVATE
    ../include
)

target_link_libraries(KlondikeGUI PRIVATE
    Qt6::Widgets
)
