// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Reading<T>: một số đo kèm nguồn, chất lượng, lý do thiếu và giới hạn (đặc tả 02 §1).
// Không dùng optional::value() (macOS 10.13 không có): đọc bằng *r, valueOr, has().
#pragma once
#include <cstdint>
#include <optional>

namespace sj {

enum class Source : uint8_t {
    None,            // chưa có số
    BatteryGauge,    // bộ quản lý pin
    CpuSensor,       // cảm biến CPU
    AcpiZone,        // vùng nhiệt ACPI
    OsThermalState,  // mức nhiệt hệ điều hành báo
    OsCounters,      // bộ đếm hệ điều hành
    OsPowerApi,      // số hệ điều hành báo về nguồn điện
    SysInfo,         // thông tin gần như tĩnh (registry, sysctl, /proc)
    StorageApi,      // thuộc tính thiết bị lưu trữ
    Derived          // tính từ số khác
};

enum class Quality : uint8_t { Measured, Estimated };

// Vì sao thiếu số (khớp sáu loại của tài liệu 03).
enum class Reason : uint8_t {
    None,              // có số
    NotReported,       // KTC: máy này không báo
    OsDenied,          // hệ điều hành không cho đọc ở quyền thường
    NeedsAdmin,        // QT: cần quyền quản trị
    NeedsVendor,       // NSX: cần phần mềm hay giao diện riêng của hãng
    NotSupportedHere,  // KH: hệ điều hành hoặc đời này không có số ấy
    ReadFailed,        // đọc lỗi hay quá giờ lúc này
    NotRead            // chưa đọc
};

// Giới hạn đi kèm một số CÓ giá trị (loại MP).
enum LimitFlag : uint16_t {
    kLimNone = 0,
    kLimRelative = 1u << 0,         // chỉ có tỷ lệ so với tối đa
    kLimSystemDriveOnly = 1u << 1,  // chỉ ổ hệ thống
    kLimFirstBatteryOnly = 1u << 2, // máy nhiều pin: chỉ pin đầu tiên
    kLimProcsSkipped = 1u << 3,     // bỏ tiến trình không mở được
    kLimIoNotDiskOnly = 1u << 4,    // I/O theo tiến trình có thể gồm cả mạng
    kLimSensorUncertain = 1u << 5,  // vùng nhiệt ACPI, chưa chắc là CPU
    kLimOsEstimate = 1u << 6        // số do hệ điều hành ước tính
};

template <class T>
struct Reading {
    std::optional<T> v;
    Source source = Source::None;
    Quality quality = Quality::Measured;
    Reason missing = Reason::NotRead;   // chỉ có nghĩa khi !v
    uint16_t limits = kLimNone;         // chỉ có nghĩa khi v

    bool has() const { return v.has_value(); }
    explicit operator bool() const { return has(); }
    const T& operator*() const { return *v; }
    T valueOr(T d) const { return v ? *v : d; }

    static Reading measured(T x, Source s, uint16_t lim = kLimNone) {
        Reading r; r.v = x; r.source = s; r.missing = Reason::None; r.limits = lim; return r;
    }
    static Reading estimated(T x, Source s, uint16_t lim = kLimNone) {
        Reading r = measured(x, s, lim); r.quality = Quality::Estimated; return r;
    }
    static Reading absent(Reason why) {
        Reading r; r.missing = why; return r;
    }

    // Cầu nối cho mã thử và đoạn chuyển tiếp: gán số trần = đo được, nguồn None.
    Reading& operator=(const T& x) {
        v = x; source = Source::None; quality = Quality::Measured; missing = Reason::None; limits = kLimNone;
        return *this;
    }

    // Bất biến: có số thì không có lý do thiếu, có nguồn, không có giới hạn rác; không số thì có lý do.
    bool valid() const {
        if (v) return missing == Reason::None && source != Source::None;
        return missing != Reason::None && limits == 0 && quality == Quality::Measured;
    }
};

} // namespace sj
