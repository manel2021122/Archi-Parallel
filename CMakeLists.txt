cmake_minimum_required(VERSION 3.14)
project(multidl VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Sources du projet
set(SOURCES
    main.cpp
    Segment.cpp
    StateManager.cpp
    DownloadManager.cpp
)

add_executable(multidl ${SOURCES})

# Lier la bibliothèque pthread sur Linux/macOS
find_package(Threads REQUIRED)
target_link_libraries(multidl Threads::Threads)

# Options de compilation recommandées
target_compile_options(multidl PRIVATE -Wall -Wextra -O2)
