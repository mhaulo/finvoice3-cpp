TEMPLATE = app
CONFIG -= qt
CONFIG -= app_bundle
CONFIG += console

CONFIG += c++17
include(../config/sanitizers.pri)
SOURCES = main.cpp \
        support/invoicefixtures.cpp \
        support/xmlhelpers.cpp \
        tst_lifecycle.cpp \
        tst_schema_boundaries.cpp \
        tst_schema_mapping.cpp \
        tst_schema_regressions.cpp \
        tst_schema_validation.cpp \
        tst_serialization.cpp \
        tst_tags.cpp \
        tst_test_support.cpp \
        tst_version.cpp

HEADERS += support/catch.h \
        support/invoicefixtures.h \
        support/xmlhelpers.h

# Embed the authoritative schema's absolute source path in a generated header.
# Tests can then run from any working directory, including a shadow build.
FINVOICE_SCHEMA_PATH = $$clean_path($$PWD/../lib/Finvoice3.0.xsd)
test_config.input = $$PWD/support/test_config.h.in
test_config.output = $$OUT_PWD/test_config.h
QMAKE_SUBSTITUTES += test_config
INCLUDEPATH += $$OUT_PWD

include(catch-common.pri)

#win32:CONFIG(release, debug|release): LIBS += -L$$OUT_PWD/../lib/release -lfinvoice3
#else:win32:CONFIG(debug, debug|release): LIBS += -L$$OUT_PWD/../lib/debug -lfinvoice3
#else:unix: LIBS += -L$$OUT_PWD/../lib -lfinvoice3

unix: LIBS += $$OUT_PWD/../lib/libfinvoice3.a
win32: LIBS += $$OUT_PWD/../lib/finvoice3.lib

INCLUDEPATH += $$PWD/../lib
DEPENDPATH += $$PWD/../lib

unix: CONFIG += link_pkgconfig
unix: PKGCONFIG += libxml++-2.6

DISTFILES += \
    README.md \
    run_matrix.py \
    test_run_matrix.py \
    support/test_config.h.in
