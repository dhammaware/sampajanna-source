// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "brandicons.h"
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QRectF>
#include <QPen>
#include <QBrush>
#include <QMap>
#include <functional>

namespace sj {

namespace {
using Draw = std::function<void(QPainter&, const QRectF&)>;

QRectF inset(const QRectF& r, qreal d) { return r.adjusted(d, d, -d, -d); }

void ring(QPainter& p, const QRectF& r, qreal w) {
    p.setBrush(Qt::NoBrush); p.setPen(QPen(p.pen().color(), w));
    p.drawEllipse(inset(r, w / 2 + 0.5));
}
void stroke(QPainter& p, qreal w) { p.setBrush(Qt::NoBrush); p.setPen(QPen(p.pen().color(), w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin)); }
void fill(QPainter& p) { p.setPen(Qt::NoPen); p.setBrush(QBrush(p.pen().color())); }

const QMap<QString, Draw>& table() {
    static const QMap<QString, Draw> t = {
        // Trình duyệt: vòng tròn đặc tâm (Chrome), đường cong mở (Edge), giọt lửa (Firefox), la bàn (Safari), ô bầu dục (Opera), khiên (Brave)
        {"Chrome", [](QPainter& p, const QRectF& r) { ring(p, r, 2.0); fill(p); p.drawEllipse(r.center(), 3.2, 3.2); }},
        {"Edge", [](QPainter& p, const QRectF& r) { stroke(p, 2.2); QPainterPath path; path.moveTo(r.left()+2, r.center().y()); path.arcTo(inset(r,2), 0, -300); p.drawPath(path); }},
        {"Firefox", [](QPainter& p, const QRectF& r) { fill(p); QPainterPath path; path.moveTo(r.center().x(), r.top()); path.cubicTo(r.right(), r.top()+r.height()*0.2, r.right(), r.bottom(), r.center().x(), r.bottom()); path.cubicTo(r.left(), r.bottom(), r.left(), r.top()+r.height()*0.3, r.center().x(), r.top()); p.drawPath(path); }},
        {"Safari", [](QPainter& p, const QRectF& r) { ring(p, r, 2.0); fill(p); QPainterPath n; n.moveTo(r.center().x(), r.top()+4); n.lineTo(r.center().x()+3, r.center().y()); n.lineTo(r.center().x(), r.bottom()-4); n.lineTo(r.center().x()-3, r.center().y()); n.closeSubpath(); p.drawPath(n); }},
        {"Opera", [](QPainter& p, const QRectF& r) { ring(p, QRectF(r.left()+3, r.top(), r.width()-6, r.height()), 2.0); }},
        {"Brave", [](QPainter& p, const QRectF& r) { stroke(p, 2.0); QPainterPath s; s.moveTo(r.left()+3, r.top()+3); s.lineTo(r.right()-3, r.top()+3); s.lineTo(r.right()-3, r.center().y()); s.quadTo(r.right()-3, r.bottom()-2, r.center().x(), r.bottom()-2); s.quadTo(r.left()+3, r.bottom()-2, r.left()+3, r.center().y()); s.closeSubpath(); p.drawPath(s); }},
        // Văn phòng: trang (Word), lưới ô (Excel), slide (PowerPoint), phong bì (Outlook)
        {"Word", [](QPainter& p, const QRectF& r) { stroke(p, 2.0); p.drawRoundedRect(inset(r, 3), 2, 2); p.drawLine(QPointF(r.left()+6, r.center().y()), QPointF(r.right()-6, r.center().y())); p.drawLine(QPointF(r.left()+6, r.center().y()+4), QPointF(r.right()-6, r.center().y()+4)); }},
        {"Excel", [](QPainter& p, const QRectF& r) { stroke(p, 1.8); QRectF g = inset(r, 3); p.drawRect(g); p.drawLine(QPointF(g.center().x(), g.top()), QPointF(g.center().x(), g.bottom())); p.drawLine(QPointF(g.left(), g.center().y()), QPointF(g.right(), g.center().y())); }},
        {"PowerPoint", [](QPainter& p, const QRectF& r) { stroke(p, 2.0); p.drawRoundedRect(inset(r, 3), 2, 2); fill(p); p.drawRect(QRectF(r.left()+6, r.center().y()-1, r.width()-12, 2)); }},
        {"Outlook", [](QPainter& p, const QRectF& r) { stroke(p, 1.8); QRectF e = inset(r, 3); p.drawRect(e); QPainterPath v; v.moveTo(e.left(), e.top()); v.lineTo(e.center().x(), e.center().y()+1); v.lineTo(e.right(), e.top()); p.drawPath(v); }},
        // Liên lạc: bong bóng (Teams), camera (Zoom), dấu thăng bốn thanh (Slack), bong bóng hai chấm (Discord), máy bay giấy (Telegram), hai vòng lồng (Skype), sóng (Spotify), nón (VLC)
        {"Teams", [](QPainter& p, const QRectF& r) { stroke(p, 2.0); p.drawRoundedRect(inset(r, 3), 6, 6); }},
        {"Zoom", [](QPainter& p, const QRectF& r) { stroke(p, 2.0); p.drawRoundedRect(QRectF(r.left()+2, r.top()+5, r.width()*0.62, r.height()-10), 2, 2); QPainterPath t; t.moveTo(r.left()+2+r.width()*0.62+2, r.center().y()); t.lineTo(r.right()-2, r.top()+4); t.lineTo(r.right()-2, r.bottom()-4); t.closeSubpath(); p.drawPath(t); }},
        {"Slack", [](QPainter& p, const QRectF& r) { stroke(p, 3.0); p.drawLine(QPointF(r.left()+4, r.top()+7), QPointF(r.right()-4, r.top()+7)); p.drawLine(QPointF(r.left()+4, r.bottom()-7), QPointF(r.right()-4, r.bottom()-7)); p.drawLine(QPointF(r.left()+7, r.top()+4), QPointF(r.left()+7, r.bottom()-4)); p.drawLine(QPointF(r.right()-7, r.top()+4), QPointF(r.right()-7, r.bottom()-4)); }},
        {"Discord", [](QPainter& p, const QRectF& r) { stroke(p, 2.0); p.drawRoundedRect(inset(r, 3), 7, 7); fill(p); p.drawEllipse(QPointF(r.center().x()-3.5, r.center().y()), 1.6, 1.6); p.drawEllipse(QPointF(r.center().x()+3.5, r.center().y()), 1.6, 1.6); }},
        {"Telegram", [](QPainter& p, const QRectF& r) { fill(p); QPainterPath t; t.moveTo(r.left()+2, r.center().y()-1); t.lineTo(r.right()-2, r.top()+3); t.lineTo(r.center().x()+1, r.bottom()-3); t.lineTo(r.center().x()-1, r.center().y()+3); t.closeSubpath(); p.drawPath(t); }},
        {"Skype", [](QPainter& p, const QRectF& r) { stroke(p, 2.0); p.drawEllipse(QRectF(r.left()+2, r.top()+2, r.width()*0.6, r.height()*0.6)); p.drawEllipse(QRectF(r.center().x()-1, r.center().y()-1, r.width()*0.6, r.height()*0.6)); }},
        {"Spotify", [](QPainter& p, const QRectF& r) { stroke(p, 1.8); for (int i = 0; i < 3; ++i) { qreal w = r.width() - 4 - i*4; QPainterPath a; a.moveTo(r.center().x()-w/2, r.top()+5+i*4); a.quadTo(r.center().x(), r.top()+3+i*4, r.center().x()+w/2, r.top()+5+i*4); p.drawPath(a); } }},
        {"VLC", [](QPainter& p, const QRectF& r) { stroke(p, 2.0); QPainterPath t; t.moveTo(r.center().x(), r.top()+2); t.lineTo(r.right()-3, r.bottom()-3); t.lineTo(r.left()+3, r.bottom()-3); t.closeSubpath(); p.drawPath(t); }},
        // Trò chơi, sáng tạo, công cụ: Steam (vòng và chấm), Photoshop (hai ô), Premiere (dải phim), VS Code (ngoặc nhọn), Visual Studio (ngoặc nhọn kép)
        {"Steam", [](QPainter& p, const QRectF& r) { ring(p, r, 2.0); fill(p); p.drawEllipse(QPointF(r.right()-5, r.bottom()-6), 2.5, 2.5); }},
        {"Photoshop", [](QPainter& p, const QRectF& r) { stroke(p, 2.0); p.drawRoundedRect(QRectF(r.left()+2, r.top()+2, r.width()*0.6, r.height()*0.6), 2, 2); p.drawRoundedRect(QRectF(r.center().x()-1, r.center().y()-1, r.width()*0.6-1, r.height()*0.6-1), 2, 2); }},
        {"Premiere", [](QPainter& p, const QRectF& r) { stroke(p, 2.0); p.drawRoundedRect(inset(r, 3), 2, 2); fill(p); for (int i = 0; i < 3; ++i) { p.drawRect(QRectF(r.left()+5, r.top()+5+i*5, 2, 2)); p.drawRect(QRectF(r.right()-7, r.top()+5+i*5, 2, 2)); } }},
        {"VS Code", [](QPainter& p, const QRectF& r) { stroke(p, 2.2); QPainterPath a; a.moveTo(r.left()+7, r.top()+4); a.lineTo(r.left()+2, r.center().y()); a.lineTo(r.left()+7, r.bottom()-4); p.drawPath(a); QPainterPath b; b.moveTo(r.right()-7, r.top()+4); b.lineTo(r.right()-2, r.center().y()); b.lineTo(r.right()-7, r.bottom()-4); p.drawPath(b); }},
        {"Visual Studio", [](QPainter& p, const QRectF& r) { stroke(p, 2.0); QPainterPath a; a.moveTo(r.left()+6, r.top()+3); a.quadTo(r.left()+1, r.top()+3, r.left()+1, r.center().y()); a.quadTo(r.left()+1, r.bottom()-3, r.left()+6, r.bottom()-3); QPainterPath b; b.moveTo(r.right()-6, r.top()+3); b.quadTo(r.right()-1, r.top()+3, r.right()-1, r.center().y()); b.quadTo(r.right()-1, r.bottom()-3, r.right()-6, r.bottom()-3); p.drawPath(a); p.drawPath(b); }},
        // Lưu trữ, nội dung: khối xếp (Docker), hai kim cương (Dropbox), mây (OneDrive), ô bo (Notion), viên ngọc (Obsidian), bong bóng sóng (Zalo), trăng lưỡi liềm (Thunderbird)
        {"Docker", [](QPainter& p, const QRectF& r) { fill(p); for (int i = 0; i < 3; ++i) p.drawRoundedRect(QRectF(r.left()+2+i*5.5, r.center().y()-2, 4.5, 4.5), 1, 1); p.drawRoundedRect(QRectF(r.left()+7.5, r.center().y()-7.5, 4.5, 4.5), 1, 1); }},
        {"Dropbox", [](QPainter& p, const QRectF& r) { stroke(p, 1.8); auto dia = [&](qreal cx, qreal cy) { QPainterPath d; d.moveTo(cx, cy-5); d.lineTo(cx+5, cy); d.lineTo(cx, cy+5); d.lineTo(cx-5, cy); d.closeSubpath(); p.drawPath(d); }; dia(r.left()+6.5, r.center().y()-2); dia(r.right()-6.5, r.center().y()-2); }},
        {"OneDrive", [](QPainter& p, const QRectF& r) { stroke(p, 2.0); QPainterPath c; c.moveTo(r.left()+3, r.bottom()-4); c.arcTo(QRectF(r.left()+1, r.center().y()-2, 8, 8), 270, -180); c.arcTo(QRectF(r.center().x()-4, r.top()+3, 10, 10), 110, -140); c.arcTo(QRectF(r.right()-7, r.center().y()-1, 6, 6), 60, -150); c.lineTo(r.left()+3, r.bottom()-4); p.drawPath(c); }},
        {"Notion", [](QPainter& p, const QRectF& r) { stroke(p, 2.0); p.drawRoundedRect(inset(r, 3), 3, 3); p.drawLine(QPointF(r.left()+7, r.top()+6), QPointF(r.left()+7, r.bottom()-6)); p.drawLine(QPointF(r.left()+7, r.top()+6), QPointF(r.right()-7, r.bottom()-6)); p.drawLine(QPointF(r.right()-7, r.top()+6), QPointF(r.right()-7, r.bottom()-6)); }},
        {"Obsidian", [](QPainter& p, const QRectF& r) { stroke(p, 1.8); QPainterPath g; g.moveTo(r.center().x(), r.top()+2); g.lineTo(r.right()-3, r.center().y()-2); g.lineTo(r.center().x(), r.bottom()-2); g.lineTo(r.left()+3, r.center().y()-2); g.closeSubpath(); p.drawPath(g); p.drawLine(QPointF(r.left()+3, r.center().y()-2), QPointF(r.right()-3, r.center().y()-2)); }},
        {"Zalo", [](QPainter& p, const QRectF& r) { stroke(p, 2.0); p.drawEllipse(inset(r, 2.5)); fill(p); p.drawEllipse(QPointF(r.center().x()-4, r.center().y()), 1.5, 1.5); p.drawEllipse(QPointF(r.center().x(), r.center().y()), 1.5, 1.5); p.drawEllipse(QPointF(r.center().x()+4, r.center().y()), 1.5, 1.5); }},
        {"Thunderbird", [](QPainter& p, const QRectF& r) { fill(p); QPainterPath m; m.addEllipse(inset(r, 2)); QPainterPath cut; cut.addEllipse(QRectF(r.left()+6, r.top()+2, r.width()-6, r.height()-4)); p.drawPath(m.subtracted(cut)); }},
    };
    return t;
}
} // namespace

bool hasBrandSymbol(const QString& brand) { return table().contains(brand); }

QIcon brandSymbolIcon(const QString& brand, const QColor& color, int side) {
    if (!table().contains(brand)) return QIcon();
    QPixmap pm(side * 2, side * 2);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(color, 1.6));
    table()[brand](p, QRectF(0, 0, side, side));
    p.end();
    return QIcon(pm);
}

} // namespace sj
