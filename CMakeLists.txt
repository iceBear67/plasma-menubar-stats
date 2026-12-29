cmake_minimum_required(VERSION 3.22)
project(plasma-menubar-stats VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

include(GNUInstallDirs)
include(CTest)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

find_package(ECM QUIET NO_MODULE)
if(ECM_FOUND)
    set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH} ${CMAKE_MODULE_PATH})
    include(KDEInstallDirs6 OPTIONAL)
endif()

if(DEFINED KDE_INSTALL_QMLDIR)
    set(PLASMA_MENUBAR_STATS_QML_INSTALL_DIR "${KDE_INSTALL_QMLDIR}")
else()
    find_program(QTPATHS6_EXECUTABLE NAMES qtpaths6 qtpaths)
    if(QTPATHS6_EXECUTABLE)
        execute_process(
            COMMAND "${QTPATHS6_EXECUTABLE}" --query QT_INSTALL_PREFIX
            OUTPUT_VARIABLE _qt_install_prefix
            OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE _qtpaths_prefix_res
        )
        execute_process(
            COMMAND "${QTPATHS6_EXECUTABLE}" --query QT_INSTALL_QML
            OUTPUT_VARIABLE _qt_install_qml
            OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE _qtpaths_qml_res
        )
    endif()
    if(_qtpaths_prefix_res EQUAL 0 AND _qtpaths_qml_res EQUAL 0 AND _qt_install_prefix AND _qt_install_qml)
        file(RELATIVE_PATH _rel_qml_dir "${_qt_install_prefix}" "${_qt_install_qml}")
        if(_rel_qml_dir AND NOT _rel_qml_dir MATCHES "^\\.\\.")
            set(PLASMA_MENUBAR_STATS_QML_INSTALL_DIR "${_rel_qml_dir}")
        else()
            set(PLASMA_MENUBAR_STATS_QML_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/qt6/qml")
        endif()
    else()
        set(PLASMA_MENUBAR_STATS_QML_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/qt6/qml")
    endif()
endif()

if(DEFINED KDE_INSTALL_DATADIR)
    set(PLASMA_MENUBAR_STATS_DATADIR "${KDE_INSTALL_DATADIR}")
else()
    set(PLASMA_MENUBAR_STATS_DATADIR "${CMAKE_INSTALL_DATADIR}")
endif()

set(QML_MODULE_URI "io.github.icebear67.plasmamenubarstats")
set(QML_MODULE_REL_PATH "io/github/icebear67/plasmamenubarstats")
set(QML_BUILD_DIR "${CMAKE_BINARY_DIR}/qml")

set(BACKEND_SOURCES
    src/IntelGpuProbe.h
    src/IntelGpuProbe.cpp
    src/SystemStatsBackend.h
    src/SystemStatsBackend.cpp
)

qt6_add_qml_module(plasmamenubarstats
    URI "${QML_MODULE_URI}"
    VERSION 1.0
    PLUGIN_TARGET plasmamenubarstats
    CLASS_NAME PlasmaMenubarStatsPlugin
    NO_GENERATE_PLUGIN_SOURCE
    OUTPUT_DIRECTORY "${QML_BUILD_DIR}/${QML_MODULE_REL_PATH}"
    SOURCES
        ${BACKEND_SOURCES}
        src/Plugin.h
        src/Plugin.cpp
)

target_link_libraries(plasmamenubarstats
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
)

target_include_directories(plasmamenubarstats
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

install(TARGETS plasmamenubarstats
    LIBRARY DESTINATION "${PLASMA_MENUBAR_STATS_QML_INSTALL_DIR}/${QML_MODULE_REL_PATH}"
)

install(FILES
    "${QML_BUILD_DIR}/${QML_MODULE_REL_PATH}/qmldir"
    "${QML_BUILD_DIR}/${QML_MODULE_REL_PATH}/plasmamenubarstats.qmltypes"
    DESTINATION "${PLASMA_MENUBAR_STATS_QML_INSTALL_DIR}/${QML_MODULE_REL_PATH}"
)

install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/package/"
    DESTINATION "${PLASMA_MENUBAR_STATS_DATADIR}/plasma/plasmoids/${QML_MODULE_URI}"
)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test QuickTest)

    add_executable(test_system_stats_backend
        ${BACKEND_SOURCES}
        tests/test_system_stats_backend.cpp
    )
    target_include_directories(test_system_stats_backend
        PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_link_libraries(test_system_stats_backend
        PRIVATE
            Qt6::Core
            Qt6::Gui
            Qt6::Qml
            Qt6::Test
    )
    add_test(NAME test_system_stats_backend COMMAND test_system_stats_backend)

    add_executable(test_qml_components
        tests/test_qml_main.cpp
    )
    target_compile_definitions(test_qml_components
        PRIVATE
            QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/qml"
            QML_IMPORT_BUILD_DIR="${QML_BUILD_DIR}"
            PACKAGE_UI_DIR="${CMAKE_CURRENT_SOURCE_DIR}/package/contents/ui"
    )
    target_link_libraries(test_qml_components
        PRIVATE
            Qt6::QuickTest
            Qt6::Qml
            Qt6::Quick
    )
    add_dependencies(test_qml_components plasmamenubarstats)
    add_test(NAME test_qml_components COMMAND test_qml_components -input "${CMAKE_CURRENT_SOURCE_DIR}/tests/qml")
    set_tests_properties(test_qml_components PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QML2_IMPORT_PATH=${QML_BUILD_DIR}"
    )
endif()
