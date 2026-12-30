// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "theme.h"
#include <QGuiApplication>
#include <QPalette>
#include <QSettings>
#include <QStyleHints>

namespace sj {

Palette palette(bool d, Skin skin) {
    if (skin == Skin::Temple) {
        // Tông cà phê, trầm; nhấn vàng y (tối) hoặc nâu gỗ (sáng). Màu lấy từ mẫu Thiền viện đã duyệt; chữ phụ ở nền sáng đậm hơn mẫu một chút (#5A4837) để đủ tương phản 4,5:1.
        if (d) return {true, "#17110E", "#211915", "#E6DACA", "#B3A28E", "#40322A", "#2D221C", "#B79B72", "#2D221C",
                       "#9CAE82", "#222A1B", "#CFA24F", "#33280F", "#E0766A", "#3A1C18", "#17110E", "#271E19", "#CDAE72"};
        return {false, "#CDBFAA", "#DBCFBA", "#33261D", "#5A4837", "#AC9B81", "#D5C8B2", "#6B4F36", "#E5DBC8",
                "#52703F", "#D9E0C6", "#8C5A1E", "#E8D5B0", "#A63A2E", "#E8C9C0", "#EFE6D6", "#E5DBC8", "#85601F"};
    }
    if (d) return {true, "#0D1117", "#151B23", "#F0F6FC", "#9198A1", "#3D444D", "#262C36", "#FF7A2E", "#2B1708",
                   "#3FB950", "#12261A", "#D29922", "#2B2111", "#F85149", "#3C1618", "#0D1117", "#151B23", "#FF7A2E"};
    return {false, "#FFFFFF", "#F6F8FA", "#1F2328", "#59636E", "#D1D9E0", "#E6EAEF", "#C2410C", "#FFF1E8",
            "#1A7F37", "#DAFBE1", "#9A6700", "#FFF8C5", "#D1242F", "#FFEBE9", "#FFFFFF", "#F6F8FA", "#C2410C"};
}

bool systemIsDark() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    if (auto* h = QGuiApplication::styleHints()) {
        if (h->colorScheme() == Qt::ColorScheme::Dark) return true;
        if (h->colorScheme() == Qt::ColorScheme::Light) return false;
    }
#endif
#if defined(Q_OS_WIN)
    // Qt 5 trên Windows không theo chế độ tối của máy: đọc thẳng cài đặt của Windows 10 trở lên.
    // Windows 7, 8 không có khoá này: mặc định sáng.
    QSettings reg("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", QSettings::NativeFormat);
    if (reg.contains("AppsUseLightTheme")) return reg.value("AppsUseLightTheme").toInt() == 0;
#endif
    return QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
}

// Phông chữ giao diện theo từng hệ: tên cụ thể, có sẵn trên máy. Bản trước dùng tên nội bộ
// ".AppleSystemUIFont" và "SF Pro Text" nên trên Mac khoảng trắng sau dấu phẩy và dấu chấm bị mất (ảnh Sư, 08/12).
#if defined(__APPLE__)
#define SJ_UI_FONT "\"Helvetica Neue\", \"Arial\", sans-serif"
#elif defined(_WIN32)
#define SJ_UI_FONT "\"Segoe UI\", \"Arial\", sans-serif"
#else
#define SJ_UI_FONT "\"DejaVu Sans\", \"Arial\", sans-serif"
#endif

