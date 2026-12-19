cmake_minimum_required(VERSION 3.15...3.31)

set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CMAKE_CURRENT_SOURCE_DIR}/cmake/")
include(DynamicVersion)
dynamic_version(PROJECT_PREFIX priwo_ FALLBACK_VERSION 0.0.0)

project(
  priwo
  LANGUAGES CXX
  VERSION ${PROJECT_VERSION}
  DESCRIPTION "I/O for common pulsar/FRB data formats."
)

include(CPM)
include(Misc)
include(Colors)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(PRIWO_IS_TOP_LEVEL ON)
  include(ConfigSafeGuards)
else()
  set(PRIWO_IS_TOP_LEVEL OFF)
endif()

option(PRIWO_BUILD_TESTS "Build the priwo test suite." ${PRIWO_IS_TOP_LEVEL})

CPMAddPackage("gh:TheLartians/PackageProject.cmake@1.13.0")

add_library(${PROJECT_NAME} INTERFACE)
add_library(${PROJECT_NAME}::${PROJECT_NAME} ALIAS ${PROJECT_NAME})
target_compile_features(${PROJECT_NAME} INTERFACE cxx_std_17)
target_include_directories(
  ${PROJECT_NAME} INTERFACE $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
                            $<INSTALL_INTERFACE:include/${PROJECT_NAME}-${PROJECT_VERSION}>
)

string(TOLOWER ${PROJECT_NAME}/version.h VERSION_HEADER_LOCATION)
packageProject(
  NAME ${PROJECT_NAME}
  NAMESPACE ${PROJECT_NAME}
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMajorVersion
  BINARY_DIR ${PROJECT_BINARY_DIR}
  INCLUDE_DIR ${PROJECT_SOURCE_DIR}/include
  VERSION_HEADER "${VERSION_HEADER_LOCATION}"
  INCLUDE_DESTINATION include/${PROJECT_NAME}-${PROJECT_VERSION}
  ARCH_INDEPENDENT YES
)

if(PRIWO_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
