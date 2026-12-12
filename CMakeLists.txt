cmake_minimum_required(VERSION 3.16)
project(QtNotes VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # lets clangd / VS Code understand the project

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(qtnotes
    src/main.cpp
    src/MainWindow.h
    src/MainWindow.cpp
    src/NoteView.h
    src/NoteView.cpp
    src/MarkdownHighlighter.h
    src/MarkdownHighlighter.cpp
    src/Vault.h
    src/Vault.cpp
    src/Navigator.h
    src/Navigator.cpp
    src/Icons.h
    src/Icons.cpp
    src/Settings.h
    src/Settings.cpp
    src/PreferencesDialog.h
    src/PreferencesDialog.cpp
)

target_link_libraries(qtnotes PRIVATE Qt6::Widgets)

# Windows: GUI app, no console window (ignored on Linux/macOS)
set_target_properties(qtnotes PROPERTIES WIN32_EXECUTABLE ON)

if(MSVC)
    target_compile_options(qtnotes PRIVATE /W4)
else()
    target_compile_options(qtnotes PRIVATE -Wall -Wextra)
endif()
