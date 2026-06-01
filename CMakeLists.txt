cmake_minimum_required(VERSION 3.12)
project(creality-farm-viewer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt5 REQUIRED COMPONENTS Widgets Network)

add_executable(creality-farm-viewer
    main.cpp
    mainwindow.h mainwindow.cpp
    printercard.h printercard.cpp
    printerdetail.h printerdetail.cpp
    modelgallery.h modelgallery.cpp
    webcamwidget.h webcamwidget.cpp
)

target_link_libraries(creality-farm-viewer PRIVATE
    Qt5::Widgets
    Qt5::Network
)
