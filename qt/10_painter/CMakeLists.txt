cmake_minimum_required(VERSION 3.21)
project(painter LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Test)

add_executable(painter_demo main.cpp canvas.h)
target_link_libraries(painter_demo PRIVATE Qt6::Widgets Qt6::Test)

add_executable(test_canvas test_canvas.cpp canvas.h)
target_link_libraries(test_canvas PRIVATE Qt6::Widgets Qt6::Test)

enable_testing()
add_test(NAME canvas COMMAND test_canvas)