QString styleSheet(const Palette& p) {
    auto c = [](const QColor& x) { return x.name(); };
    return QString(R"(
QWidget { background: %1; color: %3; font-family: %10; font-size: 14px; }
QLabel { background: transparent; }
QLabel[sub="true"] { color: %4; font-size: 12px; }
QLabel[big="true"] { font-size: 22px; font-weight: 600; }
QFrame#tile[open="true"] { border: 1px solid %7; }
QFrame#tile[self="true"] { border: 1px solid %7; }
QFrame#box { border: 1px solid %5; border-radius: 12px; background: %9; }
QFrame#tile { border: 1px solid %5; border-radius: 12px; background: %9; }
QFrame#box QWidget, QFrame#tile QWidget { background: transparent; }
QFrame#banner { border: 1px solid %5; border-radius: 12px; background: %6; }
QFrame#sidebar { background: %2; border: none; border-right: 1px solid %5; }
QFrame#sidebar QWidget { background: transparent; }
QFrame#statusbar { background: %2; border: none; border-top: 1px solid %5; }
QPushButton[nav="true"] { background: transparent; border: none; border-radius: 10px; padding: 10px 14px; text-align: left; color: %4; font-weight: 500; }
QPushButton[nav="true"]:hover { background: %6; }
QFrame#sidebar QPushButton[nav="true"]:checked { background: %7; color: %8; font-weight: 700; }
QPushButton[chip="true"] { background: transparent; border: none; border-radius: 10px; padding: 2px 10px; min-height: 16px; font-size: 12px; color: %4; }
QFrame#box QPushButton[chip="true"]:checked { background: %7; color: %8; font-weight: 600; }
QLabel[title="true"] { font-family: "Source Serif 4", "Georgia", serif; font-size: 26px; font-weight: 600; }
QLabel[heading="true"] { font-family: "Source Serif 4", "Georgia", serif; font-size: 20px; font-weight: 600; }
QLabel[num="true"] { font-size: 28px; font-weight: 700; }
QFrame#boxHead { background: transparent; border: none; border-bottom: 1px solid %5; }
QFrame#topbar { background: %2; border: none; border-bottom: 1px solid %5; }
QTabWidget::pane { border: none; border-top: 1px solid %5; }
QTabBar::tab { background: transparent; color: %4; padding: 9px 14px; border: none; }
QTabBar::tab:selected { color: %3; font-weight: 600; border-bottom: 2px solid %7; }
QTableWidget { border: none; gridline-color: %6; background: %1; }
QTableWidget::item { border-bottom: 1px solid %6; padding: 4px 8px; }
QHeaderView::section { background: %2; color: %4; border: none; border-bottom: 1px solid %5; padding: 6px 8px; font-weight: 600; }
QPushButton { background: %2; color: %3; border: 1px solid %5; border-radius: 6px; padding: 5px 12px; min-height: 22px; }
QPushButton:hover { border-color: %4; }
QPushButton[seg="true"]:checked { background: %7; color: %8; border-color: %7; font-weight: 600; }
QPushButton[primary="true"] { background: %7; color: %8; border-color: %7; font-weight: 600; }
QPushButton:disabled { color: %4; background: %2; border-color: %6; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 0; }
QScrollBar::handle:vertical { background: %5; border-radius: 5px; min-height: 30px; }
QScrollBar::add-line, QScrollBar::sub-line, QScrollBar::add-page, QScrollBar::sub-page { background: none; height: 0; }
QTimeEdit { background: %2; color: %3; border: 1px solid %5; border-radius: 6px; padding: 3px 6px; min-width: 64px; }
QTimeEdit:disabled { color: %4; }
QComboBox { background: %2; border: 1px solid %5; border-radius: 6px; padding: 4px 8px; }
QCheckBox { background: transparent; }
QCheckBox::indicator { width: 14px; height: 14px; border: 1px solid %4; border-radius: 4px; background: %1; }
QCheckBox::indicator:checked { background: %7; border: 3px solid %5; width: 10px; height: 10px; }
QFrame#box QPushButton[primary="true"]:enabled, QFrame#tile QPushButton[primary="true"]:enabled { background: %7; color: %8; }
QProgressBar { background: %6; border: none; border-radius: 3px; max-height: 6px; }
QProgressBar::chunk { background: %7; border-radius: 3px; }
)")
        .arg(c(p.bg), c(p.bg2), c(p.tx), c(p.tx2), c(p.bd), c(p.bd2), c(p.ac), c(p.onAc))
        .replace(QLatin1String("%9"), c(p.card))
        .replace(QLatin1String("%10"), QLatin1String(SJ_UI_FONT));
}

} // namespace sj
