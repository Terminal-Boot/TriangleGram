from pathlib import Path
import argparse
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--qmake', type=Path, required=True)
parser.add_argument('--jom', type=Path, required=True)
parser.add_argument('--scratch', type=Path, required=True)
args = parser.parse_args()
source = (Path(__file__).resolve().parents[2] / 'SourceFiles/mtproto/connection_http.cpp').read_text()
start = source.index('bool HttpConnection::collectResponse(')
end = source.index('\nmtpBuffer HttpConnection::handleResponse', start)
code = r'''
#include <QtCore/QCoreApplication>
#include <QtCore/QHash>
#include <QtCore/QSet>
#include <QtNetwork/QNetworkReply>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using mtpPrime = uint32_t;
constexpr auto kErrorCodeOther = -500;
void Check(bool value) { if (!value) std::abort(); }
class HttpConnection {
public:
    QSet<QNetworkReply*> _requests;
    QHash<QNetworkReply*, QByteArray> _responses;
    int errors = 0;
    void error(int code) { Check(code == kErrorCodeOther); ++errors; }
    bool collectResponse(QNetworkReply *reply);
};
class Reply final : public QNetworkReply {
public:
    Reply(qint64 size) : remaining(size) { open(ReadOnly); }
    bool isSequential() const override { return true; }
    qint64 bytesAvailable() const override { return remaining + QIODevice::bytesAvailable(); }
    void abort() override { aborted = true; }
    qint64 remaining;
    bool aborted = false;
protected:
    qint64 readData(char *data, qint64 size) override {
        const auto count = std::min(size, remaining);
        std::memset(data, 'x', size_t(count));
        remaining -= count;
        return count;
    }
};
'''
code += source[start:end]
code += r'''
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    constexpr qint64 limit = 64 * 1024 * 1024;
    for (const auto size : {qint64(0), qint64(65537), limit - 1, limit, limit + 1}) {
        Reply reply(size);
        HttpConnection connection;
        connection._requests.insert(&reply);
        connection._responses.insert(&reply, {});
        const auto accepted = connection.collectResponse(&reply);
        Check(accepted == (size < limit));
        Check(reply.aborted == !accepted);
        Check(connection.errors == (accepted ? 0 : 1));
        if (accepted) Check(connection._responses.value(&reply).size() == size);
        else Check(!connection._requests.contains(&reply) && !connection._responses.contains(&reply));
        if (!accepted) Check(!connection.collectResponse(&reply) && connection.errors == 1);
    }
    std::puts("PASS actual MTProto HTTP accumulator: chunking, strict 64 MiB limit, cancellation and repeated callback");
}
'''
scratch = Path(tempfile.mkdtemp(prefix='http-body-limits-', dir=args.scratch))
(scratch / 'test.cpp').write_text(code)
(scratch / 'test.pro').write_text('QT = core network\nCONFIG += console c++17 release\nCONFIG -= app_bundle debug_and_release debug\nTARGET = body_test\nSOURCES = test.cpp\n')
subprocess.run([str(args.qmake), 'test.pro'], cwd=scratch, check=True)
subprocess.run([str(args.jom), '/J', '2'], cwd=scratch, check=True)
subprocess.run([str(scratch / 'body_test.exe')], cwd=scratch, check=True, timeout=30)
