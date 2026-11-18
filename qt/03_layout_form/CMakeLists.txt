cmake_minimum_required(VERSION 3.21)
project(layout_form LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Test)

add_executable(form_demo main.cpp form_window.h)
target_link_libraries(form_demo PRIVATE Qt6::Widgets)

add_executable(test_form test_form.cpp form_window.h)
target_link_libraries(test_form PRIVATE Qt6::Widgets Qt6::Test)

enable_testing()
add_test(NAME form COMMAND test_form)
