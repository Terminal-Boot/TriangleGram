QT = core
CONFIG += console c++2a release
CONFIG -= debug debug_and_release app_bundle
TARGET = reputation_test
DEFINES += COMPILER_MSVC
QMAKE_CXXFLAGS += /utf-8 /FIbase/basic_types.h
INCLUDEPATH += $$PWD/../../SourceFiles $$PWD/../../lib_base $$PWD/../../lib_rpl $$PWD/../../ThirdParty/GSL/include
SOURCES = $$PWD/reputation_test.cpp $$PWD/../../SourceFiles/plengine/reputation.cpp
