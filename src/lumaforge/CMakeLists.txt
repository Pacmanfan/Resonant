# LumaForge, the standalone computational-optics application (ADR-000337): its model library
# (no Qt), its windows as a library (Qt Widgets, Designer forms) and its executable. It uses the
# RESONANT core and rendering libraries, never the RESONANT application (src/app).

# resonant_lumaforge_model: projects, the package, the guided workflow, the example catalogue,
# the preferences and LumaForgeService.
file(GLOB LUMAFORGE_MODEL_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/model/*.cpp)
file(GLOB LUMAFORGE_MODEL_HEADERS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/model/*.h)
add_library(resonant_lumaforge_model STATIC ${LUMAFORGE_MODEL_SOURCES} ${LUMAFORGE_MODEL_HEADERS})
set_target_properties(resonant_lumaforge_model PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(resonant_lumaforge_model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/model)
target_link_libraries(resonant_lumaforge_model PUBLIC resonant_core PRIVATE resonant_warnings)

# resonant_lumaforge_app: the windows, pages and controllers, so the tests drive the real interface.
file(GLOB LUMAFORGE_APP_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/app/*.cpp)
file(GLOB LUMAFORGE_APP_HEADERS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/app/*.h)
file(GLOB LUMAFORGE_APP_FORMS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/app/forms/*.ui)
add_library(resonant_lumaforge_app STATIC ${LUMAFORGE_APP_SOURCES} ${LUMAFORGE_APP_HEADERS} ${LUMAFORGE_APP_FORMS})
set_target_properties(resonant_lumaforge_app PROPERTIES AUTOUIC_SEARCH_PATHS ${CMAKE_CURRENT_SOURCE_DIR}/app/forms)
target_include_directories(resonant_lumaforge_app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/app)
# Development builds find the example library and the guide in the source tree (LumaPaths).
if(NOT RESONANT_BUNDLE_LAYOUT)
    target_compile_definitions(resonant_lumaforge_app PRIVATE LUMAFORGE_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
endif()
target_link_libraries(resonant_lumaforge_app
    PUBLIC resonant_lumaforge_model resonant_render resonant_core Qt6::Widgets Qt6::OpenGLWidgets
    PRIVATE resonant_warnings)

# resonant_lumaforge_automation: LumaForgeService through RESONANT's automation server
# (REQ-CHAT-20261206-020), when the automation API is built.
if(RESONANT_HAVE_AUTOMATION_API)
    file(GLOB LUMAFORGE_AUTOMATION_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/automation/*.cpp)
    file(GLOB LUMAFORGE_AUTOMATION_HEADERS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/automation/*.h)
    add_library(resonant_lumaforge_automation STATIC ${LUMAFORGE_AUTOMATION_SOURCES} ${LUMAFORGE_AUTOMATION_HEADERS})
    set_target_properties(resonant_lumaforge_automation PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    target_include_directories(resonant_lumaforge_automation PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/automation)
    target_link_libraries(resonant_lumaforge_automation PUBLIC resonant_lumaforge_model resonant_automation_api PRIVATE resonant_warnings)
endif()

add_executable(lumaforge ${CMAKE_CURRENT_SOURCE_DIR}/main/main.cpp)
target_link_libraries(lumaforge PRIVATE resonant_lumaforge_app resonant_warnings)
if(RESONANT_HAVE_AUTOMATION_API)
    target_link_libraries(lumaforge PRIVATE resonant_lumaforge_automation)
endif()
# Installed and in the Linux bundle alike (RES-LUMA-023, REQ-CHAT-20261206-020): bin/lumaforge finds
# its examples and its guide in ../share/lumaforge (LumaPaths); the bundle's ./lumaforge launcher
# starts it.
install(TARGETS lumaforge RUNTIME DESTINATION bin)
install(DIRECTORY ${CMAKE_SOURCE_DIR}/examples/lumaforge/ DESTINATION share/lumaforge/examples)
install(DIRECTORY ${CMAKE_SOURCE_DIR}/examples/lumaforge-demos/ DESTINATION share/lumaforge/demos)
install(DIRECTORY ${CMAKE_SOURCE_DIR}/docs/lumaforge/ DESTINATION share/lumaforge/docs)
