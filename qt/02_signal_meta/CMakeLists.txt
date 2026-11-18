cmake_minimum_required(VERSION 3.21)
project(signal_meta LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)  # temperature.h 里的 Q_OBJECT 由 moc 生成元信息（mocs_compilation.cpp）

find_package(Qt6 REQUIRED COMPONENTS Widgets Test)

add_executable(signal_meta_demo main.cpp temperature.h)
target_link_libraries(signal_meta_demo PRIVATE Qt6::Widgets)

add_executable(test_temperature test_temperature.cpp temperature.h)
target_link_libraries(test_temperature PRIVATE Qt6::Widgets Qt6::Test)

enable_testing()
add_test(NAME temperature COMMAND test_temperature)
