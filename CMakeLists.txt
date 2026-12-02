cmake_minimum_required(VERSION 3.22)
project(Warlords1 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

include(CTest)
if(BUILD_TESTING AND CMAKE_SYSTEM_NAME STREQUAL "DOS" AND NOT CMAKE_CROSSCOMPILING_EMULATOR)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(CMAKE_CROSSCOMPILING_EMULATOR
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/run_dos_test.py")
endif()
add_subdirectory(src/modern/warlords1)
if(CMAKE_SYSTEM_NAME STREQUAL "DOS" AND CMAKE_GENERATOR MATCHES "^Ninja")
  # Watcom's Ninja rules do not report project headers to the build system.
  set(module_dir "${CMAKE_CURRENT_SOURCE_DIR}/src/modern/warlords1")
  file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${module_dir}/*.c")
  file(GLOB_RECURSE headers CONFIGURE_DEPENDS "${module_dir}/*.h")
  set_property(SOURCE ${sources} DIRECTORY "${module_dir}" APPEND PROPERTY OBJECT_DEPENDS "${headers}")
endif()
