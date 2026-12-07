cmake_minimum_required(VERSION 3.20)

project(linux_process_monitor LANGUAGES CXX)

add_executable(monitor
    main.cpp
    src/process_sort.cpp
    src/process_reader.cpp
    src/cpu_sampler.cpp
    src/terminal_session.cpp
    src/process_filter.cpp
    src/process_collector.cpp
    src/terminal_ui.cpp
    src/system_stats.cpp
)

target_include_directories(monitor PRIVATE include)

target_compile_features(monitor PRIVATE cxx_std_17)

set_target_properties(monitor PROPERTIES
    CXX_EXTENSIONS OFF
)

target_compile_options(monitor PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

include(CTest)

if(BUILD_TESTING)
    add_executable(cpu_sampler_tests
        tests/cpu_sampler_test.cpp
        src/cpu_sampler.cpp
    )

    target_include_directories(cpu_sampler_tests PRIVATE include)

    target_compile_features(cpu_sampler_tests PRIVATE cxx_std_17)

    set_target_properties(cpu_sampler_tests PROPERTIES
        CXX_EXTENSIONS OFF
    )

    target_compile_options(cpu_sampler_tests PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )

    add_test(
        NAME cpu_sampler
        COMMAND cpu_sampler_tests
    )

    add_executable(process_reader_tests
        tests/process_reader_test.cpp
        src/process_reader.cpp
    )

    target_include_directories(process_reader_tests PRIVATE include)

    target_compile_features(process_reader_tests PRIVATE cxx_std_17)

    set_target_properties(process_reader_tests PROPERTIES
        CXX_EXTENSIONS OFF
    )

    target_compile_options(process_reader_tests PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )

    add_test(
        NAME process_reader
        COMMAND process_reader_tests
    )

    add_executable(system_stats_tests
        tests/system_stats_test.cpp
        src/system_stats.cpp
    )

    target_include_directories(system_stats_tests PRIVATE include)

    target_compile_features(system_stats_tests PRIVATE cxx_std_17)

    set_target_properties(system_stats_tests PROPERTIES
        CXX_EXTENSIONS OFF
    )

    target_compile_options(system_stats_tests PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )

    add_test(
        NAME system_memory_parser
        COMMAND system_stats_tests
    )

    add_executable(system_cpu_tests
        tests/system_cpu_test.cpp
        src/system_stats.cpp
        src/cpu_sampler.cpp
    )

    target_include_directories(system_cpu_tests PRIVATE include)

    target_compile_features(system_cpu_tests PRIVATE cxx_std_17)

    set_target_properties(system_cpu_tests PROPERTIES
        CXX_EXTENSIONS OFF
    )

    target_compile_options(system_cpu_tests PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )

    add_test(
        NAME system_cpu
        COMMAND system_cpu_tests
    )

    add_executable(process_list_tests
        tests/process_list_test.cpp
        src/process_sort.cpp
        src/process_filter.cpp
    )

    target_include_directories(process_list_tests PRIVATE include)

    target_compile_features(process_list_tests PRIVATE cxx_std_17)

    set_target_properties(process_list_tests PROPERTIES
        CXX_EXTENSIONS OFF
    )

    target_compile_options(process_list_tests PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )

    add_test(
        NAME process_list
        COMMAND process_list_tests
    )
endif()
