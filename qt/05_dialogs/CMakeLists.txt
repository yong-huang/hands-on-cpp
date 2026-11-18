cmake_minimum_required(VERSION 3.21)
project(dialogs LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Test)

add_executable(dialogs_demo main.cpp find_dialog.h main_window.h)
target_link_libraries(dialogs_demo PRIVATE Qt6::Widgets)

add_executable(test_dialogs test_dialogs.cpp find_dialog.h main_window.h)
target_link_libraries(test_dialogs PRIVATE Qt6::Widgets Qt6::Test)

enable_testing()
add_test(NAME dialogs COMMAND test_dialogs)
