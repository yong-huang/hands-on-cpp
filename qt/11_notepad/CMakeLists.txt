cmake_minimum_required(VERSION 3.21)
project(notepad_pro LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Test)

add_executable(notepad_demo main.cpp notepad.h find_dialog.h recent_files.h)
target_link_libraries(notepad_demo PRIVATE Qt6::Widgets Qt6::Test)

add_executable(test_notepad test_notepad.cpp notepad.h find_dialog.h recent_files.h)
target_link_libraries(test_notepad PRIVATE Qt6::Widgets Qt6::Test)

enable_testing()
add_test(NAME notepad COMMAND test_notepad)
