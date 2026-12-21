cmake_minimum_required(VERSION 3.21)
project(foo_input_voxel VERSION 1.1.0 LANGUAGES C CXX)

# foobar2000 v2 input component for .voxel files (LX-VOXEL), 64-bit Windows, Visual Studio 2022 (MSVC).
if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "foo_input_voxel builds with MSVC for x64 (the foobar2000 SDK needs MSVC): cmake -G \"Visual Studio 17 2022\" -A x64")
endif()
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build configuration" FORCE)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Static C runtime everywhere (SDK, LX-VOXEL, libjxl, the component): the DLL depends on no runtime version
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_definitions(NOMINMAX _CRT_SECURE_NO_WARNINGS)
add_compile_options(/utf-8)

# ---- foobar2000 SDK (not in this repository: download it from https://www.foobar2000.org/SDK and unpack it here)
set(FB2K_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/foobar2000-sdk" CACHE PATH "foobar2000 SDK (the folder with foobar2000/, pfc/, libPPUI/)")
if(NOT EXISTS "${FB2K_SDK_DIR}/foobar2000/SDK/foobar2000.h")
  message(FATAL_ERROR "foobar2000 SDK not found in ${FB2K_SDK_DIR}. Download SDK-2026-12-03.7z (or newer) from https://www.foobar2000.org/SDK and unpack it there, or pass -DFB2K_SDK_DIR=...")
endif()
include(cmake/fb2k_sdk.cmake)

# ---- LX-VOXEL decoder (0.65.2 or newer: the first one that builds with MSVC)
set(LXVOXEL_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/LX-VOXEL" CACHE PATH "LX-VOXEL source tree")
if(NOT EXISTS "${LXVOXEL_SOURCE_DIR}/CMakeLists.txt")
  message(FATAL_ERROR "LX-VOXEL not found in ${LXVOXEL_SOURCE_DIR}: git submodule update --init")
endif()
set(LXVOXEL_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(LXVOXEL_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LXVOXEL_LIBJXL OFF CACHE BOOL "" FORCE)   # the component brings its own libjxl (cmake/libjxl.cmake)
add_subdirectory("${LXVOXEL_SOURCE_DIR}" lxvoxel EXCLUDE_FROM_ALL)

# ---- libjxl: covers are JPEG XL; foobar2000 gets them as PNG, and pictures attached in foobar2000 become JPEG XL
include(cmake/libjxl.cmake)

# ---- the component
add_library(foo_input_voxel SHARED
  src/main.cpp
  src/input_voxel.cpp
  src/album_art.cpp
  src/voxel_index.cpp
  src/track_decoder.cpp
  src/cover_png.cpp
  src/rewrite.cpp
  "${LXVOXEL_SOURCE_DIR}/src/container/cover_jxl.cpp"
  "${LXVOXEL_SOURCE_DIR}/src/container/picture_decode.cpp")
target_compile_definitions(foo_input_voxel PRIVATE UNICODE _UNICODE _WIN32_WINNT=0x0A00 WINVER=0x0A00
  FOO_INPUT_VOXEL_VERSION="${PROJECT_VERSION}")
target_link_libraries(foo_input_voxel PRIVATE fb2k_sdk lxvoxel_decoder_core voxel_jxl windowscodecs ole32)
lxvoxel_apply_portable_optimizations(foo_input_voxel)
set_target_properties(foo_input_voxel PROPERTIES PREFIX "")
target_link_options(foo_input_voxel PRIVATE /OPT:REF /OPT:ICF)

# foo_input_voxel.fb2k-component: a zip with the 64-bit DLL in x64/ (foobar2000 v2 layout) and the licences of what it contains
set(FB2K_PACKAGE "${CMAKE_BINARY_DIR}/foo_input_voxel.fb2k-component")
add_custom_target(package ALL
  COMMAND "${CMAKE_COMMAND}" -E rm -rf "${CMAKE_BINARY_DIR}/package"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/package/x64"
  COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:foo_input_voxel>" "${CMAKE_BINARY_DIR}/package/x64/"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/package/licenses"
  COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" "${CMAKE_BINARY_DIR}/package/licenses/foo_input_voxel-LICENSE.txt"
  COMMAND "${CMAKE_COMMAND}" -E copy "${LXVOXEL_SOURCE_DIR}/LICENSE" "${CMAKE_BINARY_DIR}/package/licenses/LX-VOXEL-LICENSE.md"
  COMMAND "${CMAKE_COMMAND}" -E copy "${VOXEL_LIBJXL_SOURCE_DIR}/LICENSE" "${CMAKE_BINARY_DIR}/package/licenses/libjxl-LICENSE.txt"
  COMMAND "${CMAKE_COMMAND}" -E copy "${VOXEL_LIBJXL_SOURCE_DIR}/third_party/highway/LICENSE" "${CMAKE_BINARY_DIR}/package/licenses/highway-LICENSE.txt"
  COMMAND "${CMAKE_COMMAND}" -E copy "${VOXEL_LIBJXL_SOURCE_DIR}/third_party/brotli/LICENSE" "${CMAKE_BINARY_DIR}/package/licenses/brotli-LICENSE.txt"
  COMMAND "${CMAKE_COMMAND}" -E copy "${VOXEL_LIBJXL_SOURCE_DIR}/third_party/skcms/LICENSE" "${CMAKE_BINARY_DIR}/package/licenses/skcms-LICENSE.txt"
  COMMAND "${CMAKE_COMMAND}" -E rm -f "${FB2K_PACKAGE}"
  COMMAND "${CMAKE_COMMAND}" -E chdir "${CMAKE_BINARY_DIR}/package" "${CMAKE_COMMAND}" -E tar cf "${FB2K_PACKAGE}" --format=zip x64 licenses
  DEPENDS foo_input_voxel
  COMMENT "Packing foo_input_voxel.fb2k-component"
  VERBATIM)

# Test of the decode path without foobar2000 (not part of the component): cmake --build build --target voxel_decode_test
add_executable(voxel_decode_test EXCLUDE_FROM_ALL tests/decode_test.cpp
  src/voxel_index.cpp src/track_decoder.cpp src/cover_png.cpp)
target_link_libraries(voxel_decode_test PRIVATE lxvoxel_decoder_core voxel_jxl ole32)
target_compile_definitions(voxel_decode_test PRIVATE UNICODE _UNICODE)
lxvoxel_apply_portable_optimizations(voxel_decode_test)
