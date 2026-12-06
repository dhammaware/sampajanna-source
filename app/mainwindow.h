// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Cửa sổ chính theo mẫu Sư duyệt 03/12/2026: thanh trên cùng, năm trang
// (Tổng quan, Pin, Ứng dụng, Cấu hình, Nhắc việc). Đọc số liệu 2 giây một lần khi cửa sổ mở,
// 30 giây một lần khi chạy nền.
#pragma once
#include "sampajanna/calibration.h"
#include "sampajanna/health.h"
#include "sampajanna/history.h"
#include "sampajanna/reader.h"
#include "sampajanna/top.h"
#include "service.h"
#include "theme.h"
#include <QMainWindow>
#include <memory>

class QLabel;
class QTabWidget;
class QTableWidget;
class QTimer;
class QSystemTrayIcon;
class QPushButton;
class QVBoxLayout;
class QHBoxLayout;

namespace sj {

class HistoryChart;
class HeaderBar;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;
    void markCleanExit();   // dấu thoát êm khi máy tắt hay đăng xuất
    void openPage(const QString& name);   // "tong-quan", "pin", "ung-dung", "cau-hinh", "nhac-viec"
    static QIcon appIcon();

protected:
    void showEvent(QShowEvent*) override;
    void hideEvent(QHideEvent*) override;
    void closeEvent(QCloseEvent*) override;
    void changeEvent(QEvent*) override;

private:
    void buildUi();
    void applyTheme();
    void updateBar();
    void onView();
    Config currentConfig() const;
    QString machineText() const;
    void onNotify(int kind, int severity, const QString& evidence, bool isSummary);
    void checkStale();
    void refresh();
    void refreshCalibration();
    void refreshReminders();
    void fillTable(QTableWidget* t, size_t n, bool full);
    QWidget* pageOverview();
    QWidget* pageBattery();
    QWidget* pageApps();
    QWidget* pageConfig();
    QWidget* pageReminders();

    Service* service_ = nullptr;
    bool stale_ = false;
    History history_;
    Snapshot snap_;
    std::shared_ptr<const View> view_;
    Verdict verdict_;
    bool haveSnap_ = false;
    bool gpuSeen_ = false;   // máy có báo GPU theo ứng dụng không (Windows 10+, macOS chip Apple)
    ThemeMode themeMode_ = ThemeMode::Auto;
    HeaderBar* bar_ = nullptr;
    QLabel* barIcon_ = nullptr;
    QHBoxLayout* barLay_ = nullptr;
    Skin skin_ = Skin::Default;
    bool notify_ = true;
    bool meditating_ = false;   // chế độ hành thiền: tắt mọi tiếng và thông báo nổi
    QLabel* machineLbl_ = nullptr;

    QTimer* staleTimer_ = nullptr;
    QSystemTrayIcon* tray_ = nullptr;
    QTabWidget* tabs_ = nullptr;
    QLabel* pill_ = nullptr;
    QLabel* sentence_ = nullptr;
    QLabel* tileVal_[4] = {};
    QLabel* tileSub_[4] = {};
    QTableWidget* top5_ = nullptr;
    QTableWidget* apps_ = nullptr;
    QLabel* battDetail_ = nullptr;
    HistoryChart* chart_ = nullptr;
    QLabel* calSteps_[4] = {};
    QLabel* calNote_ = nullptr;
    QPushButton* calStart_ = nullptr;
    QPushButton* calCancel_ = nullptr;
    QVBoxLayout* remList_ = nullptr;
};

} // namespace sj
