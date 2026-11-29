cmake_minimum_required(VERSION 3.16)

project(linux_process_monitor LANGUAGES CXX)

add_executable(monitor
    main.cpp
    src/process_sort.cpp
    src/proc_reader.cpp
    src/cpu_sampler.cpp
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
