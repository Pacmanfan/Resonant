# Tests of the core library. They need no display and no OpenGL context.
file(GLOB RESONANT_CORE_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)

add_executable(resonant_core_tests ${RESONANT_CORE_TEST_SOURCES})
target_link_libraries(resonant_core_tests PRIVATE resonant_hardware resonant_core resonant_gtest resonant_warnings)
target_compile_definitions(resonant_core_tests PRIVATE RESONANT_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
if(TARGET resonant_automation_api)
    target_link_libraries(resonant_core_tests PRIVATE resonant_automation_api)
endif()

# CTest runs the core suite as shards that `ctest -j` runs side by side, as
# scripts/run_tests.py does with the qmake build: one process for every case
# took longer than the CMake verification may run (REQ-CHAT-20261202-006,
# ADR-000328). A shard is every n-th case (PROJECT_TEST_SHARD of the runner
# contract, tests/support/test_runner_contract.h). The case that
# scripts/test_manifest.json names load_sensitive runs alone afterwards
# (RUN_SERIAL), as in the qmake run; it still runs and must pass. Each test has
# a profile of its own (tests/support/ctest_private_profile.sh).
set(RESONANT_CORE_TEST_SHARDS 4 CACHE STRING "CTest shards of the core tests")
set(RESONANT_CORE_LOAD_SENSITIVE "FunctionalServices.AnAnalysisRunsAsAJobAndItsResultBecomesStaleWhenTheGeometryChanges")
set(resonant_profile ${CMAKE_SOURCE_DIR}/tests/support/ctest_private_profile.sh)
math(EXPR resonant_last_shard "${RESONANT_CORE_TEST_SHARDS} - 1")
foreach(shard RANGE ${resonant_last_shard})
    set(name resonant_core_tests_${shard})
    add_test(NAME ${name} COMMAND ${resonant_profile} ${name} $<TARGET_FILE:resonant_core_tests>
             --gtest_filter=-${RESONANT_CORE_LOAD_SENSITIVE})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "PROJECT_TEST_SHARD=${shard}/${RESONANT_CORE_TEST_SHARDS}"
                         TIMEOUT 1200)
endforeach()
add_test(NAME resonant_core_tests_load_sensitive
         COMMAND ${resonant_profile} resonant_core_tests_load_sensitive $<TARGET_FILE:resonant_core_tests>
                 --gtest_filter=${RESONANT_CORE_LOAD_SENSITIVE})
set_tests_properties(resonant_core_tests_load_sensitive PROPERTIES RUN_SERIAL TRUE TIMEOUT 600)
