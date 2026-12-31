cmake_minimum_required(VERSION 3.21)
project(freesbee-notes VERSION 0.45.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)
include(GNUInstallDirs)

# ---------------------------------------------------------------- Qt 6
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Qml Quick)
qt_standard_project_setup(REQUIRES 6.5)

if(QT_KNOWN_POLICY_QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()
if(QT_KNOWN_POLICY_QTP0005)
    qt_policy(SET QTP0005 NEW)
endif()

# ---------------------------------------------------------------- Core notes library
add_library(notes_core STATIC
    src/note_types.h
    src/note_store.h
    src/note_store.cpp
)
target_include_directories(notes_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(notes_core PUBLIC Qt6::Core)

if(BUILD_TESTING)
    add_executable(test_notes tests/test_notes.cpp)
    target_link_libraries(test_notes PRIVATE notes_core)
    add_test(NAME notes_core COMMAND test_notes)

    add_executable(test_notes_controller tests/test_notes_controller.cpp
        src/notes_controller.h src/notes_controller.cpp)
    target_compile_definitions(test_notes_controller PRIVATE NOTES_VERSION="${PROJECT_VERSION}")
    target_link_libraries(test_notes_controller PRIVATE notes_core Qt6::Gui Qt6::Qml)
    add_test(NAME notes_controller COMMAND test_notes_controller)
endif()

# ---------------------------------------------------------------- FreesbeeUI
# An installed Freesbee first (its port installs FreesbeeUI's package, so a
# port of this app downloads nothing while building); without one, fetch
# freesbee and build FreesbeeUI into this app.
if(NOT TARGET FreesbeeUI::FreesbeeUI)
    find_package(FreesbeeUI 0.45 QUIET)
endif()
if(NOT TARGET FreesbeeUI::FreesbeeUI)
    set(FREESBEE_GIT_REPOSITORY "https://github.com/freesbee-desktop/freesbee.git"
        CACHE STRING "Freesbee git repository")
    set(FREESBEE_GIT_TAG "v0.45.0"
        CACHE STRING "Freesbee branch or tag")

    include(FetchContent)
    FetchContent_Declare(freesbee
        GIT_REPOSITORY ${FREESBEE_GIT_REPOSITORY}
        GIT_TAG        ${FREESBEE_GIT_TAG}
    )
    FetchContent_MakeAvailable(freesbee)
endif()

# ---------------------------------------------------------------- Application
qt_add_executable(freesbee-notes
    src/main.cpp
    src/notes_controller.h
    src/notes_controller.cpp
)

set(NOTES_QML_FILES
    qml/Main.qml
    qml/NotesView.qml
    qml/AboutDialog.qml
)
foreach(_qml IN LISTS NOTES_QML_FILES)
    get_filename_component(_qml_name "${_qml}" NAME)
    set_source_files_properties("${_qml}" PROPERTIES QT_RESOURCE_ALIAS "${_qml_name}")
endforeach()

# The QML modules this app's QML imports: the targets when FreesbeeUI is
# built here, the installed modules (by URI) otherwise.
if(TARGET FreesbeeUI)
    set(_freesbee_qml_dependencies TARGET FreesbeeUI TARGET Mahina)
else()
    set(_freesbee_qml_dependencies Freesbee.UI Mahina)
endif()
qt_add_qml_module(freesbee-notes
    URI Freesbee.Notes
    VERSION 1.0
    DEPENDENCIES ${_freesbee_qml_dependencies}
    QML_FILES ${NOTES_QML_FILES}
    RESOURCES
        assets/icons/freesbee-notes.svg
)

target_include_directories(freesbee-notes PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(freesbee-notes PRIVATE
    NOTES_VERSION="${PROJECT_VERSION}"
    NOTES_BUILD_TRANSLATIONS="${CMAKE_BINARY_DIR}/translations"
    NOTES_INSTALL_TRANSLATIONS="${CMAKE_INSTALL_FULL_DATADIR}/freesbee-notes/translations"
)

target_link_libraries(freesbee-notes PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    FreesbeeUI::FreesbeeUI
    notes_core
)

add_subdirectory(translations)

# ---------------------------------------------------------------- Install
install(TARGETS freesbee-notes RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES freesbee-notes.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES assets/icons/freesbee-notes.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/docs/help/
        DESTINATION ${CMAKE_INSTALL_DATADIR}/freesbee/help)
