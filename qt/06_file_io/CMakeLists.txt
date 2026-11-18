cmake_minimum_required(VERSION 3.21)
project(file_io LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Test)

add_executable(file_io_demo main.cpp file_io.h recent_files.h)
target_link_libraries(file_io_demo PRIVATE Qt6::Widgets)

add_executable(test_file_io test_file_io.cpp file_io.h recent_files.h)
target_link_libraries(test_file_io PRIVATE Qt6::Widgets Qt6::Test)

enable_testing()
add_test(NAME file_io COMMAND test_file_io)
