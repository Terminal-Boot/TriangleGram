QT = core network
CONFIG += console c++17
equals(TRIANGLEGRAM_TEST_RELEASE, 1) {
    CONFIG -= debug
    CONFIG += release
} else {
    CONFIG += debug
}
CONFIG -= app_bundle debug_and_release
TARGET = qt_http_limits
SOURCES = $$PWD/qt_http_limits.cpp
