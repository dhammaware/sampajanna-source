// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Tệp khoá=giá trị của ứng dụng (đặc tả 02 mục 6.2, 6.5): cau-hinh.ini và may.ini.
// Dòng đầu "# sj-<tên> <số phiên bản>"; khoá [a-z0-9._]+; khoá lạ và chú thích được giữ khi ghi lại;
// khoá trùng lấy dòng sau; tệp lớn hơn 64 KiB bị bỏ qua cả tệp; tệp do bản mới hơn ghi thì chỉ đọc.
#pragma once
#include "sampajanna/result.h"
#include <cstdint>
#include <string>
#include <vector>

namespace sj {

class KvFile {
public:
    static constexpr size_t kMaxBytes = 64 * 1024;

    // name: "cau-hinh" hay "may"; version: phiên bản mà bản ứng dụng này hiểu.
    KvFile(std::string name, int version) : name_(std::move(name)), version_(version) {}

    // Đọc từ nội dung. Tệp quá lớn: bỏ qua cả tệp, trả FileTooLarge (đối tượng trống, ghi được).
    Result<void> parse(const std::string& text);
    // Đọc từ đường dẫn. Không có tệp: trống, trả thành công.
    Result<void> load(const std::string& path);

    bool has(const std::string& key) const;
    std::string get(const std::string& key, const std::string& def = std::string()) const;
    // Giá trị sai kiểu hay ngoài miền: trả mặc định và tăng rangeErrors().
    int64_t getInt(const std::string& key, int64_t def, int64_t lo, int64_t hi) const;
    bool getBool(const std::string& key, bool def) const;   // chỉ nhận "0" và "1"
    double getDouble(const std::string& key, double def, double lo, double hi) const;
    // Giá trị phải thuộc danh sách; không thì trả mặc định và tăng rangeErrors().
    std::string getEnum(const std::string& key, const std::vector<std::string>& allowed, const std::string& def) const;

    void set(const std::string& key, const std::string& value);
    void setInt(const std::string& key, int64_t v);
    void setBool(const std::string& key, bool v);
    void setDouble(const std::string& key, double v);   // dấu chấm, không phụ thuộc locale
    void erase(const std::string& key);

    bool newerThanKnown() const { return fileVersion_ > version_; }   // chỉ đọc, không ghi lại
    int fileVersion() const { return fileVersion_; }
    int skippedLines() const { return skipped_; }
    int rangeErrors() const { return rangeErrors_; }

    std::string serialize() const;
    // Ghi nguyên tử. Tệp do bản mới hơn ghi: không ghi, trả FormatNewer.
    Result<void> save(const std::string& path) const;

private:
    struct Line { bool isPair = false; std::string key, value, raw; };
    int find(const std::string& key) const;
    std::string name_;
    int version_;
    int fileVersion_ = 0;
    int skipped_ = 0;
    mutable int rangeErrors_ = 0;
    std::vector<Line> lines_;
};

} // namespace sj
