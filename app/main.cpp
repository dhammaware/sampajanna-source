// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Sampajañña: ứng dụng sức khoẻ máy, gắn vào DhammaWare Hub.
//   sampajanna                    mở cửa sổ
//   sampajanna --trang ung-dung   mở thẳng trang (tong-quan, pin, ung-dung, cau-hinh, nhac-viec); Hub dùng
//   sampajanna --nen              chạy nền, không mở cửa sổ (khởi động cùng máy)
// Chỉ chạy một bản: lần mở sau báo cho bản đang chạy qua kênh cục bộ trong máy (QLocalServer,
// ống có tên trên Windows, socket tệp trên macOS/Linux), không qua mạng.
#include "mainwindow.h"
#include "sampajanna/hub.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QLocalServer>
#include <QLocalSocket>
#include <QSessionManager>
#include <QSettings>
#include <QSystemTrayIcon>

int main(int argc, char** argv) {
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    // Qt 5 (bản dựng cho Windows 7, macOS 10.13): bật thu phóng theo màn hình độ phân giải cao.
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif
    QApplication app(argc, argv);
    QApplication::setOrganizationName("DhammaWare");
    QApplication::setOrganizationDomain("dhammaware.org");
    QApplication::setApplicationName("Sampajanna");
    QApplication::setApplicationDisplayName(QString::fromUtf8("Sampajañña"));
    QApplication::setApplicationVersion(QStringLiteral(SJ_VERSION));
    QApplication::setQuitOnLastWindowClosed(false);

    QCommandLineParser p;
    p.addHelpOption();
    p.addVersionOption();
    QCommandLineOption page("trang", "tong-quan | pin | ung-dung | cau-hinh | nhac-viec", "trang");
    QCommandLineOption bg("nen", "background");
    p.addOption(page); p.addOption(bg);
    p.process(app);

    const QString key = QStringLiteral("dhammaware-sampajanna-") + qEnvironmentVariable(
#ifdef _WIN32
        "USERNAME"
#else
        "USER"
#endif
    );
    {
        QLocalSocket s;
        s.connectToServer(key);
        if (s.waitForConnected(300)) {   // đã có bản đang chạy: nhờ nó mở cửa sổ rồi thoát
            const QByteArray msg = p.isSet(bg) ? QByteArray("nen") : ("mo " + p.value(page).toUtf8());
            s.write(msg + "\n"); s.waitForBytesWritten(300);
            return 0;
        }
    }

    sj::MainWindow w;
    QLocalServer server;
    QLocalServer::removeServer(key);
    server.setSocketOptions(QLocalServer::UserAccessOption);
    server.listen(key);
    QObject::connect(&server, &QLocalServer::newConnection, &w, [&] {
        while (QLocalSocket* c = server.nextPendingConnection()) {
            QObject::connect(c, &QLocalSocket::readyRead, &w, [&w, c] {
                const QString line = QString::fromUtf8(c->readLine()).trimmed();
                if (line.startsWith("mo")) {
                    w.openPage(line.mid(3));
                    w.showNormal(); w.raise(); w.activateWindow();
                }
                c->disconnectFromServer();
            });
            QObject::connect(c, &QLocalSocket::disconnected, c, &QObject::deleteLater);
        }
    });

    if (p.isSet(page)) w.openPage(p.value(page));
    if (!p.isSet(bg)) w.show();

    // Máy tắt hay đăng xuất cũng là thoát êm, không tính là máy sập vì pin.
    QObject::connect(&app, &QGuiApplication::commitDataRequest, [](QSessionManager&) { QSettings().setValue("cleanExit", true); });
    // Không có Hub và không có khay thì đóng cửa sổ là thoát; có một trong hai thì tiếp tục theo dõi ở nền.
    QObject::connect(&app, &QApplication::lastWindowClosed, &app, [&] {
        if (!sj::hubInstalled() && !QSystemTrayIcon::isSystemTrayAvailable()) app.quit();
    });
    return app.exec();
}
