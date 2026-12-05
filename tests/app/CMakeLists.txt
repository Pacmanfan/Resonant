# Tests of the rendering library and the application. They need a display
# with OpenGL 4.5 Core; without one, run them under xvfb-run.
file(GLOB RESONANT_APP_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)

find_package(Qt6 REQUIRED COMPONENTS Test)
add_executable(resonant_app_tests ${RESONANT_APP_TEST_SOURCES})
set_target_properties(resonant_app_tests PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_link_libraries(resonant_app_tests PRIVATE resonant_app resonant_gtest Qt6::Test resonant_warnings)
target_compile_definitions(resonant_app_tests PRIVATE RESONANT_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# CTest runs the application tests as the qmake run of scripts/run_tests.py
# groups them (scripts/test_manifest.json, REQ-CHAT-20261202-006, ADR-000328),
# so that `ctest -j` finishes inside the CMake verification's time:
#   gui         every case but the demonstration suites, in shards
#               (PROJECT_TEST_SHARD of tests/support/test_runner_contract.h);
#   demos_bell  the cases that share the struck bell's calculation through the
#               session's result cache (the manifest's "together" set): one
#               process, so the calculation is made once;
#   demos       the other demonstration cases, in shards;
#   load_sensitive  the case the manifest names load_sensitive, alone
#               afterwards (RUN_SERIAL); it still runs and must pass.
# Under xvfb-run every test starts its display search in a range of its own,
# so tests started together never race for one display. Each test has a
# profile of its own (tests/support/ctest_private_profile.sh).
set(RESONANT_APP_GUI_SHARDS 2 CACHE STRING "CTest shards of the application tests outside the demonstrations")
set(RESONANT_APP_DEMO_SHARDS 2 CACHE STRING "CTest shards of the demonstration tests outside the struck bell's set")
set(RESONANT_APP_LOAD_SENSITIVE "PythonUiTest.ALongScriptIsInterruptedAndNeverBlocksTheInterface")
set(RESONANT_APP_BELL_SET "ElectricBellDemo.*:DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults/demo_i_*")
set(resonant_profile ${CMAKE_SOURCE_DIR}/tests/support/ctest_private_profile.sh)
find_program(RESONANT_XVFB_RUN xvfb-run)
set(resonant_display 400)
# resonant_app_test(<name> <gtest filter> [<shard>/<count>] [SERIAL])
function(resonant_app_test name filter)
    set(command $<TARGET_FILE:resonant_app_tests> --gtest_filter=${filter})
    if(RESONANT_XVFB_RUN)
        set(command ${RESONANT_XVFB_RUN} -a -n ${resonant_display} -s "-screen 0 1600x1000x24" ${command})
        math(EXPR next "${resonant_display} + 10")
        set(resonant_display ${next} PARENT_SCOPE)
    endif()
    add_test(NAME ${name} COMMAND ${resonant_profile} ${name} ${command})
    set_tests_properties(${name} PROPERTIES TIMEOUT 1200)
    if(ARGC GREATER 2 AND NOT "${ARGV2}" STREQUAL "SERIAL")
        set_tests_properties(${name} PROPERTIES ENVIRONMENT "PROJECT_TEST_SHARD=${ARGV2}")
    endif()
    if("SERIAL" IN_LIST ARGN)
        set_tests_properties(${name} PROPERTIES RUN_SERIAL TRUE TIMEOUT 600)
    endif()
endfunction()

math(EXPR resonant_last "${RESONANT_APP_GUI_SHARDS} - 1")
foreach(shard RANGE ${resonant_last})
    resonant_app_test(resonant_app_tests_gui_${shard}
                      "-DemoStudioTest.*:ElectricBellDemo.*:${RESONANT_APP_LOAD_SENSITIVE}"
                      "${shard}/${RESONANT_APP_GUI_SHARDS}")
endforeach()
resonant_app_test(resonant_app_tests_demos_bell "${RESONANT_APP_BELL_SET}")
math(EXPR resonant_last "${RESONANT_APP_DEMO_SHARDS} - 1")
foreach(shard RANGE ${resonant_last})
    resonant_app_test(resonant_app_tests_demos_${shard}
                      "DemoStudioTest.*-DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults/demo_i_*"
                      "${shard}/${RESONANT_APP_DEMO_SHARDS}")
endforeach()
resonant_app_test(resonant_app_tests_load_sensitive "${RESONANT_APP_LOAD_SENSITIVE}" SERIAL)
