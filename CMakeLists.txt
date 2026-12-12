cmake_minimum_required(VERSION 3.16)
project(superkof C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

option(SUPERKOF_SANITIZE "Build with the address and undefined-behaviour sanitizers" OFF)
if(SUPERKOF_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all)
  add_link_options(-fsanitize=address,undefined)
endif()

# Warnings are errors in project code only, never in third_party.
function(superkof_set_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /WX)
    target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
    if(CMAKE_C_COMPILER_ID STREQUAL GNU)
      # Messages are cut to fit their buffer on purpose.
      target_compile_options(${target} PRIVATE -Wno-format-truncation)
    endif()
  endif()
endfunction()

add_library(superkof_third_party STATIC third_party/stb/stb_image.c third_party/cjson/cJSON.c)
if(MSVC)
  target_compile_definitions(superkof_third_party PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
  target_link_libraries(superkof_third_party PUBLIC m)
endif()

file(GLOB shared_sources CONFIGURE_DEPENDS render/*.c game/*.c)
add_library(superkof_shared STATIC ${shared_sources})
target_include_directories(superkof_shared PUBLIC ${CMAKE_SOURCE_DIR})
target_link_libraries(superkof_shared PUBLIC superkof_third_party)
superkof_set_warnings(superkof_shared)

enable_testing()

function(superkof_add_test name)
  add_executable(${name} ${ARGN})
  target_link_libraries(${name} PRIVATE superkof_shared)
  superkof_set_warnings(${name})
  add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
endfunction()

superkof_add_test(test_palette tests/c/test_palette.c)
superkof_add_test(test_render tests/c/test_render.c)

# The loader tests use small asset folders written by a Python script; without Python they are left out.
find_package(Python3 3.11 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME make_fixtures
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/tools/make_fixture.py ${CMAKE_BINARY_DIR}/fixtures)
  set_tests_properties(make_fixtures PROPERTIES FIXTURES_SETUP asset_fixtures)
  superkof_add_test(test_assets tests/c/test_assets.c)
  set_tests_properties(test_assets PROPERTIES FIXTURES_REQUIRED asset_fixtures)
else()
  message(WARNING "Python 3.11 not found: the asset loader tests are left out")
endif()

add_executable(dump_tool tests/c/dump_tool.c)
target_link_libraries(dump_tool PRIVATE superkof_shared)
superkof_set_warnings(dump_tool)
