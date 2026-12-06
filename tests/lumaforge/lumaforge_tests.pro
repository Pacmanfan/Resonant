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

DEFINES += LUMAFORGE_SOURCE_DIR=\\\"$$clean_path($$PWD/../..)\\\"
