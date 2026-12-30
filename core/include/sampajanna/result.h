// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Result<T>, Err, ErrCode (đặc tả 03 mục 6.2). Tự cài, không dùng std::variant hay optional::value
// (macOS 10.13 không có). Lõi không ném ngoại lệ: lỗi do ứng dụng trả bằng Result.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace sj {

enum class ErrCode : uint16_t {
    Ok = 0,
    // tệp
    FileNotFound, AccessDenied, DiskFull, WriteFailed, ReadFailed, FileTooLarge,
    FormatBad, FormatNewer, FormatTailDamaged,
    // mạng và cập nhật
    NetDisabled, NetUnreachable, NetTimeout, NetTls, NetHttpStatus,
    ReplyTooLarge, ReplyBadJson, ReplyBadField, ReplyHostNotAllowed,
    // hệ điều hành
    OsApiFailed, OsApiMissing, NotSupportedHere,
    // khác
    Cancelled, Internal
};

// Tên mã bằng chữ ASCII ("DiskFull"), dùng trong nhật ký chẩn đoán.
const char* errCodeName(ErrCode c);

// detail: ASCII, không đường dẫn thật, tối đa 120 ký tự.
struct Err {
    ErrCode code = ErrCode::Ok;
    std::string detail;
};

// Dựng Err có detail đã làm sạch: chỉ giữ ký tự in được của ASCII, cắt còn 120 ký tự.
Err makeErr(ErrCode code, const std::string& detail = std::string());

template <class T>
class Result {
public:
    static Result ok(T v) { Result r; r.v_ = std::move(v); return r; }
    static Result fail(Err e) {
        Result r; r.e_ = std::move(e);
        if (r.e_.code == ErrCode::Ok) r.e_.code = ErrCode::Internal;   // thất bại không được mang mã Ok
        return r;
    }
    bool ok() const { return v_.has_value(); }
    explicit operator bool() const { return ok(); }
    const T& operator*() const { return *v_; }   // chỉ gọi khi ok()
    T& operator*() { return *v_; }
    const Err& error() const { return e_; }

private:
    std::optional<T> v_;
    Err e_;
};

template <>
class Result<void> {
public:
    static Result done() { return Result(); }   // thành công (tên khác ok() vì trùng hàm thành viên)
    static Result fail(Err e) {
        Result r; r.failed_ = true; r.e_ = std::move(e);
        if (r.e_.code == ErrCode::Ok) r.e_.code = ErrCode::Internal;
        return r;
    }
    bool ok() const { return !failed_; }
    explicit operator bool() const { return ok(); }
    const Err& error() const { return e_; }

private:
    bool failed_ = false;
    Err e_;
};

} // namespace sj
