# libjxl, linked statically: the JPEG XL covers of a .voxel are decoded inside the component and handed to foobar2000
# as PNG, and pictures attached in foobar2000 are coded as JPEG XL (a JPEG through lossless JPEG recompression).
# A local tree with its submodules (third_party/highway, skcms, brotli) is used when present;
# otherwise CMake downloads the libjxl release with the submodules it needs.
set(VOXEL_LIBJXL_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libjxl" CACHE PATH "libjxl source tree")
if(NOT EXISTS "${VOXEL_LIBJXL_SOURCE_DIR}/third_party/highway/CMakeLists.txt"
   OR NOT EXISTS "${VOXEL_LIBJXL_SOURCE_DIR}/third_party/brotli/CMakeLists.txt")
  include(FetchContent)
  FetchContent_Declare(libjxl
    GIT_REPOSITORY https://github.com/libjxl/libjxl.git
    GIT_TAG v0.11.1
    GIT_SHALLOW TRUE
    GIT_SUBMODULES third_party/highway third_party/skcms third_party/brotli)
  FetchContent_GetProperties(libjxl)
  if(NOT libjxl_POPULATED)
    FetchContent_Populate(libjxl)
  endif()
  set(VOXEL_LIBJXL_SOURCE_DIR "${libjxl_SOURCE_DIR}")
endif()

set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
foreach(opt TOOLS DOXYGEN MANPAGES BENCHMARK EXAMPLES JNI SJPEG OPENEXR VIEWERS TCMALLOC PLUGINS FUZZERS DEVTOOLS
            JPEGLI COVERAGE)
  set(JPEGXL_ENABLE_${opt} OFF CACHE BOOL "" FORCE)
endforeach()
set(JPEGXL_ENABLE_TRANSCODE_JPEG ON CACHE BOOL "" FORCE)   # lossless JPEG recompression
set(JPEGXL_ENABLE_SKCMS ON CACHE BOOL "" FORCE)
set(JPEGXL_BUNDLE_LIBPNG OFF CACHE BOOL "" FORCE)
set(JPEGXL_ENABLE_JPEGLI_LIBJPEG OFF CACHE BOOL "" FORCE)
add_subdirectory("${VOXEL_LIBJXL_SOURCE_DIR}" libjxl EXCLUDE_FROM_ALL)

add_library(voxel_jxl INTERFACE)
target_link_libraries(voxel_jxl INTERFACE jxl jxl_threads)
target_compile_definitions(voxel_jxl INTERFACE JXL_STATIC_DEFINE JXL_THREADS_STATIC_DEFINE)
