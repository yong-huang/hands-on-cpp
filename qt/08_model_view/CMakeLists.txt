cmake_minimum_required(VERSION 3.21)
project(model_view LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Test)

add_executable(mv_demo main.cpp task_model.h)
target_link_libraries(mv_demo PRIVATE Qt6::Widgets)

add_executable(test_model test_model.cpp task_model.h)
target_link_libraries(test_model PRIVATE Qt6::Widgets Qt6::Test)

enable_testing()
add_test(NAME model COMMAND test_model)
