cmake_minimum_required(VERSION 3.21)
project(item_widgets LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Test)

add_executable(music_demo main.cpp music_library.h)
target_link_libraries(music_demo PRIVATE Qt6::Widgets)

add_executable(test_music test_music.cpp music_library.h)
target_link_libraries(test_music PRIVATE Qt6::Widgets Qt6::Test)

enable_testing()
add_test(NAME music COMMAND test_music)
