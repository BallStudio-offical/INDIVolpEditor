cmake_minimum_required(VERSION 3.24)
project(INDIVolpRuntime VERSION 0.4.0 LANGUAGES CXX)
include(FetchContent)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.2.10
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(SDL3)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_VENDORED ON CACHE BOOL "" FORCE)
set(SDLIMAGE_AVIF OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3_image
    GIT_REPOSITORY https://github.com/libsdl-org/SDL_image.git
    GIT_TAG release-3.2.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(SDL3_image)

set(SDLTTF_VENDORED ON CACHE BOOL "" FORCE)
set(SDLTTF_HARFBUZZ OFF CACHE BOOL "" FORCE)
set(SDLTTF_PLUTOSVG OFF CACHE BOOL "" FORCE)
set(SDLTTF_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDLTTF_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3_ttf
    GIT_REPOSITORY https://github.com/libsdl-org/SDL_ttf.git
    GIT_TAG release-3.2.2
    GIT_SHALLOW TRUE
    GIT_SUBMODULES external/freetype
)
FetchContent_MakeAvailable(SDL3_ttf)

FetchContent_Declare(json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
)
FetchContent_MakeAvailable(json)

add_executable(indivolp-runtime
    src/main.cpp
    src/project.cpp
    src/input_actions.cpp
    src/indivo.cpp
    src/indivo_style.cpp
    src/audio.cpp
    src/physics2d.cpp
    src/particles2d.cpp
    src/save_data.cpp
    src/tilemap2d.cpp
    src/renderer3d.cpp
    src/physics3d.cpp
)
target_include_directories(indivolp-runtime PRIVATE src)
target_link_libraries(indivolp-runtime PRIVATE SDL3::SDL3 SDL3_image::SDL3_image SDL3_ttf::SDL3_ttf nlohmann_json::nlohmann_json)

include(CTest)
if(BUILD_TESTING)
    add_executable(indivolp-indivo-tests
        src/indivo.cpp
        tests/indivo_smoke.cpp
    )
    target_include_directories(indivolp-indivo-tests PRIVATE src)
    target_link_libraries(indivolp-indivo-tests PRIVATE SDL3::SDL3)
    add_test(NAME indivolp-indivo-smoke COMMAND indivolp-indivo-tests)

    add_executable(indivolp-physics-tests
        src/physics2d.cpp
        tests/physics2d_tests.cpp
    )
    target_include_directories(indivolp-physics-tests PRIVATE src)
    add_test(NAME indivolp-physics2d COMMAND indivolp-physics-tests)

    add_executable(indivolp-particle-tests
        src/particles2d.cpp
        tests/particles2d_tests.cpp
    )
    target_include_directories(indivolp-particle-tests PRIVATE src)
    add_test(NAME indivolp-particles2d COMMAND indivolp-particle-tests)

    add_executable(indivolp-save-tests
        src/save_data.cpp
        tests/save_data_tests.cpp
    )
    target_include_directories(indivolp-save-tests PRIVATE src)
    target_link_libraries(indivolp-save-tests PRIVATE nlohmann_json::nlohmann_json)
    add_test(NAME indivolp-save-data COMMAND indivolp-save-tests)

    add_executable(indivolp-tilemap-tests
        src/tilemap2d.cpp
        src/physics2d.cpp
        tests/tilemap2d_tests.cpp
    )
    target_include_directories(indivolp-tilemap-tests PRIVATE src)
    add_test(NAME indivolp-tilemap2d COMMAND indivolp-tilemap-tests)

    add_executable(indivolp-input-action-tests
        src/input_actions.cpp
        tests/input_actions_tests.cpp
    )
    target_include_directories(indivolp-input-action-tests PRIVATE src)
    target_link_libraries(indivolp-input-action-tests PRIVATE SDL3::SDL3)
    add_test(NAME indivolp-input-actions COMMAND indivolp-input-action-tests)

    add_executable(indivolp-style-tests
        src/indivo_style.cpp
        tests/indivo_style_tests.cpp
    )
    target_include_directories(indivolp-style-tests PRIVATE src)
    target_link_libraries(indivolp-style-tests PRIVATE SDL3::SDL3 nlohmann_json::nlohmann_json)
    add_test(NAME indivolp-css-styles COMMAND indivolp-style-tests)

    add_executable(indivolp-3d-renderer-tests
        src/renderer3d.cpp
        tests/renderer3d_tests.cpp
    )
    target_include_directories(indivolp-3d-renderer-tests PRIVATE src)
    add_test(NAME indivolp-renderer3d COMMAND indivolp-3d-renderer-tests)

    add_executable(indivolp-3d-physics-tests
        src/physics3d.cpp
        tests/physics3d_tests.cpp
    )
    target_include_directories(indivolp-3d-physics-tests PRIVATE src)
    add_test(NAME indivolp-physics3d COMMAND indivolp-3d-physics-tests)
endif()
