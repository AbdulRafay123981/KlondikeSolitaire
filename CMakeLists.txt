cmake_minimum_required(VERSION 3.20)

project(KlondikeSolitaire LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Main game
add_executable(KlondikeSolitaire
    src/main.cpp
    src/Deck.cpp
    src/GameBoard.cpp
)
target_include_directories(KlondikeSolitaire PRIVATE include)

# Testing
enable_testing()

add_executable(DeckTest
    tests/deck_test.cpp
    src/Deck.cpp
)
target_include_directories(DeckTest PRIVATE include)
add_test(NAME DeckFunctionalityTest COMMAND DeckTest)

add_executable(StackTest
    tests/stack_test.cpp
)
target_include_directories(StackTest PRIVATE include)
add_test(NAME StackFunctionalityTest COMMAND StackTest)

add_executable(QueueTest
    tests/queue_test.cpp
)
target_include_directories(QueueTest PRIVATE include)
add_test(NAME QueueFunctionalityTest COMMAND QueueTest)

add_executable(LinkedListTest
    tests/linked_list_test.cpp
)
target_include_directories(LinkedListTest PRIVATE include)
add_test(NAME LinkedListFunctionalityTest COMMAND LinkedListTest)

add_executable(hash_map_test
    tests/hash_map_test.cpp
)
target_include_directories(hash_map_test PRIVATE include)
add_test(NAME HashMapTest COMMAND hash_map_test)

add_executable(GameBoardTest
    tests/game_board_test.cpp
    src/GameBoard.cpp
    src/Deck.cpp
)
target_include_directories(GameBoardTest PRIVATE include)
add_test(NAME GameBoardTest COMMAND GameBoardTest)

add_executable(StockTest
    tests/stock_test.cpp
    src/GameBoard.cpp
    src/Deck.cpp
)
target_include_directories(StockTest PRIVATE include)
add_test(NAME StockFunctionalityTest COMMAND StockTest)

add_executable(TableauMoveTest
    tests/tableau_move_test.cpp
    src/GameBoard.cpp
    src/Deck.cpp
)
target_include_directories(TableauMoveTest PRIVATE include)
add_test(NAME TableauMovementTest COMMAND TableauMoveTest)

add_executable(FoundationMoveTest
    tests/foundation_move_test.cpp
    src/GameBoard.cpp
    src/Deck.cpp
)
target_include_directories(FoundationMoveTest PRIVATE include)
add_test(NAME FoundationMovementTest COMMAND FoundationMoveTest)

add_executable(WinConditionTest
    tests/win_condition_test.cpp
    src/GameBoard.cpp
    src/Deck.cpp
)
target_include_directories(WinConditionTest PRIVATE include)
add_test(NAME WinConditionTest COMMAND WinConditionTest)


add_executable(GameHistoryTest
    tests/game_history_test.cpp
    src/GameBoard.cpp
    src/Deck.cpp
)
target_include_directories(GameHistoryTest PRIVATE include)
add_test(NAME GameHistoryTest COMMAND GameHistoryTest)


add_executable(DrawModeTest
    tests/draw_mode_test.cpp
    src/GameBoard.cpp
    src/Deck.cpp
)
target_include_directories(DrawModeTest PRIVATE include)
add_test(NAME DrawModeTest COMMAND DrawModeTest)


add_executable(CardLocationTest
    tests/card_location_test.cpp
    src/GameBoard.cpp
    src/Deck.cpp
)
target_include_directories(CardLocationTest PRIVATE include)
add_test(NAME CardLocationConsistencyTest COMMAND CardLocationTest)


add_executable(BoardLayoutTest
    tests/board_layout_test.cpp
)
target_include_directories(BoardLayoutTest PRIVATE include)
add_test(NAME BoardLayoutTest COMMAND BoardLayoutTest)
