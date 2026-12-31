// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Cửa sổ chính theo khung Thiền viện Sư duyệt 06/12/2026: ảnh đầu, menu bên trái bảy mục, thanh trạng thái dưới cùng.
// Đọc số liệu 2 giây một lần khi cửa sổ mở,
// 30 giây một lần khi chạy nền.
#pragma once
#include "sampajanna/battery_view.h"
#include "sampajanna/calibration.h"
#include "sampajanna/health.h"
#include "sampajanna/history.h"
#include "sampajanna/perf.h"
#include "sampajanna/trace.h"
#include <deque>
#include "sampajanna/meditation.h"
#include "sampajanna/endtask.h"
#include "sampajanna/proclist.h"
#include "sampajanna/reader.h"
#include "sampajanna/top.h"
#include "sampajanna/adapt.h"
#include "service.h"
#include "theme.h"
#include "security.h"
#include "maintenance.h"
#include "widgets.h"
#include <QElapsedTimer>
#include <vector>
#include <QMainWindow>
#include <QPointer>
#include <memory>

class QCheckBox;
class QDialog;
class QLabel;
class QStackedWidget;
class QTableWidget;
class QTimer;
class QProgressBar;
class QSystemTrayIcon;
class QBoxLayout;
class QPushButton;
class QVBoxLayout;
class QHBoxLayout;
class QGridLayout;
class QFrame;
class QProgressBar;
class QToolButton;

