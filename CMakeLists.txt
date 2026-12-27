cmake_minimum_required(VERSION 3.25)

# Build for the macOS of this computer, unless told otherwise. Must come before project().
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin" AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    execute_process(COMMAND sw_vers -productVersion OUTPUT_VARIABLE macos_version)
    string(REGEX MATCH "^[0-9]+" macos_version "${macos_version}")
    set(CMAKE_OSX_DEPLOYMENT_TARGET ${macos_version}.0 CACHE STRING
        "Oldest macOS the app runs on" FORCE)
endif()
project(mllauncher VERSION 0.1.0 LANGUAGES CXX)

if(NOT APPLE)
    message(FATAL_ERROR "Only macOS is supported so far. See src/platform/<system>/README.md.")
endif()
enable_language(OBJCXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_OBJCXX_STANDARD 23)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(MLL_SANITIZE "Build with the memory and undefined-behaviour detectors" OFF)

find_package(SDL3 REQUIRED CONFIG)
find_package(SDL3_ttf REQUIRED CONFIG)
find_package(SQLite3 REQUIRED)

# Safety rules, applied to every target.
add_library(mll_rules INTERFACE)
target_compile_options(mll_rules INTERFACE
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Wold-style-cast
    -Wnon-virtual-dtor -Werror)
target_compile_definitions(mll_rules INTERFACE
    _LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_FAST)
if(MLL_SANITIZE)
    target_compile_options(mll_rules INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(mll_rules INTERFACE -fsanitize=address,undefined)
endif()

# The one thing that older Macs do differently.
if(CMAKE_OSX_DEPLOYMENT_TARGET VERSION_LESS 26)
    set(decimal_source src/platform/macos_before_26/decimal.cpp)
else()
    set(decimal_source src/core/decimal.cpp)
endif()

# core: the menu itself, the settings, and what the features share. No window and no system calls.
add_library(mll_core STATIC
    ${decimal_source}
    src/core/daylight.cpp
    src/core/fold.cpp
    src/core/menu.cpp
    src/core/name_index.cpp
    src/core/number.cpp
    src/core/query.cpp
    src/core/settings.cpp
    src/core/text.cpp
    src/core/utf8.cpp)
target_include_directories(mll_core PUBLIC src)
target_link_libraries(mll_core PRIVATE mll_rules)

# features: what the menu can find, one folder each. No window and no system calls.
add_library(mll_features STATIC
    src/features/calculator/calculator.cpp
    src/features/clipboard/clip_text.cpp
    src/features/clipboard/clipboard_store.cpp
    src/features/currency/currency.cpp
    src/features/currency/exchange_rates.cpp
    src/features/dates/dates.cpp
    src/features/files/file_index.cpp
    src/features/files/name_search.cpp
    src/features/time_zones/time_converter.cpp
    src/features/units/units.cpp)
target_link_libraries(mll_features PUBLIC mll_core PRIVATE mll_rules SQLite::SQLite3)

# ui: draws the menu into a picture, in the colours of the day. No window.
add_library(mll_ui STATIC
    src/ui/dot_waves.cpp
    src/ui/glass.cpp
    src/ui/logo.cpp
    src/ui/menu_view.cpp
    src/ui/noise.cpp
    src/ui/text_painter.cpp
    src/ui/theme.cpp)
target_link_libraries(mll_ui PUBLIC mll_core SDL3::SDL3 SDL3_ttf::SDL3_ttf PRIVATE mll_rules)

# platform: the few things each system does its own way. One header for each topic.
add_library(mll_platform STATIC
    src/platform/macos/apps.mm
    src/platform/macos/clipboard.mm
    src/platform/macos/download.mm
    src/platform/macos/files.mm
    src/platform/macos/hotkey.mm
    src/platform/macos/icons.mm
    src/platform/macos/login.mm
    src/platform/macos/menu_window.mm
    src/platform/macos/time_zones.mm)
target_compile_options(mll_platform PRIVATE -fobjc-arc)
target_link_libraries(mll_platform
    PUBLIC mll_core mll_ui
    PRIVATE mll_rules "-framework AppKit" "-framework Carbon" "-framework CoreServices"
        "-framework IOSurface" "-framework QuartzCore" "-framework ServiceManagement"
        "-framework UniformTypeIdentifiers")

# app: puts it all together.
add_library(mll_app STATIC
    src/app/app.cpp
    src/app/app_catalog.cpp
    src/app/clipboard_keeper.cpp
    src/app/commands.cpp
    src/app/file_keeper.cpp
    src/app/icon_keeper.cpp
    src/app/menu_place.cpp
    src/app/rates_keeper.cpp
    src/app/recent_apps.cpp
    src/app/settings_file.cpp
    src/app/text_file.cpp
    src/app/text_keys.cpp)
target_link_libraries(mll_app PUBLIC mll_features mll_platform mll_ui PRIVATE mll_rules)

add_executable(mllauncher MACOSX_BUNDLE src/main.cpp)
target_link_libraries(mllauncher PRIVATE mll_app mll_rules)
set(MLL_ICON ${CMAKE_SOURCE_DIR}/resources/macos/mllauncher.icns)
set_target_properties(mllauncher PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/resources/macos/Info.plist.in
    LINK_DEPENDS ${MLL_ICON})
add_custom_command(TARGET mllauncher POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_BUNDLE_CONTENT_DIR:mllauncher>/Resources
    COMMAND ${CMAKE_COMMAND} -E copy ${MLL_ICON} $<TARGET_BUNDLE_CONTENT_DIR:mllauncher>/Resources
    COMMAND codesign --force --sign - $<TARGET_BUNDLE_DIR:mllauncher> VERBATIM)

# Draws the pictures of the README. Only built when asked for.
add_executable(readme_pictures EXCLUDE_FROM_ALL tools/readme_pictures.cpp)
target_link_libraries(readme_pictures PRIVATE mll_app mll_rules)

enable_testing()
add_subdirectory(tests)
