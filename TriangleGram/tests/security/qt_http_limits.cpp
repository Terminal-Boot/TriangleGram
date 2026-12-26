#include <QtCore/QCoreApplication>
#include <QtCore/QEventLoop>
#include <QtCore/QTimer>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkProxy>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>
#include <QtNetwork/QTcpServer>
#include <QtNetwork/QTcpSocket>
#include <cstdio>

bool Check(const char *name, const QByteArray &response, bool accepted) {
    QTcpServer server;
    if (!server.listen(QHostAddress::LocalHost, 0)) return false;
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&] {
        auto socket = server.nextPendingConnection();
        QObject::connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
            if (socket->property("sent").toBool()) {
                socket->readAll();
                return;
            }
            socket->readAll();
            socket->setProperty("sent", true);
            socket->write(response);
        });
    });
    QNetworkAccessManager manager;
    manager.setProxy(QNetworkProxy::NoProxy);
    auto reply = manager.get(QNetworkRequest(QUrl(QStringLiteral("http://127.0.0.1:%1/").arg(server.serverPort()))));
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool timedOut = false;
    QObject::connect(&timer, &QTimer::timeout, &loop, [&] { timedOut = true; loop.quit(); });
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    timer.start(5000);
    loop.exec();
    const auto ok = !timedOut && (accepted
        ? reply->error() == QNetworkReply::NoError && reply->readAll() == "OK"
        : reply->error() != QNetworkReply::NoError);
    std::printf("%s: %s (timeout=%d, error=%d)\n", name, ok ? "PASS" : "FAIL", timedOut, int(reply->error()));
    if (timedOut) reply->abort();
    delete reply;
    return ok;
}

QByteArray Header(int size) {
    const auto prefix = QByteArray("X-Fill: ");
    const auto suffix = QByteArray("\r\nContent-Length: 2\r\n\r\n");
    return prefix + QByteArray(size - prefix.size() - suffix.size(), 'a') + suffix;
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    constexpr auto limit = 256 * 1024 + 4;
    auto ok = true;
    ok &= Check("normal response", "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nOK", true);
    ok &= Check("long valid status", QByteArray("HTTP/1.1 200 ") + QByteArray(1024, 'a') + "\r\nContent-Length: 2\r\n\r\nOK", true);
    ok &= Check("unterminated status rejected", QByteArray("HTTP/1.1 200 ") + QByteArray(4096, 'a'), false);
    ok &= Check("terminated status rejected", QByteArray("HTTP/1.1 200 ") + QByteArray(4096, 'a') + "\r\nContent-Length: 2\r\n\r\nOK", false);
    ok &= Check("headers at limit accepted", QByteArray("HTTP/1.1 200 OK\r\n") + Header(limit) + "OK", true);
    ok &= Check("headers over limit rejected", QByteArray("HTTP/1.1 200 OK\r\n") + Header(limit + 1) + "OK", false);
    ok &= Check("unterminated header rejected", QByteArray("HTTP/1.1 200 OK\r\nX-Fill: ") + QByteArray(limit, 'a'), false);
    return ok ? 0 : 1;
}
