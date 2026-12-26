CPMAddPackage(
  NAME doctest
  GITHUB_REPOSITORY doctest/doctest
  VERSION 2.4.12
  OPTIONS "DOCTEST_NO_INSTALL ON"
)

# nlohmann/json, for reading the shared expected values; tests only.
CPMAddPackage(
  NAME nlohmann_json
  GITHUB_REPOSITORY nlohmann/json
  VERSION 3.11.3
  OPTIONS "JSON_BuildTests OFF" "JSON_Install OFF"
)

# The test data are shared with the Python and Rust priwo, and live in the
# Python priwo's tests/data. Set PRIWO_TEST_DATA (as a CMake or environment
# variable) to point elsewhere.
if(NOT DEFINED PRIWO_TEST_DATA)
  if(DEFINED ENV{PRIWO_TEST_DATA})
    # Forward slashes, so that a Windows path is not read as C escapes.
    file(TO_CMAKE_PATH "$ENV{PRIWO_TEST_DATA}" PRIWO_TEST_DATA)
  else()
    get_filename_component(
      PRIWO_TEST_DATA ${PROJECT_SOURCE_DIR}/../../py/priwo/tests/data ABSOLUTE
    )
  endif()
endif()
if(NOT EXISTS ${PRIWO_TEST_DATA}/expected)
  message(WARNING "No shared test data at ${PRIWO_TEST_DATA}: set PRIWO_TEST_DATA.")
endif()

file(GLOB PRIWO_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_*.cc)
add_executable(priwo_tests main.cc ${PRIWO_TEST_SOURCES})
target_link_libraries(priwo_tests PRIVATE priwo::priwo doctest::doctest nlohmann_json::nlohmann_json)
# DOCTEST_CONFIG_USE_STD_HEADERS: include the standard headers rather than
# forward-declaring std types, which recent MSVC rejects (C5285).
target_compile_definitions(
  priwo_tests PRIVATE PRIWO_TEST_DATA="${PRIWO_TEST_DATA}"
                      DOCTEST_CONFIG_USE_STD_HEADERS
)
# The library is C++17: build the tests as C++17 too, so that they check it
# (a compiler's default may be newer), and so that clangd and clang-tidy see
# the same standard.
set_target_properties(
  priwo_tests PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS NO
)
# The tests contain UTF-8 string literals (non-ASCII names and paths).
target_compile_options(priwo_tests PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

# Compile every public header in a translation unit of its own, to make sure
# that each one is self-contained.
file(GLOB_RECURSE PRIWO_HEADERS CONFIGURE_DEPENDS RELATIVE ${PROJECT_SOURCE_DIR}/include
     ${PROJECT_SOURCE_DIR}/include/priwo/*.h
)
set(PRIWO_HEADER_TUS)
foreach(header ${PRIWO_HEADERS})
  string(MAKE_C_IDENTIFIER ${header} name)
  set(tu ${CMAKE_CURRENT_BINARY_DIR}/selfcontained/${name}.cc)
  file(CONFIGURE OUTPUT ${tu} CONTENT "#include <${header}>\n")
  list(APPEND PRIWO_HEADER_TUS ${tu})
endforeach()
add_library(priwo_headers_selfcontained OBJECT ${PRIWO_HEADER_TUS})
target_link_libraries(priwo_headers_selfcontained PRIVATE priwo::priwo)
set_target_properties(
  priwo_headers_selfcontained PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
                                         CXX_EXTENSIONS NO
)
add_dependencies(priwo_tests priwo_headers_selfcontained)

include(${doctest_SOURCE_DIR}/scripts/cmake/doctest.cmake)
doctest_discover_tests(priwo_tests WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
