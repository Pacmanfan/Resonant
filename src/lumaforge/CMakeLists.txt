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

add_executable(lumaforge ${CMAKE_CURRENT_SOURCE_DIR}/main/main.cpp)
target_link_libraries(lumaforge PRIVATE resonant_lumaforge_app resonant_warnings)
if(NOT RESONANT_BUNDLE_LAYOUT)
    # The Linux bundle of LumaForge is its own release step (LumaForge phase 8).
    install(TARGETS lumaforge RUNTIME DESTINATION bin)
    install(DIRECTORY ${CMAKE_SOURCE_DIR}/examples/lumaforge/ DESTINATION share/lumaforge/examples)
    install(DIRECTORY ${CMAKE_SOURCE_DIR}/docs/lumaforge/ DESTINATION share/lumaforge/docs)
endif()
