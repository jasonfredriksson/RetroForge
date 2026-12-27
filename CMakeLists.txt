cmake_minimum_required(VERSION 3.16)
project(RetroForge VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(RETROFORGE_BUILD_TESTS "Build RetroForge unit tests" ON)
option(RETROFORGE_FETCH_RAYLIB "Download raylib when a system package is not found" ON)

find_package(raylib CONFIG QUIET)
if(NOT raylib_FOUND)
    if(NOT RETROFORGE_FETCH_RAYLIB)
        message(FATAL_ERROR "raylib was not found. Install raylib or set RETROFORGE_FETCH_RAYLIB=ON.")
    endif()
    include(FetchContent)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG 5.5
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(raylib)
endif()

set(RETROFORGE_CORE
    format.cpp
    anomaly.cpp
    config_io.cpp
    metrics_parse.cpp
    app_cli.cpp
)

set(SOURCES
    main.cpp
    theme.cpp
    dashboard.cpp
    ui_menus.cpp
    terminal.cpp
    config.cpp
    speedtest.cpp
    stress_test.cpp
    ui_text.cpp
    resources.cpp
    ${RETROFORGE_CORE}
)

if(WIN32)
    list(APPEND SOURCES system_monitor.cpp)
else()
    list(APPEND SOURCES system_monitor_posix.cpp)
endif()

add_executable(${PROJECT_NAME} ${SOURCES})
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_SOURCE_DIR})

if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        raylib
        opengl32
        winmm
        gdi32
        user32
        shell32
        pdh
        iphlpapi
        psapi
        winhttp
    )
elseif(APPLE)
    find_library(COCOA_LIB Cocoa REQUIRED)
    find_library(IOKIT_LIB IOKit REQUIRED)
    find_library(COREVIDEO_LIB CoreVideo REQUIRED)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        raylib
        ${COCOA_LIB} ${IOKIT_LIB} ${COREVIDEO_LIB}
    )
elseif(UNIX)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        raylib
        pthread dl m
    )
    find_package(OpenGL REQUIRED)
    target_link_libraries(${PROJECT_NAME} PRIVATE OpenGL::GL)
endif()

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_SOURCE_DIR}/resources $<TARGET_FILE_DIR:${PROJECT_NAME}>/resources
)

set_target_properties(${PROJECT_NAME} PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY $<TARGET_FILE_DIR:${PROJECT_NAME}>
)

if(RETROFORGE_BUILD_TESTS)
    enable_testing()
    add_executable(retroforge_tests
        tests/test_main.cpp
        ${RETROFORGE_CORE}
    )
    target_include_directories(retroforge_tests PRIVATE ${CMAKE_SOURCE_DIR})
    add_test(NAME unit COMMAND retroforge_tests)
    add_test(NAME docs COMMAND ${CMAKE_COMMAND}
        -DRETROFORGE_SOURCE_DIR=${CMAKE_SOURCE_DIR}
        -P ${CMAKE_SOURCE_DIR}/tests/check_readme.cmake)
endif()
