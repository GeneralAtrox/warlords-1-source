add_library(warlords1_core STATIC movement.c runtime.c)
target_include_directories(warlords1_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
if(UNIX)
    target_link_libraries(warlords1_core PUBLIC m)
endif()

if(BUILD_TESTING)
    add_executable(warlords1_verify tests/verify.c)
    target_link_libraries(warlords1_verify PRIVATE warlords1_core)
    add_test(NAME warlords1_core COMMAND warlords1_verify
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/dos-cases.tsv")
endif()
