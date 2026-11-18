cmake_minimum_required(VERSION 3.21)
project(notepad_pro_bundle LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Test)

# MACOSX_BUNDLE：产出自含的 .app 目录结构（Contents/MacOS + Info.plist）
add_executable(NotepadPro MACOSX_BUNDLE
    main.cpp notepad.h find_dialog.h recent_files.h)
target_link_libraries(NotepadPro PRIVATE Qt6::Widgets Qt6::Test)

# 源码与 .app 同源复用实验 11（文件已复制进本目录，保持实验独立可编译）
set_target_properties(NotepadPro PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_BUNDLE_NAME "NotepadPro"
    MACOSX_BUNDLE_GUI_IDENTIFIER "io.hands-on-cpp.notepad"
)
