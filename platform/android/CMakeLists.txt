# libcicada.so for the APK; configured by build.sh with the NDK toolchain file, once per ABI.
cmake_minimum_required(VERSION 3.20)
project(cicada_android C)
set(CMAKE_C_STANDARD 11)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
include(${ROOT}/cmake/assets.cmake)
cicada_assets(${CMAKE_CURRENT_BINARY_DIR}/generated)

# raylib for PLATFORM_ANDROID, as its own CMake builds it
set(RAYLIB_SRC ${ROOT}/thirdparty/raylib/src)
add_library(raylib STATIC ${RAYLIB_SRC}/rcore.c ${RAYLIB_SRC}/rshapes.c ${RAYLIB_SRC}/rtext.c ${RAYLIB_SRC}/rtextures.c
  ${RAYLIB_SRC}/raudio.c ${RAYLIB_SRC}/rmodels.c ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c)
set_target_properties(raylib PROPERTIES C_STANDARD 99 C_EXTENSIONS ON)
target_compile_definitions(raylib PUBLIC PLATFORM_ANDROID GRAPHICS_API_OPENGL_ES2)
target_include_directories(raylib PUBLIC ${RAYLIB_SRC} ${ANDROID_NDK}/sources/android/native_app_glue)
target_compile_options(raylib PRIVATE -fno-strict-aliasing -Werror=implicit-function-declaration -Werror=pointer-arith)
# rcore_android.c defines __wrap_fopen (APK assets) on top of __real_fopen
target_link_options(raylib PUBLIC -Wl,--wrap=fopen)
target_link_libraries(raylib PUBLIC log android EGL GLESv2 OpenSLES m)

file(GLOB SOURCES CONFIGURE_DEPENDS ${ROOT}/src/*.c)
add_library(cicada SHARED ${SOURCES} platform_android.c ${CICADA_ASSET_SOURCES})
target_include_directories(cicada PRIVATE ${ROOT}/src ${ROOT}/thirdparty/nanosvg)
target_compile_options(cicada PRIVATE -Wall -Wextra -Wno-unused-parameter -DCICADA_VERSION="${CICADA_VERSION}")
# -u keeps the glue's entry point, which nothing in the library references
target_link_options(cicada PRIVATE -u ANativeActivity_onCreate -Wl,--no-undefined -Wl,--gc-sections)
target_link_libraries(cicada PRIVATE raylib android log m)
