#pragma once

#include <windows.h>
#include <shellapi.h>

#include <cstddef>
#include <cstdint>
#include <string>

// Archive name/size/hashes, split parts, mirrors, manifest URLs and the extras catalog
// are generated from spec/medicat.json and spec/extras.json (tools/gen_spec.py).
#include "spec_generated.h"

namespace medicat {

struct MediCatReleaseInfo {
    const wchar_t* version = nullptr;          // e.g. L"v21.12"
    const wchar_t* archiveFileName = nullptr;  // e.g. L"MediCat.USB.v21.12.7z"
    uint64_t fullBytes = 0;
    const char* md5 = nullptr;                 // 32 hex digits
    const wchar_t* mirror1Url = nullptr;
    const wchar_t* mirror2Url = nullptr;
    const wchar_t* torrentUrl = nullptr;
    const wchar_t* magnetUrl = nullptr;
    const wchar_t* googleDriveUrl = nullptr;
    const wchar_t* megaUrl = nullptr;
    const char* sha256 = nullptr;              // 64 hex digits, checked after the MD5 when set
};

// Known MediCat USB releases selectable in Advanced options. Defined in downloads.cpp from the
// spec constants, which have internal linkage, so an inline table here could not point at them.
// Every entry pins an MD5 and a size; downloads.cpp checks that at compile time.
extern const MediCatReleaseInfo* const kMediCatReleases;
extern const size_t kMediCatReleaseCount;
inline constexpr size_t kDefaultMediCatReleaseIndex = 0;

inline bool HasReleaseUrl(const wchar_t* url) {
    return url != nullptr && url[0] != L'\0';
}

inline const MediCatReleaseInfo& DefaultMediCatRelease() {
    return kMediCatReleases[kDefaultMediCatReleaseIndex];
}

inline const MediCatReleaseInfo* FindMediCatRelease(const std::wstring& version) {
    for (size_t i = 0; i < kMediCatReleaseCount; ++i) {
        if (version == kMediCatReleases[i].version) {
            return &kMediCatReleases[i];
        }
    }
    return nullptr;
}

inline const MediCatReleaseInfo& ResolveMediCatRelease(const std::wstring& version) {
    if (const MediCatReleaseInfo* found = FindMediCatRelease(version)) {
        return *found;
    }
    return DefaultMediCatRelease();
}

inline uint64_t MediCatReleaseMinBytes(const MediCatReleaseInfo& release) {
    if (release.fullBytes == 0) {
        return 1;
    }
    return release.fullBytes * 95 / 100;
}

constexpr bool MediCatReleaseHasMd5(const MediCatReleaseInfo& release) {
    if (release.md5 == nullptr) {
        return false;
    }
    for (size_t i = 0; i < 32; ++i) {
        const char ch = release.md5[i];
        if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F'))) {
            return false;
        }
    }
    return release.md5[32] == '\0';
}

constexpr bool MediCatReleaseIsPinned(const MediCatReleaseInfo& release) {
    return release.fullBytes > 0 && MediCatReleaseHasMd5(release);
}

inline bool MediCatReleaseHasMirrors(const MediCatReleaseInfo& release) {
    return HasReleaseUrl(release.mirror1Url) || HasReleaseUrl(release.mirror2Url);
}

inline bool MediCatReleaseHasAltDownloads(const MediCatReleaseInfo& release) {
    return HasReleaseUrl(release.torrentUrl) || HasReleaseUrl(release.magnetUrl) ||
           HasReleaseUrl(release.googleDriveUrl) || HasReleaseUrl(release.megaUrl);
}

inline bool OpenBrowserUrl(const wchar_t* url) {
    if (!HasReleaseUrl(url)) {
        return false;
    }
    const HINSTANCE result =
        ShellExecuteW(nullptr, L"open", url, nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(result) > 32;
}

}  // namespace medicat
