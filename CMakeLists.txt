cmake_minimum_required(VERSION 3.10)
project(The_Last_Train CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(include)

file(GLOB CORE_SOURCES "src/core/*.cpp")

# Console version (the graded program)
add_executable(last_train ${CORE_SOURCES})

# Graphical version: built only when SFML 3 is installed.
# It reuses every core file except main_core.cpp (it has its own main).
find_package(SFML 3 COMPONENTS Graphics Window System Audio QUIET)
if(SFML_FOUND)
    set(GUI_CORE_SOURCES ${CORE_SOURCES})
    list(FILTER GUI_CORE_SOURCES EXCLUDE REGEX ".*main_core\\.cpp$")
    file(GLOB GUI_SOURCES "src/gui/*.cpp")
    add_executable(last_train_gui ${GUI_CORE_SOURCES} ${GUI_SOURCES})
    target_include_directories(last_train_gui PRIVATE src/gui)
    target_link_libraries(last_train_gui PRIVATE SFML::Graphics SFML::Window SFML::System SFML::Audio)
endif()
