CPMAddPackage(
  NAME doctest
  GITHUB_REPOSITORY doctest/doctest
  VERSION 2.4.12
  OPTIONS "DOCTEST_NO_INSTALL ON"
)

file(GLOB PRIWO_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_*.cc)
add_executable(priwo_tests main.cc ${PRIWO_TEST_SOURCES})
target_link_libraries(priwo_tests PRIVATE priwo::priwo doctest::doctest)
# DOCTEST_CONFIG_USE_STD_HEADERS: include the standard headers rather than
# forward-declaring std types, which recent MSVC rejects (C5285).
target_compile_definitions(
  priwo_tests PRIVATE PRIWO_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data"
                      DOCTEST_CONFIG_USE_STD_HEADERS
)
set_target_properties(priwo_tests PROPERTIES CXX_EXTENSIONS NO)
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
add_dependencies(priwo_tests priwo_headers_selfcontained)

include(${doctest_SOURCE_DIR}/scripts/cmake/doctest.cmake)
doctest_discover_tests(priwo_tests WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
