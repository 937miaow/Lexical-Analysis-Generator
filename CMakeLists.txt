cmake_minimum_required(VERSION 3.21)

project(Task1 VERSION 1.0 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

set(TASK1_SOURCES
    src/main.cpp
    src/mainwindow.cpp
    src/core/regex_pipeline.cpp
)

set(TASK1_HEADERS
    include/mainwindow.h
    include/core/regex_pipeline.h
)

set(TASK1_UI
    src/mainwindow.ui
)

qt_add_executable(Task1
    MANUAL_FINALIZATION
    ${TASK1_SOURCES}
    ${TASK1_HEADERS}
    ${TASK1_UI}
)

target_include_directories(Task1 PRIVATE include)

target_link_libraries(Task1 PRIVATE Qt6::Widgets)

set_target_properties(Task1 PROPERTIES
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
    AUTOMOC TRUE
    AUTOUIC TRUE
    AUTORCC TRUE
)

include(GNUInstallDirs)
install(TARGETS Task1
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

qt_finalize_executable(Task1)
