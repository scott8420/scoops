cmake_minimum_required(VERSION 3.20)
project(scoops VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTKMM REQUIRED gtkmm-4.0)
find_package(spdlog REQUIRED)
pkg_check_modules(SQLITE REQUIRED IMPORTED_TARGET sqlite3)
pkg_check_modules(SOUP REQUIRED IMPORTED_TARGET libsoup-3.0)
pkg_check_modules(SECRET REQUIRED IMPORTED_TARGET libsecret-1)

# -- scoops_model: no GTK, no network. Links neither, on purpose, so a stray
# include under model/ fails to build. third_party/ is nlohmann/json, one header.
add_library(scoops_model STATIC
    src/model/Look.cpp
    src/model/Distill.cpp
    src/model/More.cpp
    src/model/Notes.cpp
    src/model/Order.cpp
    src/model/Pass1.cpp
    src/model/Pass2.cpp
    src/model/Reply.cpp
    src/model/Scoop.cpp
    src/model/Settings.cpp
    src/model/Shortcuts.cpp
    src/model/Sources.cpp
    src/model/Store.cpp
    src/model/Tint.cpp
    src/model/Tone.cpp
    src/model/Usage.cpp
)
target_include_directories(scoops_model PUBLIC include)
target_include_directories(scoops_model SYSTEM PRIVATE third_party)
target_link_libraries(scoops_model PRIVATE PkgConfig::SQLITE)

# -- The headless checks. Stones is Cairn's demo model, a test fixture for the
# undo journal's gestures and merging; Sample is made-up stories.
add_executable(scoops_selftest src/model/selftest.cpp src/model/Stones.cpp src/model/Sample.cpp)
target_include_directories(scoops_selftest SYSTEM PRIVATE third_party)
target_link_libraries(scoops_selftest PRIVATE scoops_model PkgConfig::SQLITE)
target_compile_definitions(scoops_selftest PRIVATE
    SCOOPS_LOOK_CSS="${CMAKE_CURRENT_SOURCE_DIR}/resources/look.css")

# -- Resources, compiled into the binary: the stylesheet and the icons.
find_program(GLIB_COMPILE_RESOURCES glib-compile-resources REQUIRED)
set(SCOOPS_GRESOURCE_XML "${CMAKE_CURRENT_SOURCE_DIR}/resources/scoops.gresource.xml")
set(SCOOPS_RESOURCES_C   "${CMAKE_CURRENT_BINARY_DIR}/scoops-resources.c")
file(GLOB SCOOPS_RESOURCE_FILES CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/scalable/apps/*.svg")
add_custom_command(
    OUTPUT  "${SCOOPS_RESOURCES_C}"
    COMMAND "${GLIB_COMPILE_RESOURCES}" --target "${SCOOPS_RESOURCES_C}"
            --generate-source --c-name scoops_resources scoops.gresource.xml
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/resources"
    DEPENDS "${SCOOPS_GRESOURCE_XML}" ${SCOOPS_RESOURCE_FILES}
            "${CMAKE_CURRENT_SOURCE_DIR}/resources/look.css"
    VERBATIM)

# -- The app. Shell is one class split by category; see include/Shell.hpp.
add_executable(scoops
    ${SCOOPS_RESOURCES_C}
    src/main.cpp
    src/App.cpp
    src/Look.cpp
    src/Shell.cpp
    src/Shell_zones.cpp
    src/Shell_bindings.cpp
    src/Shell_handlers.cpp
    src/Shell_helpers.cpp
    src/Fetcher.cpp
    src/ApiClient.cpp
    src/Keyring.cpp
    src/Reader.cpp
    src/Learning.cpp
    src/Details.cpp
    src/LearnedPage.cpp
    src/NewsPage.cpp
    src/ScoopCard.cpp
    src/Gauge.cpp
    src/ClaudeDialog.cpp
    src/ColorsDialog.cpp
    src/AboutWindow.cpp
    src/ShortcutsDialog.cpp
    src/Registry.cpp
    src/Log.cpp
)
target_include_directories(scoops PRIVATE include ${GTKMM_INCLUDE_DIRS})
target_link_directories(scoops    PRIVATE ${GTKMM_LIBRARY_DIRS})
target_link_libraries(scoops      PRIVATE ${GTKMM_LIBRARIES} scoops_model
                      PkgConfig::SOUP PkgConfig::SECRET spdlog::spdlog)
target_compile_options(scoops     PRIVATE ${GTKMM_CFLAGS_OTHER})
target_compile_definitions(scoops PRIVATE SCOOPS_VERSION="${PROJECT_VERSION}")
