# resonant_lumaforge_model: LumaForge's application model - projects, the package, the guided
# workflow's state, the example catalogue, preferences and LumaForgeService. No Qt, no OpenGL
# (ADR-000337): it uses the RESONANT core (the shared optical engine, the archive, serialization).
include(../../../warnings.pri)

TEMPLATE = lib
TARGET = resonant_lumaforge_model
CONFIG += staticlib
CONFIG -= qt

INCLUDEPATH += $$PWD $$PWD/../../core
SOURCES += $$files($$PWD/*.cpp)
HEADERS += $$files($$PWD/*.h)
PRE_TARGETDEPS += $$OUT_PWD/../../core/libresonant_core.a
