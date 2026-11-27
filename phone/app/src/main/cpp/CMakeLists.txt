cmake_minimum_required(VERSION 3.22)
project(teophone C CXX)
set(OPUS_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_FIXED_POINT ON CACHE BOOL "" FORCE)
# Opus 1.5.2 fixed-point intrinsics fail to link on this ARM64 toolchain.
# Use the portable C path, also exercised by the host JNI roundtrip test.
set(OPUS_DISABLE_INTRINSICS ON CACHE BOOL "" FORCE)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# Source checkout is verified and pinned by the build workflow.
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../../../vendor/opus ${CMAKE_CURRENT_BINARY_DIR}/opus)
add_library(teo_opus SHARED opus_jni.cpp)
target_include_directories(teo_opus PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../vendor/opus/include)
target_link_libraries(teo_opus opus)
