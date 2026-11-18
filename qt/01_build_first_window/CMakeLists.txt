cmake_minimum_required(VERSION 3.21)
project(first_window LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# 本项目没有自定义 Q_OBJECT 类，AUTOMOC 实际无事可做；
# 保留声明是给后续实验（项目 2 起出现自定义 QObject 子类）铺基建。
set(CMAKE_AUTOMOC ON)

# keg-only 的 brew Qt 不在编译器默认搜索路径里，
# 配置时必须给 -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"（见 build_first_window.sh apply）。
find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(first_window main.cpp)
# 这一行是项目依赖的全部声明：include 路径、链接库、宏定义都随 target 传入。
# 把它换成只保留 include 路径的写法再构建 = logs/link_error.txt 里那类 undefined symbols 报错
# （./build_first_window.sh errors 会自动做这个实验）
target_link_libraries(first_window PRIVATE Qt6::Widgets)
