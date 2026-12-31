// Copyright (c) 2026 CxxIME Contributors. Apache License 2.0.

#ifndef CXXIME_INSTALLER_LEGACY_CLEANUP_H_
#define CXXIME_INSTALLER_LEGACY_CLEANUP_H_

#include <string>

#include <windows.h>

namespace cxxime {
namespace installer {

enum class CleanupResult {
    kDone = 0,
    kFailed = 1,
    kConflict = 2,
    kReboot = 3,
    kRebootConflict = 4,
};

struct LegacyEnvironment {
    HKEY machine;
    HKEY user;
    std::wstring native;
    std::wstring wow64;
    bool (*schedule_delete)(const std::wstring&);
    void (*unload)(DWORD);
};

CleanupResult cleanup_legacy_ime(const std::wstring& root, const LegacyEnvironment& env);
int cleanup_legacy_ime(const wchar_t* install_root);

} // namespace installer
} // namespace cxxime

#endif // CXXIME_INSTALLER_LEGACY_CLEANUP_H_
