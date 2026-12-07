# Tests of LumaForge: its model and service, its windows, and that its executable starts on its
# own (REQ-CHAT-20261206-013). The window tests need a display (run them under xvfb-run).
include(../../warnings.pri)

TEMPLATE = app
TARGET = resonant_lumaforge_tests
CONFIG += console
CONFIG -= app_bundle
QT = core gui widgets opengl openglwidgets testlib

INCLUDEPATH += $$PWD/../../src/lumaforge/app $$PWD/../../src/lumaforge/model $$PWD/../../src $$PWD/../../src/core
# LumaForge's generated ui_*.h headers.
INCLUDEPATH += $$OUT_PWD/../../src/lumaforge/app
QMAKE_CXXFLAGS += -isystem $$PWD/../../third_party/googletest/include
SOURCES += $$files($$PWD/*.cpp)
HEADERS += $$PWD/../support/test_runner_contract.h

LUMAFORGE_TEST_LIBS = $$OUT_PWD/../../src/lumaforge/app/libresonant_lumaforge_app.a \
    $$OUT_PWD/../../src/lumaforge/model/libresonant_lumaforge_model.a $$OUT_PWD/../../src/render/libresonant_render.a \
    $$OUT_PWD/../../src/core/libresonant_core.a $$OUT_PWD/../../third_party/libresonant_gtest.a
LIBS += $$LUMAFORGE_TEST_LIBS
PRE_TARGETDEPS += $$LUMAFORGE_TEST_LIBS

# The automation transport's tests, when the automation API is built (REQ-CHAT-20261206-020).
include(../../protobuf.pri)
equals(RESONANT_AUTOMATION_API, 1) {
    DEFINES += RESONANT_HAVE_AUTOMATION_API
    INCLUDEPATH += $$PWD/../../src/lumaforge/automation $$PWD/../../src/automation_api
    QMAKE_CXXFLAGS += -isystem $$OUT_PWD/../../src/automation_api/generated $$RESONANT_PROTOBUF_CFLAGS
    LUMAFORGE_API_LIBS = $$OUT_PWD/../../src/lumaforge/automation/libresonant_lumaforge_automation.a \
        $$OUT_PWD/../../src/automation_api/libresonant_automation_api.a
    LIBS = $$LUMAFORGE_API_LIBS $$LIBS $$RESONANT_PROTOBUF_LIBS
    PRE_TARGETDEPS += $$LUMAFORGE_API_LIBS
    DEFINES += LUMAFORGE_API_DESCRIPTORS=\\\"$$OUT_PWD/../../src/automation_api/resonant_api.desc\\\"
}

DEFINES += LUMAFORGE_SOURCE_DIR=\\\"$$clean_path($$PWD/../..)\\\"
