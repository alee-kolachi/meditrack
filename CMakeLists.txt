cmake_minimum_required(VERSION 3.16)
project(MediTrack VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Works with Qt 6 or Qt 5.15. Tell CMake where Qt is with CMAKE_PREFIX_PATH
# (set in CMakePresets.json), e.g. C:/Qt/6.8.3/msvc2022_64
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets PrintSupport)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets PrintSupport)

add_executable(MediTrack WIN32
    core/meditrack_core.cpp
    core/meditrack_core.h
    src/main.cpp
    src/theme.h
    src/ui.cpp
    src/ui.h
    src/pages.h
    src/overview.cpp
    src/inventory.cpp
    src/dispense.cpp
    src/history.cpp
    src/dialogs.cpp
    src/dialogs.h
    src/mainwindow.cpp
    src/mainwindow.h
)

target_include_directories(MediTrack PRIVATE core src)
target_link_libraries(MediTrack PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::PrintSupport)

if(MSVC)
    target_compile_options(MediTrack PRIVATE /utf-8)
    set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT MediTrack)
endif()

# After every build, copy the Qt DLLs next to MediTrack.exe so it runs
# straight from Visual Studio (F5) or by double-clicking the .exe.
if(WIN32)
    get_target_property(_qmake Qt${QT_VERSION_MAJOR}::qmake IMPORTED_LOCATION)
    get_filename_component(_qt_bin "${_qmake}" DIRECTORY)
    find_program(WINDEPLOYQT windeployqt HINTS "${_qt_bin}")
    if(WINDEPLOYQT)
        add_custom_command(TARGET MediTrack POST_BUILD
            COMMAND "${WINDEPLOYQT}" --no-translations --no-compiler-runtime
                    $<IF:$<CONFIG:Debug>,--debug,--release>
                    "$<TARGET_FILE:MediTrack>"
            COMMENT "Copying Qt DLLs next to MediTrack.exe")
    else()
        message(WARNING "windeployqt not found: add ${_qt_bin} to PATH to run the app")
    endif()
endif()
