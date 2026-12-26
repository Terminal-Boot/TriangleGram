#include "jxl_p.h"
#include "heif_p.h"
#include <QBuffer>
#include <QCoreApplication>
#include <QFile>
#include <cstdio>
#include <stdexcept>

int checkNumber = 0;
void Check(bool value) {
    ++checkNumber;
    if (!value) throw std::runtime_error("Media limit regression");
}

class OversizedInput final : public QIODevice {
public:
    OversizedInput() { open(ReadOnly); }
    qint64 size() const override { return 65LL * 1024 * 1024; }
    qint64 reads = 0;
protected:
    qint64 readData(char *, qint64) override { ++reads; return -1; }
    qint64 writeData(const char *, qint64) override { return -1; }
};

int Run(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    Check(argc == 2);
    QImage source(32, 24, QImage::Format_ARGB32);
    source.fill(qRgba(20, 100, 170, 210));
    QByteArray encoded;
    QBuffer output(&encoded);
    Check(output.open(QIODevice::WriteOnly));
    QJpegXLHandler writer;
    writer.setDevice(&output);
    writer.setOption(QImageIOHandler::Quality, 100);
    Check(writer.write(source));
    QBuffer input(&encoded);
    Check(input.open(QIODevice::ReadOnly));
    QJpegXLHandler reader;
    reader.setDevice(&input);
    Check(reader.option(QImageIOHandler::Size).toSize() == source.size());
    QImage decoded;
    Check(reader.read(&decoded));
    Check(decoded.size() == source.size());
    Check(decoded.pixel(10, 10) == source.pixel(10, 10));
    for (const auto bytes : {QByteArray(), QByteArray("invalid"), encoded.left(8)}) {
        auto copy = bytes;
        QBuffer bad(&copy);
        Check(bad.open(QIODevice::ReadOnly));
        QJpegXLHandler handler;
        handler.setDevice(&bad);
        Check(!handler.read(&decoded));
    }
    OversizedInput oversizedJxl;
    QJpegXLHandler tooLargeJxl;
    tooLargeJxl.setDevice(&oversizedJxl);
    Check(!tooLargeJxl.read(&decoded));
    Check(oversizedJxl.reads == 0);
    OversizedInput oversizedHeif;
    HEIFHandler tooLargeHeif;
    tooLargeHeif.setDevice(&oversizedHeif);
    Check(!tooLargeHeif.option(QImageIOHandler::Size).isValid());
    Check(oversizedHeif.reads == 0);
    QFile fixture(QString::fromLocal8Bit(argv[1]));
    Check(fixture.open(QIODevice::ReadOnly));
    HEIFHandler heif;
    heif.setDevice(&fixture);
    const auto dimensions = heif.option(QImageIOHandler::Size).toSize();
    Check(dimensions == QSize(512, 512));
    Check(heif.read(&decoded));
    Check(decoded.size() == dimensions);
    std::puts("PASS native JPEG XL round trip, malformed input, pre-read size budgets and HEIF metadata/decode");
    return 0;
}

int main(int argc, char *argv[]) {
    try { return Run(argc, argv); }
    catch (const std::exception &e) { std::fprintf(stderr, "FAIL check %d: %s\n", checkNumber, e.what()); return 1; }
}
