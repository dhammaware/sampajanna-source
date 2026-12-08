// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Tab Độ ồn và mục "Micro và độ ồn" của Cài đặt (mẫu Sư duyệt 08/12/2026). Xin quyền và công tắc nằm ở Cài đặt,
// tab Độ ồn chỉ có nút "Đo ngay". Micro chỉ mở khi bấm đo, khoảng 10 giây rồi tắt; không ghi âm.
#pragma once
#include "sampajanna/noise.h"
#include "theme.h"
#include <QWidget>
#include <atomic>
#include <memory>
#include <thread>
#include <vector>

class QBoxLayout;
class QLabel;
class QPushButton;
class QTimer;
class QElapsedTimer;

namespace sj {

class NoiseGauge;
class NoiseDots;

class NoisePage : public QWidget {
    Q_OBJECT
public:
    explicit NoisePage(QWidget* parent = nullptr);
    ~NoisePage() override;
    void setSkin(const Palette& p);
    QWidget* settingsSection();         // thẻ "Micro và độ ồn" của trang Cài đặt; chủ là NoisePage, gọi một lần
    QWidget* clearRow();                // hàng "Xoá các lần đo" (kèm số lần đo) cho thẻ Dữ liệu; gọi một lần
    static bool enabled();              // công tắc ở Cài đặt (QSettings "noiseEnabled")
signals:
    void openSettings();
protected:
    void resizeEvent(QResizeEvent*) override;
private:
    enum class State { Off, None, Measuring, Result, Denied, NoMic };
    void reload();                      // đọc lại các lần đo và vẽ lại theo trạng thái
    void apply();
    void startMeasure();
    void stopMeasure();
    void finished(int access, bool ok, double avg, double peak, int seconds, qint64 when);
    void layoutFor(int width);
    QString permText() const;
    int permState() const;              // 0 chưa hỏi, 1 đã cho phép, 2 bị chặn, 3 không có micro
    void refreshPerm();
    void refreshCount();

    std::unique_ptr<NoiseMeter> meter_;
    NoiseStore store_;
    std::vector<NoiseResult> results_;
    State state_ = State::None;
    MicAccess lastAccess_ = MicAccess::Unknown;
    std::atomic<bool> cancel_{false};
    std::thread worker_;
    QTimer* tick_ = nullptr;
    qint64 startedMs_ = 0;
    Palette pal_ = sj::palette(false);

    QLabel* dot_ = nullptr;
    QLabel* vTitle_ = nullptr;
    QLabel* vSub_ = nullptr;
    QLabel* lvlWord_ = nullptr;
    QLabel* lvlDb_ = nullptr;
    NoiseGauge* gauge_ = nullptr;
    QPushButton* measureBtn_ = nullptr;
    QWidget* measureWrap_ = nullptr;
    QPushButton* settingsBtn_ = nullptr;
    QWidget* settingsWrap_ = nullptr;
    QLabel* tileVal_[3] = {};
    QLabel* tileSub_[3] = {};
    NoiseDots* dots_ = nullptr;
    QLabel* permLbl_ = nullptr;
    QLabel* permPill_ = nullptr;
    QWidget* sysWrap_ = nullptr;        // nút mở cài đặt quyền, chỉ hiện khi bị chặn
    QLabel* countLbl_ = nullptr;
    QBoxLayout* topLay_ = nullptr;
    bool narrow_ = false;
};

} // namespace sj
