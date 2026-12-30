// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Đồ thị pin (kiểu điện tim, theo Activity Monitor) và hiệu suất (Sư duyệt mẫu 07/12/2026).
// Số đo mới không nhảy cái một: đường cũ chuyển sang đường mới trong khoảng 300 ms.
#pragma once
#include <QVector>
#include <QWidget>
#include <vector>
#include "sampajanna/perf.h"
#include "sampajanna/trace.h"

class QVariantAnimation;

namespace sj {

// Khung chung: nhiều dãy số theo ô, chuyển mượt giữa hai lần đo.
class TweenedChart : public QWidget {
    Q_OBJECT
public:
    explicit TweenedChart(int rows, QWidget* parent = nullptr);
    void setEmptyText(const QString& text) { emptyText_ = text; update(); }
protected:
    // Đặt đích mới cho từng dãy; dãy đang hiện là điểm xuất phát của chuyển động.
    void setTargets(const std::vector<QVector<double>>& targets);
    const QVector<double>& shown(int row) const { return rows_[size_t(row)].shown; }
    bool hasData() const;
    QString emptyText_;
private:
    struct Row { QVector<double> from, to, shown; };
    void onTween(double k);
    std::vector<Row> rows_;
    QVariantAnimation* anim_ = nullptr;
};

// Pin: phần trăm theo thời gian, vùng cắm sạc tô màu xanh lá.
class BatteryChart : public TweenedChart {
    Q_OBJECT
public:
    explicit BatteryChart(QWidget* parent = nullptr);
    // pct: % pin; charging: 1 khi đang cắm sạc, 0 khi không.
    void setData(const std::vector<TracePoint>& pct, const std::vector<TracePoint>& charging, int64_t fromT, int64_t toT);
protected:
    void paintEvent(QPaintEvent*) override;
private:
    int64_t fromT_ = 0, toT_ = 0;
};

// Hiệu suất: CPU, RAM, nhiệt độ; mỗi dãy một biểu đồ có số nhỏ nhất · trung bình · lớn nhất.
// Hiệu suất: sáu dòng (CPU, RAM, ổ đĩa, nhiệt độ; nhóm Sampajañña: CPU, RAM của chính ứng dụng).
// Mỗi dòng: số mới nhất, tên, ghi chú ở bên trái; đường nhỏ ở bên phải. Không hoạt ảnh liên tục, chỉ vẽ khi có số mới.
class PerfChart : public TweenedChart {
    Q_OBJECT
public:
    explicit PerfChart(QWidget* parent = nullptr);
    void setData(const std::vector<PerfSample>& samples, int64_t fromT, int64_t toT);
    void setBrand(const QColor& c) { brand_ = c; update(); }
    void setUpdatedText(const QString& s) { updated_ = s; update(); }
    void setLabels(const QString& selfGroup, const QString& cpuSub, const QString& temp, const QString& disk, const QString& sensor, const QString& limitCpu, const QString& limitRam);
protected:
    void paintEvent(QPaintEvent*) override;
private:
    int64_t fromT_ = 0, toT_ = 0;
    QColor brand_{0x8C, 0x5A, 0x7C};
    QString updated_, selfGroup_, cpuSub_, tempName_, diskName_, sensor_, limitCpu_, limitRam_;
    double last_[6] = {-1, -1, -1, -1, -1, -1};
};

} // namespace sj