namespace sj {

class HistoryChart;
class BatteryChart;
class PerfChart;
class HeaderBar;
class NoisePage;
class AlertsPage;
class UpdatePage;
class UpdatePage;
class CompactView;
class DeskWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;
    void markCleanExit();   // dấu thoát êm khi máy tắt hay đăng xuất
    void openPage(const QString& name);   // mã trang của core/pages (tong-quan, may, pin, canh-bao, cai-dat...)
    static QIcon appIcon();
    bool compact() const { return compact_ != nullptr; }
    void enterCompact(int resource = -1);   // -1: mục đã chọn lần trước
    void leaveCompact();
    bool cursorOnWidget() const;   // con trỏ đang ở trên ô nhỏ (macOS: bấm ô nhỏ không được bật cửa sổ chính)

protected:
    void showEvent(QShowEvent*) override;
    void hideEvent(QHideEvent*) override;
    void closeEvent(QCloseEvent*) override;
    void changeEvent(QEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mousePressEvent(QMouseEvent*) override;   // giữ chỗ trống của cửa sổ rồi rê thì kéo được cửa sổ
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;   // bấm đúp chỗ trống: thu gọn, hoặc mở rộng lại
    void keepTitleBarReachable();   // thanh tiêu đề không được nằm dưới thanh tác vụ hay ngoài màn hình
    bool onScreen() const;
    bool wasOnScreen_ = false;

private:
    void buildUi();
    void applyTheme();
    void updateBar();
    void onView();
    Config currentConfig() const;
    QString machineText() const;
    void onNotify(int kind, int severity, const QString& evidence, bool isSummary);
    void checkStale();
    MeditationConfig meditationConfig() const;
    bool confirmHibernate(bool enable);
    void watchHot();                    // theo số đo mới nhất; khi đang đếm lùi thì gọi mỗi giây
    void applySchedule();               // bật/tắt hành thiền khi bước qua mốc khung giờ (không ghi đè lựa chọn tay giữa khung)
    void watchLoad();
    void showCountdown(const HotStep& step);
    void closeCountdown();
    void setMeditating(bool on);
    void showNotice(const QString& title, const QString& body);
    void refresh();
    void refreshCalibration();
    void fillTable(QTableWidget* t, size_t n, bool full);
    void onProcHeaderClicked(int column);   // bấm tiêu đề cột: thêm tiêu chí xếp (tối đa 3)
    std::vector<sj::SortSpec> procSort_ = {{sj::SortKey::Score, false}};
    std::vector<sj::AppLoad> procShown_;     // các dòng đang hiện trong bảng tiến trình, theo thứ tự hiện
    void onProcContextMenu(const QPoint& pos); // chuột phải: kết thúc ứng dụng sau xác nhận
    QWidget* sideBar();
    QWidget* pageSoon(const char* titleKey, const char* textKey);
    void goTo(int page);
    void record();                      // thêm số mới vào đường nhỏ và biểu đồ
    void refreshOverview();
    void applyNarrow();
    void refreshMachine();                 // cửa sổ hẹp: menu chỉ biểu tượng, thẻ hai cột, đồ thị xuống dưới
    void toggleKhandha(int i);          // bấm một uẩn: mở dải chi tiết; bấm lần nữa thì thu lại
    void fillKhandhaDetail();
    QString dailyQuote(const char* group) const;
    void updateGraphs();                // đồ thị pin và hiệu suất (đọc số đo đã ghi)
    QWidget* pageOverview();
    QWidget* pageBattery();
    void refreshBattery();
    void layoutBatteryTiles(bool narrow);
    QWidget* pageApps();
    QWidget* pageConfig();
    QWidget* pageReminders();
    QWidget* pageCare();
    void refreshCare();
    void runMaintenance(MaintKind k);

    void applyCompactFlags(const QRect& geometry);   // cửa sổ thu gọn: bỏ thanh tiêu đề, "Luôn ở trên"; đầy đủ: khung như cũ
    void setWidgetOn(bool on);          // ô nhỏ trên màn hình: tạo hay bỏ, nhớ lựa chọn

    Service* service_ = nullptr;
    CompactView* compact_ = nullptr;    // khác rỗng: đang ở cửa sổ thu gọn
    Qt::WindowFlags fullFlags_;         // cờ cửa sổ lúc đầy đủ, trả lại nguyên khi mở rộng
    DeskWidget* desk_ = nullptr;        // khác rỗng: ô nhỏ đang bật
    bool widgetOn_ = false;
    bool widgetTop_ = true;
    int widgetSec_ = 5;                 // 2, 5, 10 giây
    QPointer<QCheckBox> widgetCheck_;
    QWidget* fullUi_ = nullptr;         // giao diện đầy đủ, cất tạm khi thu gọn
    QRect fullGeometry_, compactGeometry_;
    QSize fullMinimum_;
    bool fullWasMaximized_ = false;
    bool compactTop_ = false;
    int compactSpeed_ = 1;              // 1, 2, 5 giây; 0 tạm dừng
    int compactRes_ = 0;
    QPoint pressPos_;
    bool dragArmed_ = false;
    bool dragManual_ = false;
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
    QLabel* wordmark_ = nullptr;
    QLabel* motto_ = nullptr;
    QLabel* plainName_ = nullptr;
    Skin skin_ = Skin::Default;
    bool notify_ = true;
    bool meditating_ = false;   // chế độ hành thiền: tắt mọi tiếng và thông báo nổi
    QLabel* machineLbl_ = nullptr;

    std::vector<ProcSample> lastProcs_;   // danh sách tiến trình mới nhất (lần đọc thưa có thể không kèm)
    HotAction hotAction_ = HotAction::TextOnly;
    int hotThreshold_ = 90;               // ngưỡng nhiệt CPU để làm việc đã chọn: 80, 85, 90 hoặc 95 °C
    HotWatcher hot_;
    OverloadTracker overload_;
    QElapsedTimer mono_;                // đồng hồ đơn điệu cho đếm lùi và quá tải
    QTimer* countTimer_ = nullptr;
    QTimer* scheduleTimer_ = nullptr;   // kiểm khung giờ hành thiền mỗi 30 giây
    bool scheduled_ = false;            // có tự bật theo khung giờ không
    int scheduleStartMin_ = 22 * 60;    // khung giờ, tính theo phút trong ngày
    int scheduleEndMin_ = 7 * 60;
    int scheduleState_ = -1;            // trạng thái khung lần kiểm trước: -1 chưa biết, 0 ngoài, 1 trong
    QDialog* countDlg_ = nullptr;
    QLabel* countLbl_ = nullptr;
    bool hotFailed_ = false;            // hệ điều hành đã từ chối cho ngủ
    bool throttleFailed_ = false;       // hệ điều hành không cho hạ tốc độ CPU

    QTimer* staleTimer_ = nullptr;
    QSystemTrayIcon* tray_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    AlertsPage* alerts_ = nullptr;    // tab Cảnh báo
    UpdatePage* update_ = nullptr;    // tab Cập nhật
    QLabel* updateDot_ = nullptr;     // chấm vàng trên menu khi có bản mới
    bool updateAuto_ = true;          // tự kiểm bản mới theo lịch (Config::updateEnabled)
    NoisePage* noise_ = nullptr;      // tab Độ ồn (cũng có mục trong Cài đặt)
    QPushButton* nav_[8] = {};
    QLabel* sentence_ = nullptr;
    QLabel* stateTitle_ = nullptr;
    QLabel* stateIcon_ = nullptr;
    QLabel* footDot_ = nullptr;
    QLabel* footText_ = nullptr;
    QLabel* footMic_ = nullptr;   // "Micro đang mở" khi nghe trực tiếp ở tab Độ ồn
    QLabel* tileIcon_[5] = {};
    QLabel* tileName_[5] = {};
    QLabel* tileVal_[5] = {};
    QLabel* tileSub_[5] = {};
    Sparkline* spark_[5] = {};
    QFrame* tileBox_[5] = {};
    QFrame* khCard_[5] = {};
    QLabel* khName_[5] = {};
    QLabel* khDesc_[5] = {};
    QGridLayout* khGrid_ = nullptr;
    QGridLayout* tileGrid_ = nullptr;
    QBoxLayout* lowLay_ = nullptr;
    QFrame* exStrip_ = nullptr;
    QLabel* exVal_[3] = {};
    QLabel* exSub_[3] = {};
    int khOpen_ = -1;
    bool narrow_ = false;
    QFrame* sidebar_ = nullptr;
    QWidget* sideFoot_ = nullptr;
    QLabel* quote_ = nullptr;
    QLabel* selfTag_ = nullptr;
    QString quoteKey_;
    QLabel* updated_ = nullptr;
    QPushButton* perfChip_[3] = {};
    QLabel* topIcon_[10] = {};
    QLabel* topImp_[10] = {};
    SelfUsage selfPrev_;
    bool haveSelfPrev_ = false;
    qint64 selfPrevAt_ = 0;
    double selfCpu_ = -1, selfRamMb_ = -1;
    double selfCpu5_ = -1;                              // CPU trung bình 5 phút, để thẻ không báo oan vì một lúc thao tác
    std::deque<std::pair<qint64, double>> selfHist_;     // (mili giây, tổng giây CPU), giữ 5 phút
    QLabel* khandhaIcon_[5] = {};
    TrendChart* trend_ = nullptr;
    QLabel* trendTitle_ = nullptr;
    QLabel* topName_[10] = {};
    QLabel* topCpu_[10] = {};
    QLabel* topRam_[10] = {};
    std::deque<TrendPoint> trendData_;
    std::deque<double> sparkData_[4];
    int trendHours_ = 1;
    QTableWidget* apps_ = nullptr;
    // Tab Bảo trì
    Maintenance* maint_ = nullptr;
    QLabel* careRes_[2] = {};        // dòng kết quả (chấm màu + chữ)
    QLabel* careSub_[2] = {};        // lần cuối + mô tả
    QPushButton* careGo_[2] = {};
    QPushButton* careStop_ = nullptr;
    QLabel* careMemRes_ = nullptr; QLabel* careMemSub_ = nullptr; QLabel* careMemTop_ = nullptr;
    QProgressBar* careMemBar_ = nullptr; QPushButton* careMemGo_ = nullptr; QPushButton* careMemProcs_ = nullptr;
    bool careMemBusy_ = false; qint64 careMemFreeBefore_ = -1, careMemFreeAfter_ = -1; QString careMemAt_;
    void runMemTrim();
    QStringList memTop2_; bool memHigh_ = false;
    QProgressBar* careBar_ = nullptr;
    QLabel* careReco_ = nullptr;
    QVBoxLayout* careHistLay_ = nullptr;
    QWidget* careHistBody_ = nullptr;
    QToolButton* careHistBtn_ = nullptr;
    QString careHistKey_;
    qint64 gPerfT_ = -1, gBattT_ = -1;   // dấu của lần dựng đồ thị gần nhất (chỉ dựng lại khi đổi)
    int gPerfH_ = -1, gBattH_ = -1;
    // Tab Máy: bốn thẻ thông tin, câu dưới tiêu đề, dòng chỉ dẫn (mẫu duyệt 08/12/2026)
    QLabel* mLine_ = nullptr;
    QFrame* mBox_[4] = {};
    QLabel* mVal_[4] = {};
    QLabel* mSub_[4] = {};
    QLabel* mSec_ = nullptr;
    QGridLayout* mGrid_ = nullptr;
    SecurityProbe* secProbe_ = nullptr;
    // Tab Pin (mẫu duyệt 08/12/2026)
    QLabel* bSub_ = nullptr;
    QLabel* bDot_ = nullptr;
    QLabel* bVerdict_ = nullptr;
    QLabel* bVerdictSub_ = nullptr;
    QFrame* bTile_[5] = {};
    QLabel* bVal_[5] = {};
    QLabel* bSubT_[5] = {};
    QLabel* bBadge_[5] = {};
    QProgressBar* bBar_ = nullptr;
    QPushButton* bDays_ = nullptr;
    QGridLayout* bGrid_ = nullptr;
    QBoxLayout* bLow_ = nullptr;
    QLabel* bAdvice_ = nullptr;
    QLabel* calState_ = nullptr;
    QWidget* calBody_ = nullptr;
    QPushButton* calToggle_ = nullptr;
    std::optional<HealthDrop> bDrop_;
    HistoryChart* chart_ = nullptr;
    BatteryChart* batt_ = nullptr;   // đường pin kiểu điện tim
    PerfChart* perf_ = nullptr;      // hiệu suất
    std::deque<TracePoint> battPct_, battCharge_;   // mỗi 30 giây một điểm, tối đa 24 giờ, chỉ trong bộ nhớ
    std::deque<PerfSample> perfData_;
    int battHours_ = 24, perfHours_ = 24;
    qint64 histAt_ = 0;                // lần cuối đọc tệp lịch sử pin (giây)
    QString iconKey_, stateKey_;       // dấu vết màu đã vẽ biểu tượng; đổi thì mới dựng lại (tiết kiệm CPU)
    QLabel* calSteps_[4] = {};
    QLabel* calNote_ = nullptr;
    QPushButton* calStart_ = nullptr;
    QPushButton* calCancel_ = nullptr;
};

} // namespace sj
