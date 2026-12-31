// Copyright (c) 2026 CxxIME Contributors. Apache License 2.0.

#include <fstream>
#include <string>
#include <vector>

#include <windows.h>

#include "legacy_cleanup.h"
#include "support/testutil.h"

namespace {

using cxxime::installer::cleanup_legacy_ime;
using cxxime::installer::CleanupResult;
using cxxime::installer::LegacyEnvironment;

std::vector<std::wstring> scheduled;
std::vector<DWORD> unloaded;
std::wstring fail_path;
std::wstring guard;

bool schedule_delete(const std::wstring& path) {
    ASSERT_NE(GetFileAttributesW(guard.c_str()), INVALID_FILE_ATTRIBUTES);
    if (path == fail_path) {
        return false;
    }
    scheduled.push_back(path);
    return true;
}

void unload(DWORD id) { unloaded.push_back(id); }

HKEY create_key(HKEY parent, const wchar_t* name) {
    HKEY key = nullptr;
    DWORD disposition = 0;
    ASSERT_EQ(RegCreateKeyExW(parent, name, 0, nullptr, REG_OPTION_VOLATILE, KEY_ALL_ACCESS,
                              nullptr, &key, &disposition),
              ERROR_SUCCESS);
    ASSERT_EQ(disposition, REG_CREATED_NEW_KEY);
    return key;
}

void write_string(HKEY key, const wchar_t* name, const std::wstring& value) {
    ASSERT_EQ(RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                             static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t))),
              ERROR_SUCCESS);
}

void add_layout(HKEY layouts, const wchar_t* id, const std::wstring& file) {
    HKEY key = create_key(layouts, id);
    write_string(key, L"Ime File", file);
    write_string(key, L"Layout Text", L"CxxIME");
    RegCloseKey(key);
}

bool exists(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

struct Fixture {
    std::wstring key;
    std::wstring root;
    std::wstring native;
    std::wstring pending;
    std::wstring old_pending;
    HKEY registry;
    HKEY layouts;
    HKEY preload;
    LegacyEnvironment env;
    wchar_t module[MAX_PATH] = {};

    Fixture() {
        scheduled.clear();
        unloaded.clear();
        fail_path.clear();
        wchar_t temp[MAX_PATH] = {};
        ASSERT_TRUE(GetTempPathW(ARRAYSIZE(temp), temp) > 0);
        const auto name = L"cxxime-cleanup-" + std::to_wstring(GetCurrentProcessId());
        root = std::wstring(temp) + name;
        ASSERT_TRUE(CreateDirectoryW(root.c_str(), nullptr));
        key = L"Software\\" + name;
        registry = create_key(HKEY_CURRENT_USER, key.c_str());
        layouts = create_key(registry, L"SYSTEM\\CurrentControlSet\\Control\\Keyboard Layouts");
        preload = create_key(registry, L"Keyboard Layout\\Preload");
        env = {registry, registry, root + L"\\native", root + L"\\wow64", schedule_delete, unload};
        ASSERT_TRUE(CreateDirectoryW(env.native.c_str(), nullptr));
        ASSERT_TRUE(CreateDirectoryW(env.wow64.c_str(), nullptr));
        native = env.native + L"\\cxxime.ime";
        pending = root + L"\\maintenance\\ime-0.6.2.12345678-x64.pending";
        old_pending = root + L"\\.cxxime-ime-x86.pending";
        guard = root + L"\\.cxxime-ime-remove-pending";
        ASSERT_TRUE(GetModuleFileNameW(nullptr, module, ARRAYSIZE(module)) > 0);

        ASSERT_TRUE(CreateDirectoryW((root + L"\\maintenance").c_str(), nullptr));
    }

    ~Fixture() {
        RegCloseKey(layouts);
        RegCloseKey(preload);
        RegCloseKey(registry);
        ASSERT_EQ(RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str()), ERROR_SUCCESS);
        ASSERT_TRUE(RemoveDirectoryW((root + L"\\maintenance").c_str()));
        ASSERT_TRUE(RemoveDirectoryW(env.native.c_str()));
        ASSERT_TRUE(RemoveDirectoryW(env.wow64.c_str()));
        ASSERT_TRUE(RemoveDirectoryW(root.c_str()));
    }
};

} // namespace

