# resonant_lumaforge_automation: LumaForge's automation transport (REQ-CHAT-20261206-020,
# ADR-000337 decision 4): LumaForgeService served through RESONANT's automation server
# (src/automation_api) with the contract proto/resonant/v1/lumaforge. No Qt. Built only when the
# automation API is (protobuf.pri).
include(../../../warnings.pri)
include(../../../protobuf.pri)

TEMPLATE = lib
TARGET = resonant_lumaforge_automation
CONFIG += staticlib
CONFIG -= qt

INCLUDEPATH += $$PWD $$PWD/../model $$PWD/../../automation_api $$PWD/../../core
QMAKE_CXXFLAGS += -isystem $$OUT_PWD/../../automation_api/generated $$RESONANT_PROTOBUF_CFLAGS
SOURCES += $$files($$PWD/*.cpp)
HEADERS += $$files($$PWD/*.h)
PRE_TARGETDEPS += $$OUT_PWD/../../automation_api/libresonant_automation_api.a
