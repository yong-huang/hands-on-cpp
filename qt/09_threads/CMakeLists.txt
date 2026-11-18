cmake_minimum_required(VERSION 3.21)
project(threads_batch LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# Concurrent 模块提供 QtConcurrent 与 QFuture；QFutureWatcher 在 QtCore
find_package(Qt6 REQUIRED COMPONENTS Widgets Concurrent Test)

add_executable(threads_demo main.cpp image_worker.h batch_window.h)
target_link_libraries(threads_demo PRIVATE Qt6::Widgets Qt6::Concurrent)

add_executable(test_threads test_threads.cpp image_worker.h batch_window.h)
target_link_libraries(test_threads PRIVATE Qt6::Widgets Qt6::Concurrent Qt6::Test)

enable_testing()
add_test(NAME threads COMMAND test_threads)
