add_library(CommonLib OBJECT)

file(GLOB_RECURSE COMMONLIB_MODULE_SOURCES CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/*.cppm")

target_compile_definitions(
  CommonLib PUBLIC COMMONLIB_ENABLE_HOSTED=$<BOOL:${COMMONLIB_ENABLE_HOSTED}>)

if(NOT COMMONLIB_ENABLE_HOSTED)
  list(FILTER COMMONLIB_MODULE_SOURCES EXCLUDE REGEX
       "/(Fs|Stdio|Thread)\\.cppm$")
endif()

if(COMMONLIB_PLATFORM STREQUAL "nix")
  set(COMMONLIB_PLATFORM_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/platforms/nix.cpp")
  if(COMMONLIB_ENABLE_HOSTED)
    find_package(Threads REQUIRED)
    target_link_libraries(CommonLib PUBLIC Threads::Threads)
  endif()
elseif(COMMONLIB_PLATFORM STREQUAL "win")
  set(COMMONLIB_PLATFORM_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/platforms/win.cpp")
  if(COMMONLIB_ENABLE_HOSTED)
    target_link_libraries(CommonLib PUBLIC synchronization)
  endif()
elseif(COMMONLIB_PLATFORM STREQUAL "none")
  set(COMMONLIB_PLATFORM_SOURCE
      "${CMAKE_CURRENT_SOURCE_DIR}/platforms/none.cpp")
else()
  message(FATAL_ERROR "Unsupported COMMONLIB_PLATFORM: ${COMMONLIB_PLATFORM}")
endif()

target_sources(CommonLib PUBLIC FILE_SET cxx_modules TYPE CXX_MODULES FILES
                                ${COMMONLIB_MODULE_SOURCES})

target_sources(CommonLib PRIVATE "${COMMONLIB_PLATFORM_SOURCE}")

target_compile_options(CommonLib
                       PRIVATE $<$<COMPILE_LANGUAGE:CXX>:${CXX_COMPILER_FLAGS}>)
