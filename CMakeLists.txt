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

check_cxx_source_compiles(
  "
    constexpr auto operator\"\"_test(long double n) {
        return n * 1024ULL;
    }
    static_assert(1.5_test == 1536);
    int main() {}
"
  COMMONLIB_HAS_LONG_DOUBLE)

add_subdirectory(src)

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

if(NOT COMMONLIB_HAS_LONG_DOUBLE)
  target_compile_definitions(CommonLib PUBLIC COMMONLIB_NO_LONG_DOUBLE)
endif()

if(PROJECT_IS_TOP_LEVEL)
  add_executable(demo demo.cpp)
  target_link_libraries(demo PRIVATE CommonLib)
  set_target_properties(demo PROPERTIES CXX_SCAN_FOR_MODULES ON)

  if(BUILD_TESTING)
    add_subdirectory(tests)
  endif()
endif()
