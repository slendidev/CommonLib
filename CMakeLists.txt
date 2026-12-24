cmake_minimum_required(VERSION 4.1)

project(
  CommonLib
  VERSION 0.1.0
  LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  add_compile_options(-Wall -Wextra -Wunused -Wconversion)
endif()

include(CTest)
include(CheckCXXSourceCompiles)

block()
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
check_cxx_source_compiles(
  "
    constexpr auto operator\"\"_test(long double n) {
        return n * 1024ULL;
    }
    static_assert(1.5_test == 1536);
"
  COMMONLIB_HAS_LONG_DOUBLE)
endblock()

if(NOT DEFINED COMMONLIB_PLATFORM OR COMMONLIB_PLATFORM STREQUAL "")
  set(_COMMONLIB_PLATFORM_DEFAULT nix)
  if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
    set(_COMMONLIB_PLATFORM_DEFAULT win)
  endif()

  set(COMMONLIB_PLATFORM
      "${_COMMONLIB_PLATFORM_DEFAULT}"
      CACHE STRING "CommonLib platform backend (nix, win, none)")
endif()

string(TOLOWER "${COMMONLIB_PLATFORM}" COMMONLIB_PLATFORM)
set_property(CACHE COMMONLIB_PLATFORM PROPERTY STRINGS nix win none)

include(CMakeDependentOption)
cmake_dependent_option(
  COMMONLIB_ENABLE_HOSTED "Enable OS-backed I/O, synchronization, and threads"
  ON "NOT COMMONLIB_PLATFORM STREQUAL none" OFF)

add_subdirectory(src)

if(NOT COMMONLIB_HAS_LONG_DOUBLE)
  target_compile_definitions(CommonLib PUBLIC COMMONLIB_NO_LONG_DOUBLE)
endif()

if(PROJECT_IS_TOP_LEVEL AND COMMONLIB_ENABLE_HOSTED)
  add_executable(demo demo.cpp)
  target_link_libraries(demo PRIVATE CommonLib)
  set_target_properties(demo PROPERTIES CXX_SCAN_FOR_MODULES ON)

  if(BUILD_TESTING)
    add_subdirectory(tests)
  endif()
endif()
