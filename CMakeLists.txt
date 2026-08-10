cmake_minimum_required(VERSION 3.21)

file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/VERSION" PSPSPS_PROJECT_VERSION LIMIT_COUNT 1)
if(NOT PSPSPS_PROJECT_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "VERSION must contain one X.Y.Z version")
endif()

if(PSPSPS_BUILD_PS1)
    if(NOT DEFINED ENV{PSN00BSDK})
        message(FATAL_ERROR "PSN00BSDK environment variable not set")
    endif()
    list(APPEND CMAKE_MODULE_PATH "$ENV{PSN00BSDK}/lib/libpsn00b/cmake")
    include(sdk)
endif()

project(pspsps_engine LANGUAGES C VERSION "${PSPSPS_PROJECT_VERSION}")

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(PSPSPS_BUILD_TESTS "Build pspsps host tests" ON)
option(PSPSPS_BUILD_PS1 "Build pspsps PS1 target" OFF)

add_library(pspsps_core
    src/core/p3_audio.c
    src/core/p3_game.c
    src/core/p3_debris.c
    src/core/p3_input.c
    src/core/p3_level.c
    src/core/p3_munchii.c
    src/core/p3_p2d.c
    src/core/p3_physics.c
    src/core/p3_render.c
    src/core/p3_runner.c
    src/core/p3_runner_render.c
    src/core/p3_runner_shell.c
    src/core/p3_save.c
    src/core/p3_scores.c
    src/core/p3_shell.c
    src/core/p3_storage.c
    src/core/p3_version.c
)

target_include_directories(pspsps_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core
)

if(MSVC)
    target_compile_options(pspsps_core PRIVATE /W4)
else()
    target_compile_options(pspsps_core PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

if(PSPSPS_BUILD_TESTS)
    enable_testing()
    find_package(Python3 COMPONENTS Interpreter REQUIRED)

    add_executable(p3_unit_tests
        src/host/p3_storage_fake.c
        tests/unit/test_main.c
    )
    target_link_libraries(p3_unit_tests PRIVATE pspsps_core)
    target_include_directories(p3_unit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/host)

    if(MSVC)
        target_compile_options(p3_unit_tests PRIVATE /W4)
    else()
        target_compile_options(p3_unit_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()

    add_test(NAME p3_unit_tests COMMAND p3_unit_tests)

    add_executable(p3_replay_tests
        tests/replay/test_replay_main.c
    )
    target_link_libraries(p3_replay_tests PRIVATE pspsps_core)
    target_compile_definitions(p3_replay_tests PRIVATE
        PSPSPS_REPLAY_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/replays"
        PSPSPS_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/goldens"
    )

    if(MSVC)
        target_compile_options(p3_replay_tests PRIVATE /W4)
    else()
        target_compile_options(p3_replay_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()

    add_test(NAME p3_replay_tests COMMAND p3_replay_tests)

    add_executable(p3_runner_tests
        tests/runner/test_runner_main.c
    )
    target_link_libraries(p3_runner_tests PRIVATE pspsps_core)

    if(MSVC)
        target_compile_options(p3_runner_tests PRIVATE /W4)
    else()
        target_compile_options(p3_runner_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()

    add_test(NAME p3_runner_tests COMMAND p3_runner_tests)

    add_executable(p3_ps1_music_tests
        src/ps1/p3_ps1_music.c
        tests/ps1_music/test_ps1_music_main.c
    )
    target_include_directories(p3_ps1_music_tests BEFORE PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/ps1_music/fakes
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ps1
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    )

    if(MSVC)
        target_compile_options(p3_ps1_music_tests PRIVATE /W4)
    else()
        target_compile_options(p3_ps1_music_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()

    add_test(NAME p3_ps1_music_tests COMMAND p3_ps1_music_tests)

    add_executable(p3_ps1_audio_tests
        src/core/p3_audio.c
        src/ps1/generated/p3_ps1_audio_bank.c
        src/ps1/p3_ps1_audio.c
        tests/ps1_audio/test_ps1_audio_main.c
    )
    target_include_directories(p3_ps1_audio_tests BEFORE PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/ps1_audio/fakes
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ps1
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    )

    if(MSVC)
        target_compile_options(p3_ps1_audio_tests PRIVATE /W4)
    else()
        target_compile_options(p3_ps1_audio_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()

    add_test(NAME p3_ps1_audio_tests COMMAND p3_ps1_audio_tests)

    add_test(
        NAME assetc_initial_sprites
        COMMAND
            ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_assetc.py
            ${CMAKE_CURRENT_SOURCE_DIR}
    )
    set_tests_properties(assetc_initial_sprites PROPERTIES SKIP_RETURN_CODE 77)
endif()

if(PSPSPS_BUILD_PS1)
    psn00bsdk_add_executable(pspsps GPREL
        src/ps1/main.c
        src/ps1/p3_pad_script.c
        src/ps1/generated/p3_ps1_audio_bank.c
        src/ps1/p3_ps1_audio.c
        src/ps1/p3_ps1_cd.c
        src/ps1/p3_ps1_assets.c
        src/ps1/p3_ps1_input.c
        src/ps1/p3_ps1_level.c
        src/ps1/p3_ps1_music.c
        src/ps1/p3_ps1_renderer.c
        src/ps1/p3_ps1_spi.c
        src/ps1/p3_ps1_storage.c
    )
    target_include_directories(pspsps PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    )
    target_compile_options(pspsps PRIVATE
        -Wall
        -Wextra
        -ffunction-sections
        -fdata-sections
        -fno-strict-aliasing
    )
    target_compile_definitions(pspsps PRIVATE PS1_BUILD=1)
    target_link_options(pspsps PRIVATE -Wl,--gc-sections)
    target_link_libraries(pspsps PRIVATE
        pspsps_core
        psxgpu
        psxgte
        psxspu
        psxcd
        c
    )
endif()
