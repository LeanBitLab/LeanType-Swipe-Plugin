cmake_minimum_required(VERSION 3.22.1)
project(jni_swipe CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ENGINE ${CMAKE_CURRENT_SOURCE_DIR}/engine)

add_library(jni_swipe SHARED
    jni_swipe.cpp
    ${ENGINE}/src/swipe_layout.cpp
    ${ENGINE}/src/swipe_net.cpp
    ${ENGINE}/src/swipe_fp16.cpp
    ${ENGINE}/src/swipe_beam.cpp
    ${ENGINE}/src/swipe_geo.cpp
    ${ENGINE}/src/swipe_engine.cpp)

# Used only after a CPU check at runtime.
set_source_files_properties(${ENGINE}/src/swipe_fp16.cpp PROPERTIES COMPILE_OPTIONS -march=armv8.2-a+fp16)

target_include_directories(jni_swipe PRIVATE ${ENGINE}/include)

# Same flags as the in-app build: speed first, smallest exported surface, 16 KB page alignment (Android 15+).
target_compile_options(jni_swipe PRIVATE -O3 -flto -fvisibility=hidden -fvisibility-inlines-hidden -ffunction-sections -fdata-sections)
target_link_options(jni_swipe PRIVATE -flto -Wl,-z,max-page-size=16384 -Wl,--gc-sections -Wl,--build-id=none -Wl,--exclude-libs,ALL)
