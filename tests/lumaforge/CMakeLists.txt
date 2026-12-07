# Tests of LumaForge (REQ-CHAT-20261206-013): the model and service, the windows and the
# executable's start. The window tests need a display; CTest runs them under xvfb-run when it
# is installed, with a profile of their own (tests/support/ctest_private_profile.sh).
file(GLOB LUMAFORGE_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)

find_package(Qt6 REQUIRED COMPONENTS Test)
add_executable(resonant_lumaforge_tests ${LUMAFORGE_TEST_SOURCES})
set_target_properties(resonant_lumaforge_tests PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_link_libraries(resonant_lumaforge_tests PRIVATE resonant_lumaforge_app resonant_gtest Qt6::Test resonant_warnings)
target_compile_definitions(resonant_lumaforge_tests PRIVATE LUMAFORGE_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
# The generated ui_*.h headers of the windows the tests drive.
target_include_directories(resonant_lumaforge_tests PRIVATE ${CMAKE_BINARY_DIR}/src/lumaforge/resonant_lumaforge_app_autogen/include)
add_dependencies(resonant_lumaforge_tests lumaforge)
# The automation transport's tests (REQ-CHAT-20261206-020).
if(RESONANT_HAVE_AUTOMATION_API)
    target_link_libraries(resonant_lumaforge_tests PRIVATE resonant_lumaforge_automation)
    target_compile_definitions(resonant_lumaforge_tests PRIVATE LUMAFORGE_API_DESCRIPTORS="${CMAKE_BINARY_DIR}/src/automation_api/resonant_api.desc")
endif()

set(command $<TARGET_FILE:resonant_lumaforge_tests>)
find_program(LUMAFORGE_XVFB_RUN xvfb-run)
if(LUMAFORGE_XVFB_RUN)
    set(command ${LUMAFORGE_XVFB_RUN} -a -n 470 -s "-screen 0 1600x1000x24" ${command})
endif()
add_test(NAME resonant_lumaforge_tests COMMAND ${CMAKE_SOURCE_DIR}/tests/support/ctest_private_profile.sh resonant_lumaforge_tests ${command})
set_tests_properties(resonant_lumaforge_tests PROPERTIES TIMEOUT 900 ENVIRONMENT "LUMAFORGE_EXECUTABLE=$<TARGET_FILE:lumaforge>")
