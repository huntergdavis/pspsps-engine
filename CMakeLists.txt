cmake_minimum_required(VERSION 3.21)

project(pspsps_engine LANGUAGES C VERSION 0.1.0)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(PSPSPS_BUILD_TESTS "Build pspsps host tests" ON)

add_library(pspsps_core
    src/core/p3_input.c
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
endif()
