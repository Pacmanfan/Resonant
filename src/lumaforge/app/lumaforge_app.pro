# resonant_lumaforge_app: LumaForge's windows, pages and controllers as a library, so the tests
# drive the real user interface (ADR-000337). Qt Widgets with Designer forms; it uses the RESONANT
# core and rendering libraries and LumaForge's model, never the RESONANT application (src/app).
include(../../../warnings.pri)

TEMPLATE = lib
TARGET = resonant_lumaforge_app
CONFIG += staticlib
QT = core gui widgets opengl openglwidgets

INCLUDEPATH += $$PWD $$PWD/../model $$PWD/../../ $$PWD/../../core
SOURCES += $$files($$PWD/*.cpp)
HEADERS += $$files($$PWD/*.h)
FORMS += $$files($$PWD/forms/*.ui)
PRE_TARGETDEPS += $$OUT_PWD/../../core/libresonant_core.a $$OUT_PWD/../../render/libresonant_render.a \
    $$OUT_PWD/../model/libresonant_lumaforge_model.a
# Development builds find the example library and the guide in the source tree (LumaPaths).
DEFINES += LUMAFORGE_SOURCE_DIR=\\\"$$clean_path($$PWD/../../..)\\\"
