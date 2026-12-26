include(database_vault.pro)
TARGET = trianglegram_database_test
CONFIG += c++2a
INCLUDEPATH += $$PWD/../../lib_base $$PWD/../../ThirdParty/GSL/include
SOURCES -= $$PWD/database_vault_test.cpp
SOURCES += $$PWD/trianglegram_database_test.cpp $$PWD/../../SourceFiles/trianglegram/data/trianglegram_database.cpp
