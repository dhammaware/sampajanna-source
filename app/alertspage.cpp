// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "alertspage.h"
#include "i18n.h"
#include "infobutton.h"
#include "sampajanna/fsutil.h"
#include "sampajanna/kvfile.h"
#include "sampajanna/limits.h"
#include "sampajanna/paths.h"
#include "sampajanna/view.h"
#include <QDate>
#include <QDateTime>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QVariant>
#include <QVBoxLayout>
#include <algorithm>
#include <cstdlib>

namespace sj {
namespace {

QLabel* label(const QString& text, const char* prop = nullptr) {
    auto* l = new QLabel(text);
    l->setWordWrap(true);
    if (prop) l->setProperty(prop, true);
    return l;
}

// Chỉ số trong bảng khoá: nhóm i18n của từng loại cảnh báo.
const char* kindKey(AlertKind k) {
    switch (k) {
    case AlertKind::CpuHot: return "alerts.k.cpu";
    case AlertKind::Throttling: return "alerts.k.throttle";
    case AlertKind::OsThermal: return "alerts.k.os";
    case AlertKind::BatteryWorn: return "alerts.k.wear";
    case AlertKind::DiskFull: return "alerts.k.disk";
    case AlertKind::RamFull: return "alerts.k.ram";
    case AlertKind::LongPlugged: return "alerts.k.plugged";
    default: return "alerts.k.cal";
    }
}
QString kt(AlertKind k, const char* part) { return T((std::string(kindKey(k)) + "." + part).c_str()); }

double ev(const Alert& a, const char* key, double dflt = -1) { double v; return alertEvidence(a.evidence, key, v) ? v : dflt; }

// Chữ mô tả (số đo thật của bằng chứng) và số đo ngắn cho dòng lịch sử.
QString detail(const Alert& a) {
    switch (a.kind) {
    case AlertKind::CpuHot: return kt(a.kind, "d").arg(num(ev(a, "cpuC"), 0));
    case AlertKind::Throttling: return kt(a.kind, "d").arg(num(ev(a, "perf"), 0)).arg(num(ev(a, "cpu"), 0));
    case AlertKind::OsThermal: return kt(a.kind, "d").arg(int(ev(a, "os", 1)));
    case AlertKind::BatteryWorn: return kt(a.kind, "d").arg(num(ev(a, "health"), 0));
    case AlertKind::DiskFull: return kt(a.kind, "d").arg(num(ev(a, "free"), 1));
    case AlertKind::RamFull: return kt(a.kind, "d").arg(num(ev(a, "used"), 0));
    case AlertKind::LongPlugged: return kt(a.kind, "d").arg(int(ev(a, "days", 3)));
    default: return kt(a.kind, "d");
    }
}
QString shortReading(const Alert& a) {
    switch (a.kind) {
    case AlertKind::CpuHot: return num(ev(a, "cpuC"), 0) + QString::fromUtf8(" °C");
    case AlertKind::Throttling: return T("alerts.h.speed").arg(num(ev(a, "perf"), 0));
    case AlertKind::BatteryWorn: return T("alerts.h.health").arg(num(ev(a, "health"), 0));
    case AlertKind::DiskFull: return T("alerts.h.free").arg(num(ev(a, "free"), 1));
    case AlertKind::RamFull: return T("alerts.h.used").arg(num(ev(a, "used"), 0));
    default: return QString();
    }
}

QString whenText(qint64 t) {
    const QDateTime d = QDateTime::fromSecsSinceEpoch(t);
    return d.date() == QDate::currentDate() ? T("alerts.today").arg(d.toString("HH:mm")) : d.toString("dd/MM/yyyy");
}

QFrame* panel(const QString& title, const char* tip, QVBoxLayout** body, QWidget* headExtra = nullptr) {
    auto* f = new QFrame; f->setObjectName("box");
    auto* v = new QVBoxLayout(f); v->setContentsMargins(0, 0, 0, 0); v->setSpacing(0);
    auto* head = new QFrame; head->setObjectName("boxHead");
    auto* h = new QHBoxLayout(head); h->setContentsMargins(14, 8, 14, 8);
    auto* t = new QLabel(title); t->setStyleSheet("font-weight:600;");
    h->addWidget(t);
    if (headExtra) h->addWidget(headExtra);
    h->addStretch(); h->addWidget(new InfoButton(tip));
    v->addWidget(head);
    auto* inner = new QWidget;
    *body = new QVBoxLayout(inner); (*body)->setContentsMargins(0, 0, 0, 0); (*body)->setSpacing(0);
    v->addWidget(inner);
    return f;
}

} // namespace

QString alertDuration(int64_t s) {
    if (s < 60) return T("alerts.dur.lt");
    if (s < 3600) return T("alerts.dur.min").arg(int(s / 60));
    if (s < 48 * 3600) return T("alerts.dur.hour").arg(int(s / 3600));
    return T("alerts.dur.day").arg(int(s / 86400));
}

bool alertEvidence(const std::string& e, const char* key, double& out) {
    const std::string k = std::string(key) + "=";
    size_t p = 0;
    while (p <= e.size()) {
        size_t q = e.find(';', p); if (q == std::string::npos) q = e.size();
        if (e.compare(p, k.size(), k) == 0) { out = std::atof(e.substr(p + k.size(), q - p - k.size()).c_str()); return true; }
        p = q + 1;
    }
    return false;
}

int alertDaysWithRecords(const std::vector<Alert>& active, const std::vector<Alert>& recent, int64_t from, int64_t to) {
    QSet<qint64> days;
    auto add = [&](int64_t a, int64_t b) {
        if (b < from || a > to) return;
        QDate d = QDateTime::fromSecsSinceEpoch(std::max(a, from)).date();
        const QDate end = QDateTime::fromSecsSinceEpoch(std::min(b, to)).date();
        for (int n = 0; d <= end && n < 400; d = d.addDays(1), ++n) days.insert(d.toJulianDay());
    };
    for (const auto& a : recent) add(a.openedAt, a.closedAt);
    for (const auto& a : active) add(a.openedAt, to);
    return int(days.size());
}

AlertsPage::AlertsPage(QWidget* parent) : QWidget(parent) {
    // Ngày bắt đầu ghi nhận: ghi một lần, để nói thật "yên ổn" chỉ trong thời gian ứng dụng đã theo dõi.
    KvFile f("alerts", 1);
    const std::string path = fsx::join(dataDir(), "alerts.ini");
    f.load(path);
    qint64 since = f.getInt("since", 0, 0, 4102444800LL);
    if (since <= 0) { since = QDateTime::currentSecsSinceEpoch(); f.setInt("since", since); fsx::makeDirs(dataDir()); f.save(path); }
    sinceDay_ = since;

    auto* outer = new QVBoxLayout(this); outer->setContentsMargins(0, 0, 0, 0);
    auto* inner = new QWidget;
    body_ = new QVBoxLayout(inner); body_->setContentsMargins(18, 16, 18, 16); body_->setSpacing(10);
    auto* sc = new QScrollArea; sc->setWidget(inner); sc->setWidgetResizable(true); sc->setFrameShape(QFrame::NoFrame);
    outer->addWidget(sc);
    rebuild();
}

void AlertsPage::setSkin(const Palette& p) { pal_ = p; key_.clear(); rebuild(); }

void AlertsPage::resizeEvent(QResizeEvent* e) {
    QWidget::resizeEvent(e);
    const bool n = width() < 640;
    if (n != narrow_) { narrow_ = n; key_.clear(); rebuild(); }
}

void AlertsPage::opened(const View* v) {
    newIds_.clear();
    if (v) for (const auto& a : v->active) if (!a.seen) newIds_.insert(a.id);
    key_.clear(); rebuild();
}

void AlertsPage::setView(const View& v) {
    active_ = v.active; recent_ = v.recent;
    rebuild();
}

QString AlertsPage::key() const {
    QString k = QString::number(int(lang())) + (narrow_ ? "n" : "w") + (histOpen_ ? "o" : "c") + QString::number(QDate::currentDate().toJulianDay());
    for (const auto& a : active_) k += QString("|a%1:%2:%3:%4").arg(a.id).arg(int(a.severity)).arg(QString::fromStdString(a.evidence)).arg(newIds_.contains(a.id));
    for (const auto& a : recent_) k += QString("|r%1:%2").arg(a.id).arg(qint64(a.closedAt));
    return k;
}

void AlertsPage::rebuild() {
    const QString k = key();
    if (k == key_ && body_->count() > 0) return;
    key_ = k;
    while (auto* it = body_->takeAt(0)) { if (auto* w = it->widget()) { w->hide(); w->deleteLater(); } delete it; }

    const bool dark = pal_.dark;
    const QString onBadge = dark ? "#15110D" : "#FFFFFF";
    const QColor sevCol[3] = {pal_.ac, pal_.wn, pal_.bad};
    auto badge = [&](const QString& text, const QColor& c) {
        auto* b = new QLabel(text);
        b->setStyleSheet(QString("background:%1;color:%2;border-radius:8px;padding:0 7px;font-size:10px;font-weight:600;").arg(c.name(), onBadge));
        b->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        return b;
    };

    // Đầu trang: tiêu đề, một dòng nói triết lý.
    auto* title = new QLabel(T("nav.alerts")); title->setProperty("title", true);
    body_->addWidget(title);
    body_->addWidget(label(T("alerts.ln"), "sub"));

    // Câu kết luận: giọng nhẹ, không báo động.
    bool anyCritical = false;
    for (const auto& a : active_) if (a.severity == Severity::Critical) anyCritical = true;
    {
        auto* f = new QFrame; f->setObjectName("tile");
        auto* h = new QHBoxLayout(f); h->setContentsMargins(12, 8, 12, 8); h->setSpacing(10);
        auto* dot = new QLabel; dot->setFixedSize(12, 12);
        const bool has = !active_.empty();
        dot->setStyleSheet(QString("background:%1;border-radius:6px;").arg((has ? (anyCritical ? pal_.bad : pal_.wn) : pal_.ok).name()));
        auto* t = new QVBoxLayout; t->setSpacing(1);
        auto* head = new QLabel(has ? T("alerts.sum.n").arg(int(active_.size())) : T("alerts.sum.none")); head->setStyleSheet("font-size:16px;font-weight:700;");
        QString sub;
        if (!has) {
            const qint64 last = recent_.empty() ? 0 : std::max_element(recent_.begin(), recent_.end(), [](const Alert& a, const Alert& b) { return a.closedAt < b.closedAt; })->closedAt;
            sub = last ? T("alerts.sum.none.s.last").arg(whenText(last)) : T("alerts.sum.none.s");
        } else sub = anyCritical ? T("alerts.sum.crit") : T("alerts.sum.calm");
        t->addWidget(head); t->addWidget(label(sub, "sub"));
        h->addWidget(dot, 0, Qt::AlignTop); h->addLayout(t, 1); h->addWidget(new InfoButton("alerts.sum"), 0, Qt::AlignTop);
        body_->addWidget(f);
    }

    // Đang mở.
    if (!active_.empty()) {
        QVBoxLayout* b;
        body_->addWidget(panel(T("alerts.open").arg(int(active_.size())), "alerts.open", &b));
        std::vector<Alert> act = active_;
        std::stable_sort(act.begin(), act.end(), [](const Alert& x, const Alert& y) { return int(x.severity) > int(y.severity); });
        for (size_t i = 0; i < act.size(); ++i) {
            const Alert& a = act[i];
            auto* row = new QWidget; auto* h = new QHBoxLayout(row); h->setContentsMargins(14, 8, 14, 8); h->setSpacing(10);
            auto* em = new QLabel(a.severity == Severity::Info ? "i" : a.severity == Severity::Watch ? "!" : "!!");
            em->setFixedSize(26, 26); em->setAlignment(Qt::AlignCenter);
            em->setStyleSheet(QString("background:%1;color:%2;border-radius:13px;font-weight:700;").arg(sevCol[int(a.severity)].name(), onBadge));
            auto* col = new QVBoxLayout; col->setSpacing(2);
            auto* tr = new QHBoxLayout; tr->setSpacing(6);
            auto* nm = new QLabel(kt(a.kind, "t")); nm->setStyleSheet("font-weight:700;");
            tr->addWidget(nm);
            tr->addWidget(badge(T(a.severity == Severity::Info ? "alerts.lv.info" : a.severity == Severity::Watch ? "alerts.lv.watch" : "alerts.lv.crit"), sevCol[int(a.severity)]));
            if (newIds_.contains(a.id)) tr->addWidget(badge(T("alerts.new"), pal_.ac.darker(dark ? 100 : 130)));
            tr->addStretch();
            col->addLayout(tr);
            col->addWidget(label(detail(a)));
            col->addWidget(label(kt(a.kind, "a"), "sub"));
            col->addWidget(label(T("alerts.since").arg(whenText(a.openedAt)), "sub"));
            h->addWidget(em, 0, Qt::AlignTop); h->addLayout(col, 1); h->addWidget(new InfoButton("alerts.item"), 0, Qt::AlignTop);
            b->addWidget(row);
            if (i + 1 < act.size()) { auto* line = new QFrame; line->setFrameShape(QFrame::HLine); line->setStyleSheet(QString("color:%1;").arg(pal_.bd.name())); b->addWidget(line); }
        }
    }

    // Đã qua: câu tự nhiên, mới nhất trước. Cửa sổ hẹp thì thu gọn, bấm mới mở.
    {
        std::vector<Alert> past = recent_;
        std::sort(past.begin(), past.end(), [](const Alert& x, const Alert& y) { return x.closedAt > y.closedAt; });
        QPushButton* tog = nullptr;
        if (narrow_) {
            tog = new QPushButton(histOpen_ ? QString::fromUtf8("▴") : QString::fromUtf8("▾"));
            tog->setFlat(true); tog->setFixedWidth(30);
            TipRegistry::exempt(tog, QString::fromUtf8("nút thu gọn hay mở lịch sử: (i) của mục lịch sử nằm ngay cạnh"));
        }
        QVBoxLayout* b;
        body_->addWidget(panel(T("alerts.past").arg(int(past.size())), "alerts.past", &b, tog));
        if (tog) connect(tog, &QPushButton::clicked, this, [this] { histOpen_ = !histOpen_; rebuild(); });
        if (!narrow_ || histOpen_) {
            if (past.empty()) {
                auto* l = label(T("alerts.past.none"), "sub"); l->setContentsMargins(14, 10, 14, 6); b->addWidget(l);
            } else {
                const size_t n = std::min<size_t>(past.size(), 40);
                for (size_t i = 0; i < n; ++i) {
                    const Alert& a = past[i];
                    auto* row = new QWidget; auto* h = new QHBoxLayout(row); h->setContentsMargins(14, 5, 14, 5); h->setSpacing(12);
                    auto* d = new QLabel(QDateTime::fromSecsSinceEpoch(a.closedAt).toString("dd/MM")); d->setProperty("sub", true); d->setFixedWidth(46);
                    QString s = T("alerts.h.line").arg(kt(a.kind, "t"), alertDuration(a.closedAt - a.openedAt));
                    const QString r = shortReading(a);
                    if (!r.isEmpty()) s += " (" + r + ")";
                    h->addWidget(d); h->addWidget(label(s), 1);
                    b->addWidget(row);
                }
            }
            // Dòng yên ổn: chỉ nói khi đã theo dõi đủ 7 ngày; ngày yên ổn tính trong thời gian đã theo dõi, tối đa 90 ngày.
            const qint64 now = QDateTime::currentSecsSinceEpoch();
            const int observed = int(std::min<qint64>(kAlertKeepDays, (now - sinceDay_) / 86400 + 1));
            QString calm;
            if (observed >= 7) {
                const int withRec = std::min(observed, alertDaysWithRecords(active_, recent_, now - qint64(observed - 1) * 86400, now));
                const int quiet = observed - withRec;
                calm = T("alerts.calm").arg(quiet).arg(withRec);
                if (quiet * 5 >= observed * 4) calm += " " + T("alerts.calm.good");
            } else calm = T("alerts.calm.few").arg(observed);
            auto* l = label(QString::fromUtf8("● ") + calm, "sub"); l->setContentsMargins(14, 6, 14, 8); b->addWidget(l);
        }
    }

    // Chân: lời hứa riêng tư và nút dẫn sang Cài đặt thông báo.
    {
        auto* row = new QWidget; auto* h = new QHBoxLayout(row); h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(label(T("alerts.foot"), "sub"), 1);
        auto* btn = new QPushButton(T("alerts.settings"));
        connect(btn, &QPushButton::clicked, this, &AlertsPage::openSettings);
        h->addWidget(withInfo(btn, "alerts.settings"));
        body_->addWidget(row);
    }
    body_->addStretch();
}

} // namespace sj
