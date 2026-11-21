cmake_minimum_required(VERSION 3.16)
project(AirportSystem VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_PREFIX_PATH "D:/programs/Qt/6.12.0/msvc2022_64")

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON) 
set(CMAKE_AUTORCC ON) 

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Sql PrintSupport Charts)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Sql PrintSupport Charts)

set(PROJECT_SOURCES
    src/main.cpp

    src/common/Session.h
    src/common/DBManager.h
    src/common/DBManager.cpp
    src/common/PDFGenerator.h
    src/common/PDFGenerator.cpp

    src/login/LoginWindow.h
    src/login/LoginWindow.cpp
    src/login/LoginWindow.ui

    src/admin/AdminWindow.h
    src/admin/AdminWindow.cpp
    src/admin/AdminWindow.ui

    src/board/BoardWindow.h
    src/board/BoardWindow.cpp
    src/board/BoardWindow.ui

    src/cashier/CashierWindow.h
    src/cashier/CashierWindow.cpp
    src/cashier/CashierWindow.ui

    src/checkin/CheckInWindow.h
    src/checkin/CheckInWindow.cpp
    src/checkin/CheckInWindow.ui

    src/gate/GateWindow.h
    src/gate/GateWindow.cpp
    src/gate/GateWindow.ui
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(AirportSystem WIN32 MANUAL_FINALIZATION ${PROJECT_SOURCES})
else()
    add_executable(AirportSystem WIN32 ${PROJECT_SOURCES})
endif()

target_include_directories(AirportSystem PRIVATE src)

target_link_libraries(AirportSystem PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Sql
    Qt${QT_VERSION_MAJOR}::PrintSupport
    Qt${QT_VERSION_MAJOR}::Charts
)

if(WIN32)
    get_target_property(_qmake_executable Qt${QT_VERSION_MAJOR}::qmake IMPORTED_LOCATION)
    get_filename_component(_qt_bin_dir "${_qmake_executable}" DIRECTORY)
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${_qt_bin_dir}")

    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET AirportSystem POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                    --no-translations
                    --no-system-d3d-compiler
                    --no-opengl-sw
                    "$<TARGET_FILE:AirportSystem>"
        )
    endif()
endif()

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(AirportSystem)
endif()

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/config.ini ${CMAKE_CURRENT_BINARY_DIR}/config.ini COPYONLY)