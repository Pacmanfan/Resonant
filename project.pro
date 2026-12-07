# Resonant - qmake build. The same targets are built by CMake (CMakeLists.txt).
# Each project collects its sources by globbing its directory, so re-run
# qmake after adding or removing a source file.
TEMPLATE = subdirs

SUBDIRS = gtest core hardware render app main help core_tests app_tests

gtest.file = third_party/gt_library.pro
core.file = src/core/core.pro
hardware.file = src/hardware/hardware.pro
render.file = src/render/render.pro
app.file = src/app/app.pro
main.file = src/main/main.pro
core_tests.file = tests/core/core_tests.pro
app_tests.file = tests/app/app_tests.pro
# The in-app help (HTML, navigation, search index) and the installed data.
help.file = help/help.pro

# Build order: make builds a sub-project only after the ones in its depends,
# so each sub-project names every sub-project whose library or generated
# headers it uses (tools/check_layering.py checks it). The optional
# sub-projects below extend these lists with +=; set them here, before those
# blocks, because a later plain = would drop what the blocks added and a
# parallel make could link a test program against a library still being
# written (REQ-CHAT-20261202-001).
hardware.depends = core
render.depends = core
app.depends = core hardware render
main.depends = core hardware render app
core_tests.depends = core hardware gtest help
app_tests.depends = core hardware render app gtest help

# LumaForge, the standalone computational-optics application (ADR-000337): its model library,
# its windows, its executable and its tests. It uses the core and the rendering library, never
# the RESONANT application.
SUBDIRS += lumaforge_model lumaforge_app lumaforge lumaforge_tests
lumaforge_model.file = src/lumaforge/model/lumaforge_model.pro
lumaforge_app.file = src/lumaforge/app/lumaforge_app.pro
lumaforge.file = src/lumaforge/main/lumaforge.pro
lumaforge_tests.file = tests/lumaforge/lumaforge_tests.pro
lumaforge_model.depends = core
lumaforge_app.depends = core render lumaforge_model
lumaforge.depends = core render lumaforge_model lumaforge_app
lumaforge_tests.depends = core render lumaforge_model lumaforge_app lumaforge gtest

# The automation API (Protocol Buffers adapter, local endpoint, headless host),
# when protoc and libprotobuf are found (protobuf.pri). The application, its
# executable and both test programs link the adapter.
include(protobuf.pri)
equals(RESONANT_AUTOMATION_API, 1) {
    SUBDIRS += automation_api automation_host
    automation_api.file = src/automation_api/automation_api.pro
    automation_api.depends = core
    automation_host.file = src/automation_host/automation_host.pro
    automation_host.depends = core automation_api
    app.depends += automation_api
    main.depends += automation_api
    core_tests.depends += automation_api
    app_tests.depends += automation_api
    # LumaForge's automation transport (REQ-CHAT-20261206-020): its executable and tests link it.
    SUBDIRS += lumaforge_automation
    lumaforge_automation.file = src/lumaforge/automation/lumaforge_automation.pro
    lumaforge_automation.depends = core lumaforge_model automation_api
    lumaforge.depends += lumaforge_automation
    lumaforge_tests.depends += lumaforge_automation
}

# The Python API module, when Python and pybind11 are found (python.pri).
include(python.pri)
equals(RESONANT_PYTHON, 1) {
    SUBDIRS += python
    python.file = src/python/python.pro
    python.depends = core
    equals(RESONANT_AUTOMATION_API, 1): python.depends += automation_api
}
