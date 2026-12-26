QT = core
CONFIG += console c++17
CONFIG -= app_bundle debug_and_release
TARGET = database_vault_test
isEmpty(TRIANGLEGRAM_LIBRARIES): error(Set TRIANGLEGRAM_LIBRARIES to the native dependency directory)
INCLUDEPATH += $$PWD/../../SourceFiles $$TRIANGLEGRAM_LIBRARIES/openssl3/include
SOURCES = $$PWD/database_vault_test.cpp $$PWD/../../SourceFiles/trianglegram/data/database_vault.cpp $$PWD/../../SourceFiles/trianglegram/libs/sqlite/sqlite3.c
DEFINES += SQLITE_HAS_CODEC SQLITE_TEMP_STORE=3 SQLITE_THREADSAFE=1 SQLITE_EXTRA_INIT=sqlcipher_extra_init SQLITE_EXTRA_SHUTDOWN=sqlcipher_extra_shutdown SQLCIPHER_CRYPTO_OPENSSL SQLCIPHER_OMIT_DEFAULT_LOGGING
equals(TRIANGLEGRAM_TEST_RELEASE, 1) {
    CONFIG -= debug
    CONFIG += release
    LIBS += $$TRIANGLEGRAM_LIBRARIES/openssl3/out/libcrypto.lib
} else {
    CONFIG += debug
    LIBS += $$TRIANGLEGRAM_LIBRARIES/openssl3/out.dbg/libcrypto.lib
}
LIBS += -lws2_32 -lgdi32 -ladvapi32 -lcrypt32 -luser32
