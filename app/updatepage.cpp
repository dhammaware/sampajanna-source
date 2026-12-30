// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "updatepage.h"
#include "i18n.h"
#include "infobutton.h"
#include <QCheckBox>
#include <QDateTime>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVariant>
#include <QVBoxLayout>
#include <algorithm>

namespace sj {
namespace {

QLabel* label(const QString& text, const char* prop = nullptr) {
    auto* l = new QLabel(text);
    l->setWordWrap(true);
    l->setTextFormat(Qt::PlainText);          // chữ từ máy chủ (nội dung cập nhật) không bao giờ được hiểu là HTML
    if (prop) l->setProperty(prop, true);
    return l;
}

QFrame* box(const QString& title, const char* tip, QVBoxLayout** body) {
    auto* f = new QFrame; f->setObjectName("box");
    auto* v = new QVBoxLayout(f); v->setContentsMargins(0, 0, 0, 0); v->setSpacing(0);
    auto* head = new QFrame; head->setObjectName("boxHead");
    auto* h = new QHBoxLayout(head); h->setContentsMargins(14, 8, 14, 8);
    auto* t = new QLabel(title); t->setStyleSheet("font-weight:600;"); t->setTextFormat(Qt::PlainText);
    h->addWidget(t); h->addStretch(); h->addWidget(new InfoButton(tip));
    v->addWidget(head);
    auto* inner = new QWidget;
    *body = new QVBoxLayout(inner); (*body)->setContentsMargins(14, 8, 14, 10); (*body)->setSpacing(4);
    v->addWidget(inner);
    return f;
}

QString platformName() {
#if defined(Q_OS_WIN)
    return T("up.plat.win");
#elif defined(Q_OS_MACOS) && defined(__aarch64__)
    return T("up.plat.mac.arm");
#elif defined(Q_OS_MACOS)
    return T("up.plat.mac.x64");
#else
    return T("up.plat.other");
#endif
}

QString whenText(qint64 t) {
    const QDateTime d = QDateTime::fromSecsSinceEpoch(t);
    return d.date() == QDate::currentDate() ? T("alerts.today").arg(d.toString("HH:mm")) : d.toString("dd/MM/yyyy HH:mm");
}

} // namespace

std::vector<UpdateNote> parseUpdateNotes(const std::string& notes) {
    std::vector<UpdateNote> out;
    size_t i = 0;
    while (i <= notes.size()) {
        size_t j = notes.find('|', i); if (j == std::string::npos) j = notes.size();
        QString item = QString::fromUtf8(notes.substr(i, j - i).c_str()).trimmed();
        i = j + 1;
        if (item.isEmpty()) continue;
        UpdateNote n;
        const int c = item.indexOf(':');
        if (c > 0 && c <= 8) { n.tag = item.left(c).trimmed(); n.text = item.mid(c + 1).trimmed(); }
        else n.text = item;
        if (!n.text.isEmpty()) out.push_back(n);
        if (out.size() >= 8) break;
    }
    return out;
}

std::vector<UpdateHistoryRow> parseUpdateHistory(const std::string& history) {
    std::vector<UpdateHistoryRow> out;
    size_t i = 0;
    while (i < history.size()) {
        size_t j = history.find(';', i); if (j == std::string::npos) j = history.size();
        const QStringList f = QString::fromUtf8(history.substr(i, j - i).c_str()).split(',');
        i = j + 1;
        if (f.size() != 3) continue;
        bool ok1 = false, ok2 = false;
        const qint64 t = f[0].toLongLong(&ok1); const int o = f[1].toInt(&ok2);
        if (!ok1 || !ok2 || t <= 0 || o < 0 || o > int(UpdateOutcome::Disabled)) continue;
        out.push_back({t, o, f[2]});
    }
    return out;
}

UpdatePage::UpdatePage(QWidget* parent) : QWidget(parent) {
    auto* outer = new QVBoxLayout(this); outer->setContentsMargins(0, 0, 0, 0);
    auto* inner = new QWidget;
    body_ = new QVBoxLayout(inner); body_->setContentsMargins(18, 16, 18, 16); body_->setSpacing(10);
    auto* sc = new QScrollArea; sc->setWidget(inner); sc->setWidgetResizable(true); sc->setFrameShape(QFrame::NoFrame);
    outer->addWidget(sc);
    rebuild();
}

void UpdatePage::setSkin(const Palette& p) { pal_ = p; key_.clear(); rebuild(); }

void UpdatePage::setState(const UpdateState& u, bool gateOn) {
    u_ = u; gate_ = gateOn;
    rebuild();
}

void UpdatePage::setAuto(bool on) {
    if (auto_ == on) return;
    auto_ = on; key_.clear(); rebuild();
}

QString UpdatePage::key() const {
    return QString("%1|%2|%3|%4|%5|%6|%7|%8|%9|%10|%11")
        .arg(int(lang())).arg(gate_).arg(auto_).arg(int(u_.outcome)).arg(qint64(u_.lastOk))
        .arg(QString::fromStdString(u_.latestVersion), QString::fromStdString(u_.notes), QString::fromStdString(u_.notesEn))
        .arg(QString::fromStdString(u_.history)).arg(pal_.dark).arg(QDate::currentDate().toJulianDay());
}

void UpdatePage::rebuild() {
    const QString k = key();
    if (k == key_ && body_->count() > 0) return;
    key_ = k;
    while (auto* it = body_->takeAt(0)) { if (auto* w = it->widget()) { w->hide(); w->deleteLater(); } delete it; }

    const QString onBadge = pal_.dark ? "#15110D" : "#FFFFFF";
    auto pill = [&](const QString& text, const QColor& bg) {
        auto* b = new QLabel(text);
        b->setStyleSheet(QString("background:%1;color:%2;border-radius:9px;padding:2px 10px;font-size:11px;font-weight:600;").arg(bg.name(), onBadge));
        b->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        return b;
    };

    auto* title = new QLabel(T("nav.update")); title->setProperty("title", true);
    body_->addWidget(title);

    // Thẻ Phiên bản: bản đang chạy, nền tảng, kết quả lần kiểm gần nhất.
    {
        QVBoxLayout* b;
        body_->addWidget(box(T("up.ver"), "up.ver", &b));
        auto* kv = new QHBoxLayout; kv->setSpacing(8);
        kv->addWidget(label(T("up.running"), "sub")); auto* v = new QLabel(QString::fromLatin1(SJ_VERSION)); v->setStyleSheet("font-weight:700;"); kv->addWidget(v);
        kv->addSpacing(18);
        kv->addWidget(label(T("up.platform"), "sub")); auto* p = new QLabel(platformName()); p->setStyleSheet("font-weight:700;"); kv->addWidget(p);
        kv->addStretch();
        b->addLayout(kv);
        auto* line = new QFrame; line->setFrameShape(QFrame::HLine); line->setStyleSheet(QString("color:%1;").arg(pal_.bd.name()));
        b->addWidget(line);

        QString pt, st, ss; QColor pc = pal_.tx2;
        const QString last = u_.lastOk ? whenText(u_.lastOk) : QString();
        if (!gate_) { pt = T("up.pill.off"); st = T("up.off.t"); ss = T("up.off.s"); }
        else switch (u_.outcome) {
        case UpdateOutcome::UpToDate: pt = T("up.pill.ok"); pc = pal_.ok; st = T("up.ok.t"); ss = T("up.ok.s").arg(last); break;
        case UpdateOutcome::Available: pt = T("up.pill.new"); pc = pal_.wn; st = T("up.new.t").arg(QString::fromStdString(u_.latestVersion)); ss = T("up.new.s").arg(QString::fromLatin1(SJ_VERSION)); break;
        case UpdateOutcome::Unreachable: pt = T("up.pill.fail"); pc = pal_.bad; st = T("up.fail.t"); ss = T("up.fail.s"); break;
        case UpdateOutcome::FormatBad: pt = T("up.pill.bad"); pc = pal_.bad; st = T("up.bad.t"); ss = T("up.bad.s"); break;
        default: pt = T("up.pill.never"); st = T("up.never.t"); ss = T("up.never.s"); break;
        }
        auto* row = new QHBoxLayout; row->setSpacing(12);
        row->addWidget(pill(pt, pc), 0, Qt::AlignTop);
        auto* col = new QVBoxLayout; col->setSpacing(2);
        auto* sl = label(st); sl->setStyleSheet("font-weight:700;"); col->addWidget(sl);
        col->addWidget(label(ss, "sub"));
        row->addLayout(col, 1);
        auto* btn = new QPushButton(T("up.check"));
        btn->setEnabled(gate_);
        connect(btn, &QPushButton::clicked, this, &UpdatePage::checkNow);
        row->addWidget(withInfo(btn, "up.check"), 0, Qt::AlignTop);
        b->addLayout(row);
    }

    // Nội dung cập nhật: chỉ khi có bản mới và có chữ. Chọn chữ theo ngôn ngữ, thiếu thì dùng bản kia.
    if (gate_ && u_.outcome == UpdateOutcome::Available) {
        const std::string& primary = lang() == Lang::En ? u_.notesEn : u_.notes;
        const std::string& other = lang() == Lang::En ? u_.notes : u_.notesEn;
        const auto notes = parseUpdateNotes(primary.empty() ? other : primary);
        if (!notes.empty()) {
            QVBoxLayout* b;
            body_->addWidget(box(T("up.notes").arg(QString::fromStdString(u_.latestVersion)), "up.notes", &b));
            for (const auto& n : notes) {
                auto* row = new QHBoxLayout; row->setSpacing(10);
                auto* tg = new QLabel(n.tag); tg->setProperty("sub", true); tg->setFixedWidth(56); tg->setStyleSheet("font-weight:600;"); tg->setTextFormat(Qt::PlainText);
                row->addWidget(tg, 0, Qt::AlignTop); row->addWidget(label(n.text), 1);
                b->addLayout(row);
            }
            b->addWidget(label(T("up.notes.foot"), "sub"));
        }
    }

    // Tự cập nhật: công tắc chỉ nối với việc tự kiểm theo lịch.
    {
        QVBoxLayout* b;
        body_->addWidget(box(T("up.auto"), "up.auto", &b));
        auto* cb = new QCheckBox(T("up.auto.cb")); cb->setChecked(auto_);
        connect(cb, &QCheckBox::toggled, this, [this](bool on) { auto_ = on; key_.clear(); emit autoChanged(on); });
        b->addWidget(withInfo(cb, "up.auto"));
        b->addWidget(label(T("up.auto.s"), "sub"));
    }

    // Lịch sử: tự co giãn theo số dòng, cao tối đa 170 px rồi cuộn trong khung (không đẩy khung dưới ra ngoài).
    {
        QVBoxLayout* b;
        body_->addWidget(box(T("up.hist"), "up.hist", &b));
        auto rows = parseUpdateHistory(u_.history);
        std::reverse(rows.begin(), rows.end());                       // mới nhất trên cùng
        if (rows.empty()) b->addWidget(label(T("up.hist.none"), "sub"));
        else {
            auto* list = new QWidget; auto* lv = new QVBoxLayout(list); lv->setContentsMargins(0, 0, 0, 0); lv->setSpacing(4);
            for (const auto& r : rows) {
                QString text;
                switch (UpdateOutcome(r.outcome)) {
                case UpdateOutcome::UpToDate: text = T("up.h.ok"); break;
                case UpdateOutcome::Available: text = T("up.h.new").arg(r.version); break;
                case UpdateOutcome::Unreachable: text = T("up.h.fail"); break;
                case UpdateOutcome::FormatBad: text = T("up.h.bad"); break;
                default: continue;
                }
                auto* row = new QHBoxLayout; row->setSpacing(12);
                auto* d = new QLabel(QDateTime::fromSecsSinceEpoch(r.when).toString("dd/MM")); d->setProperty("sub", true); d->setFixedWidth(46);
                row->addWidget(d, 0, Qt::AlignTop); row->addWidget(label(text), 1);
                lv->addLayout(row);
            }
            auto* sc = new QScrollArea; sc->setWidget(list); sc->setWidgetResizable(true); sc->setFrameShape(QFrame::NoFrame);
            sc->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            list->adjustSize();
            sc->setMaximumHeight(170);
            sc->setMinimumHeight(qMin(170, int(rows.size()) * 24 + 4));
            b->addWidget(sc);
        }
    }

    // Điều gì được gửi đi.
    {
        QVBoxLayout* b;
        body_->addWidget(box(T("up.sent"), "up.sent", &b));
        b->addWidget(label(T("up.sent.t").arg(QString::fromLatin1(SJ_VERSION)), "sub"));
    }
    body_->addStretch();
}

} // namespace sj
