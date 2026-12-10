// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Sampajañña: ứng dụng sức khoẻ máy, gắn vào DhammaWare Hub.
//   sampajanna                    mở cửa sổ
//   sampajanna --trang may       mở thẳng trang (tong-quan, may, pin, canh-bao, cai-dat; còn nhận ung-dung, nhac-viec, cau-hinh); Hub dùng
//   sampajanna --nen              chạy nền, không mở cửa sổ (khởi động cùng máy)
//   sampajanna --throttle-test    thử tay "Giảm tải": hạ mức CPU, hiện số đọc lại, trả về khi đóng khung
// Chỉ chạy một bản: lần mở sau báo cho bản đang chạy qua kênh cục bộ trong máy (QLocalServer,
// ống có tên trên Windows, socket tệp trên macOS/Linux), không qua mạng.
#include "mainwindow.h"
#include "sampajanna/power.h"
#include "throttle.h"
#include "sampajanna/hub.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMessageBox>
#include <QSessionManager>
#include <QSettings>
#include <map>
#include <string>
#include "sampajanna/migrate.h"
#include "sampajanna/clock.h"
#include "sampajanna/starthidden.h"
#include "sampajanna/paths.h"
#include <QSystemTrayIcon>
#include <QTimer>

int main(int argc, char** argv) {
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    // Qt 5 (bản dựng cho Windows 7, macOS 10.13): bật thu phóng theo màn hình độ phân giải cao.
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif
    QApplication app(argc, argv);
#if defined(__APPLE__)
    // Trên Mac, phép kern của phông hệ thống có thể làm mất khoảng trắng sau dấu phẩy và dấu chấm
    // (ảnh Sư 08/12/2026). Tắt kern cho phông mặc định; chưa kiểm được trên Mac thật.
    {
        QFont appFont = QApplication::font();
        appFont.setKerning(false);
        QApplication::setFont(appFont);
    }
#endif
    QApplication::setOrganizationName("DhammaWare");
    QApplication::setOrganizationDomain("dhammaware.org");
    QApplication::setApplicationName("Sampajanna");
    QApplication::setApplicationDisplayName(QString::fromUtf8("Sampajañña"));
    QApplication::setApplicationVersion(QStringLiteral(SJ_VERSION));
    QApplication::setQuitOnLastWindowClosed(false);

    // Di cư một lần từ QSettings sang cau-hinh.ini và may.ini (không đụng QSettings gốc, bản cũ vẫn chạy được).
    {
        std::map<std::string, std::string> legacy;
        QSettings old;
        for (const QString& k : old.allKeys()) legacy[k.toStdString()] = old.value(k).toString().toStdString();
        sj::migrateLegacyAtStartup(sj::dataDir(), legacy);
    }

    QCommandLineParser p;
    p.addHelpOption();
    p.addVersionOption();
    QCommandLineOption page("trang", "tong-quan | may | pin | canh-bao | cai-dat (bí danh cũ: ung-dung, nhac-viec, cau-hinh)", "trang");
    QCommandLineOption bg("nen", "background");
    QCommandLineOption throttleTest("throttle-test", "thử giảm tải rồi trả lại");
    p.addOption(page); p.addOption(bg); p.addOption(throttleTest);
    // Không dùng p.process(): gặp tham số lạ nó in lỗi rồi thoát ngay. Khi mở bằng Finder, Launchpad
    // hay Dock, macOS có thể thêm tham số riêng (như -psn_0_12345), làm ứng dụng tắt trước khi hiện
    // cửa sổ. Vì vậy bỏ qua mọi tham số lạ.
    QStringList args;
    for (const QString& a : app.arguments())
        if (!a.startsWith(QLatin1String("-psn"))) args << a;
    p.parse(args);
    if (p.isSet(QStringLiteral("help"))) p.showHelp(0);
    if (p.isSet(QStringLiteral("version"))) p.showVersion();

    if (p.isSet(throttleTest)) {
        auto read = [] {
            sj::power::CpuLimit l;
            return sj::power::readCpuLimit(l) ? QString::fromUtf8("cắm sạc %1%, pin %2%").arg(l.ac).arg(l.dc) : QString::fromUtf8("không đọc được");
        };
        const QString before = read();
        const bool ok = sj::throttleStart();
        QMessageBox::information(nullptr, QString::fromUtf8("Thử Giảm tải"),
            QString::fromUtf8("Trước: %1\nĐang giảm: %2\n%3\n\nBấm OK để trả lại.").arg(before, read(), QString::fromUtf8(ok ? "Đã hạ." : "KHÔNG hạ được.")));
        const bool back = sj::throttleRestore();
        QMessageBox::information(nullptr, QString::fromUtf8("Thử Giảm tải"),
            QString::fromUtf8("Sau khi trả: %1\n%2").arg(read(), QString::fromUtf8(back ? "Xong." : "KHÔNG trả được.")));
        return ok && back ? 0 : 1;
    }

    // Ở nền khi có --nen, hoặc khi máy vừa khởi động mà ứng dụng được mở không kèm tham số (mục đăng nhập tự thêm).
    const sj::SystemClock clock;
    const bool hidden = sj::startHidden(p.isSet(bg), p.isSet(page), clock.nowUnix(), clock.bootTime());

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
            const QByteArray msg = hidden ? QByteArray("nen") : ("mo " + p.value(page).toUtf8());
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

#ifdef __APPLE__
    // Bấm biểu tượng ở Dock khi ứng dụng đang chạy nền (không có cửa sổ): mở lại cửa sổ.
    // Chờ 2 giây mới nghe, để lúc khởi động cùng máy (--nen) không tự mở cửa sổ.
    QTimer::singleShot(2000, &w, [&app, &w] {
        QObject::connect(&app, &QGuiApplication::applicationStateChanged, &w, [&w](Qt::ApplicationState st) {
            if (st == Qt::ApplicationActive && !w.isVisible()) { w.showNormal(); w.raise(); w.activateWindow(); }
        });
    });
#endif
    if (p.isSet(page)) w.openPage(p.value(page));
    if (!hidden) w.show();

    // Máy tắt hay đăng xuất cũng là thoát êm, không tính là máy sập vì pin.
    QObject::connect(&app, &QGuiApplication::commitDataRequest, [&w](QSessionManager&) { w.markCleanExit(); });
    // Không có Hub và không có khay thì đóng cửa sổ là thoát; có một trong hai thì tiếp tục theo dõi ở nền.
    QObject::connect(&app, &QApplication::lastWindowClosed, &app, [&] {
        if (!sj::hubInstalled() && !QSystemTrayIcon::isSystemTrayAvailable()) app.quit();
    });
    return app.exec();
}
