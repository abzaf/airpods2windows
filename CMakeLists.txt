cmake_minimum_required(VERSION 3.24)
project(AirPods2Windows LANGUAGES CXX)

if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Build with MSVC for Windows x64.")
endif()

add_library(AirPodsNative SHARED AirPods.Native/audio.cpp)
target_compile_features(AirPodsNative PRIVATE cxx_std_20)
target_compile_options(AirPodsNative PRIVATE /W4 /permissive- /EHsc /utf-8)
target_link_libraries(AirPodsNative PRIVATE Bthprops Ole32 WindowsApp Uuid)

add_executable(applePodsPro applePodsPro.cpp)
target_compile_features(applePodsPro PRIVATE cxx_std_20)
target_compile_options(applePodsPro PRIVATE /W4 /EHsc /utf-8)