TEST(LegacyCleanup, only_old_layouts_and_their_preloads_are_removed) {
    Fixture f;
    add_layout(f.layouts, L"E0200804", L"cxxime.ime");
    add_layout(f.layouts, L"E0010804", f.native);
    add_layout(f.layouts, L"E0210804", L"other.ime");
    add_layout(f.layouts, L"E0200409", L"cxxime.ime");
    add_layout(f.layouts, L"00000804", L"cxxime.ime");
    write_string(f.preload, L"1", L"00000409");
    write_string(f.preload, L"2", L"e0200804");
    write_string(f.preload, L"3", L"E0210804");
    write_string(f.preload, L"4", L"E0010804");

    ASSERT_TRUE(cleanup_legacy_ime(f.root, f.env) == CleanupResult::kDone);
    ASSERT_TRUE(unloaded.empty());
    ASSERT_TRUE(CopyFileW(f.module, f.native.c_str(), TRUE));
    ASSERT_TRUE(CopyFileW(f.module, f.pending.c_str(), TRUE));
    ASSERT_TRUE(cleanup_legacy_ime(f.root, f.env) == CleanupResult::kDone);
    ASSERT_TRUE(!exists(f.native) && !exists(f.pending));
    ASSERT_TRUE(scheduled.empty() && !exists(guard));
    ASSERT_EQ(unloaded.size(), 2u);
    for (const auto* name : {L"2", L"4"}) {
        ASSERT_EQ(RegQueryValueExW(f.preload, name, nullptr, nullptr, nullptr, nullptr),
                  ERROR_FILE_NOT_FOUND);
    }
    for (const auto* name : {L"1", L"3"}) {
        ASSERT_EQ(RegQueryValueExW(f.preload, name, nullptr, nullptr, nullptr, nullptr),
                  ERROR_SUCCESS);
    }
    for (const auto* id : {L"E0210804", L"E0200409", L"00000804"}) {
        ASSERT_EQ(
            RegGetValueW(f.layouts, id, L"Ime File", RRF_RT_REG_SZ, nullptr, nullptr, nullptr),
            ERROR_SUCCESS);
    }
    ASSERT_TRUE(cleanup_legacy_ime(f.root, f.env) == CleanupResult::kDone);
    ASSERT_EQ(unloaded.size(), 2u);
}

TEST(LegacyCleanup, conflicting_modules_and_pending_sources_preserve_the_layout) {
    Fixture f;
    add_layout(f.layouts, L"E0200804", L"cxxime.ime");
    write_string(f.preload, L"1", L"E0200804");
    for (const auto& path : {f.native, f.pending, f.old_pending}) {
        std::ofstream(path.c_str()) << "unknown";
        ASSERT_TRUE(cleanup_legacy_ime(f.root, f.env) == CleanupResult::kConflict);
        ASSERT_TRUE(exists(path));
        ASSERT_TRUE(unloaded.empty() && scheduled.empty());
        ASSERT_EQ(RegQueryValueExW(f.preload, L"1", nullptr, nullptr, nullptr, nullptr),
                  ERROR_SUCCESS);
        ASSERT_TRUE(DeleteFileW(path.c_str()));
    }
}

TEST(LegacyCleanup, mixed_conflict_removes_only_confirmed_legacy_components) {
    Fixture f;
    add_layout(f.layouts, L"E0200804", L"cxxime.ime");
    ASSERT_TRUE(CopyFileW(f.module, f.native.c_str(), TRUE));
    ASSERT_TRUE(CopyFileW(f.module, f.pending.c_str(), TRUE));
    std::ofstream(f.old_pending.c_str()) << "unknown";
    ASSERT_TRUE(cleanup_legacy_ime(f.root, f.env) == CleanupResult::kConflict);
    ASSERT_TRUE(!exists(f.pending) && !exists(f.native));
    ASSERT_EQ(unloaded.size(), 1u);
    ASSERT_EQ(unloaded.front(), 0xE0200804u);
    ASSERT_TRUE(exists(f.old_pending));
    ASSERT_TRUE(DeleteFileW(f.old_pending.c_str()));
}

TEST(LegacyCleanup, failed_reboot_queue_keeps_guard_and_allows_retry) {
    Fixture f;
    ASSERT_TRUE(CopyFileW(f.module, f.native.c_str(), TRUE));
    HANDLE lock = CreateFileW(f.native.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_EXISTING, 0, nullptr);
    ASSERT_TRUE(lock != INVALID_HANDLE_VALUE);
    fail_path = guard;
    ASSERT_TRUE(cleanup_legacy_ime(f.root, f.env) == CleanupResult::kFailed);
    ASSERT_TRUE(exists(guard));
    ASSERT_EQ(scheduled.size(), 1u);
    ASSERT_EQ(scheduled.front(), f.native);

    fail_path.clear();
    std::ofstream(f.old_pending.c_str()) << "unknown";
    ASSERT_TRUE(cleanup_legacy_ime(f.root, f.env) == CleanupResult::kRebootConflict);
    ASSERT_EQ(scheduled.size(), 3u);
    ASSERT_EQ(scheduled[1], f.native);
    ASSERT_EQ(scheduled.back(), guard);
    CloseHandle(lock);
    ASSERT_TRUE(DeleteFileW(f.old_pending.c_str()));

    ASSERT_TRUE(cleanup_legacy_ime(f.root, f.env) == CleanupResult::kReboot);
    ASSERT_TRUE(!exists(f.native));
    ASSERT_EQ(scheduled.size(), 4u);
    ASSERT_EQ(scheduled.back(), guard);
    ASSERT_TRUE(DeleteFileW(guard.c_str()));
}

RUN_ALL_TESTS()
