// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/result.h"

namespace sj {

const char* errCodeName(ErrCode c) {
    switch (c) {
    case ErrCode::Ok: return "Ok";
    case ErrCode::FileNotFound: return "FileNotFound";
    case ErrCode::AccessDenied: return "AccessDenied";
    case ErrCode::DiskFull: return "DiskFull";
    case ErrCode::WriteFailed: return "WriteFailed";
    case ErrCode::ReadFailed: return "ReadFailed";
    case ErrCode::FileTooLarge: return "FileTooLarge";
    case ErrCode::FormatBad: return "FormatBad";
    case ErrCode::FormatNewer: return "FormatNewer";
    case ErrCode::FormatTailDamaged: return "FormatTailDamaged";
    case ErrCode::NetDisabled: return "NetDisabled";
    case ErrCode::NetUnreachable: return "NetUnreachable";
    case ErrCode::NetTimeout: return "NetTimeout";
    case ErrCode::NetTls: return "NetTls";
    case ErrCode::NetHttpStatus: return "NetHttpStatus";
    case ErrCode::ReplyTooLarge: return "ReplyTooLarge";
    case ErrCode::ReplyBadJson: return "ReplyBadJson";
    case ErrCode::ReplyBadField: return "ReplyBadField";
    case ErrCode::ReplyHostNotAllowed: return "ReplyHostNotAllowed";
    case ErrCode::OsApiFailed: return "OsApiFailed";
    case ErrCode::OsApiMissing: return "OsApiMissing";
    case ErrCode::NotSupportedHere: return "NotSupportedHere";
    case ErrCode::Cancelled: return "Cancelled";
    case ErrCode::Internal: return "Internal";
    }
    return "Internal";
}

Err makeErr(ErrCode code, const std::string& detail) {
    Err e;
    e.code = code;
    for (char ch : detail) {
        if (e.detail.size() >= 120) break;
        const unsigned char u = static_cast<unsigned char>(ch);
        e.detail += (u >= 0x20 && u < 0x7f) ? ch : '?';
    }
    return e;
}

} // namespace sj
