cmake_minimum_required(VERSION 3.22.1)
project(gsfm_native LANGUAGES C CXX)

add_library(gsfm_native SHARED
    ../../../../native/src/goldsrc_mdl.cpp
    ../../../../native/src/viewport_renderer.cpp
    ../../../../native/src/jni_bridge.cpp
)

target_include_directories(gsfm_native PRIVATE
    ../../../../native/include
)

target_compile_features(gsfm_native PRIVATE cxx_std_17)
target_compile_options(gsfm_native PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Wconversion
)

find_library(log-lib log)
find_library(gles-lib GLESv2)
target_link_libraries(gsfm_native PRIVATE ${log-lib} ${gles-lib})
