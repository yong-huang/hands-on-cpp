cmake_minimum_required(VERSION 3.21)
project(events_rough LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Test)

add_executable(events_demo main.cpp editor_window.h)
target_link_libraries(events_demo PRIVATE Qt6::Widgets Qt6::Test)

add_executable(test_events test_events.cpp editor_window.h)
target_link_libraries(test_events PRIVATE Qt6::Widgets Qt6::Test)

enable_testing()
add_test(NAME events COMMAND test_events)
