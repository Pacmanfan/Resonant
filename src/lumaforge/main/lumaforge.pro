# lumaforge: LumaForge's executable. It links the RESONANT core and rendering libraries and
# LumaForge's libraries, never the RESONANT application (ADR-000337, RES-LUMA-002).
include(../../../warnings.pri)

TEMPLATE = app
TARGET = lumaforge
QT = core gui widgets opengl openglwidgets

INCLUDEPATH += $$PWD/../app $$PWD/../model $$PWD/../.. $$PWD/../../core
SOURCES += $$PWD/main.cpp

LUMAFORGE_LIBS = $$OUT_PWD/../app/libresonant_lumaforge_app.a $$OUT_PWD/../model/libresonant_lumaforge_model.a \
    $$OUT_PWD/../../render/libresonant_render.a $$OUT_PWD/../../core/libresonant_core.a
LIBS += $$LUMAFORGE_LIBS
PRE_TARGETDEPS += $$LUMAFORGE_LIBS

isEmpty(PREFIX): PREFIX = /usr/local
target.path = $$PREFIX/bin
INSTALLS += target
