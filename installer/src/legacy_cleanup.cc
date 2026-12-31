// Copyright (c) 2026 CxxIME Contributors. Apache License 2.0.

#include "legacy_cleanup.h"

#include <cwchar>
#include <string>
#include <vector>

#include <cxxime/text_service_profile.h>

#include "installer_lifecycle_internal.h"

namespace cxxime {
namespace installer {
namespace {

constexpr wchar_t kLayouts[] = L"SYSTEM\\CurrentControlSet\\Control\\Keyboard Layouts";
constexpr wchar_t kPreload[] = L"Keyboard Layout\\Preload";

bool remove_preload_entries(HKEY preload, const wchar_t* layout) {
    if (!preload) {
        return true;
    }

    std::vector<std::wstring> matches;
    for (DWORD index = 0;; ++index) {
        wchar_t name[32];
        DWORD length = ARRAYSIZE(name);
        const LONG status =
            RegEnumValueW(preload, index, name, &length, nullptr, nullptr, nullptr, nullptr);
        if (status == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (status == ERROR_MORE_DATA) {
            continue;
        }
        if (status != ERROR_SUCCESS) {
            return false;
        }
        if (!length || wcsspn(name, L"0123456789") != length) {
            continue;
        }

        wchar_t value[9] = {};
        DWORD size = sizeof(value);
        if (RegGetValueW(preload, nullptr, name, RRF_RT_REG_SZ, nullptr, value, &size) ==
                ERROR_SUCCESS &&
            size == sizeof(value) && _wcsicmp(value, layout) == 0) {
            matches.emplace_back(name);
        }
    }
    for (const auto& name : matches) {
        if (RegDeleteValueW(preload, name.c_str()) != ERROR_SUCCESS) {
            return false;
        }
    }
    return true;
}

bool is_legacy_module(const std::wstring& path, const wchar_t* original_name) {
    DWORD ignored = 0;
    const DWORD size = GetFileVersionInfoSizeW(path.c_str(), &ignored);
    if (!size) {
        return false;
    }
    std::vector<BYTE> info(size);
    if (!GetFileVersionInfoW(path.c_str(), 0, size, info.data())) {
        return false;
    }
    auto matches = [&](const wchar_t* key, const wchar_t* expected) {
        void* value = nullptr;
        UINT length = 0;
        return VerQueryValueW(info.data(), key, &value, &length) && length > wcslen(expected) &&
               _wcsnicmp(static_cast<const wchar_t*>(value), expected, wcslen(expected) + 1) == 0;
    };
    return matches(L"\\StringFileInfo\\080404B0\\ProductName", L"CxxIME") &&
           matches(L"\\StringFileInfo\\080404B0\\OriginalFilename", original_name);
}

struct LegacyFiles {
    std::vector<std::wstring> pending;
    std::vector<std::wstring> installed;
    bool conflict = false;
};

bool collect_module(const std::wstring& path, const wchar_t* original,
                    std::vector<std::wstring>& paths, bool& conflict) {
    const DWORD attrs = GetFileAttributesW(path.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        return GetLastError() == ERROR_FILE_NOT_FOUND;
    }
    if ((attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
        !is_legacy_module(path, original)) {
        conflict = true;
        return true;
    }
    paths.push_back(path);
    return true;
}

bool collect_files(const std::wstring& root, const std::wstring& arch,
                   const std::wstring& system_dir, LegacyFiles& files) {
    const std::wstring original = L"cxxime_ime_" + arch + L".ime";
    if (!collect_module(system_dir + L"\\cxxime.ime", original.c_str(), files.installed,
                        files.conflict) ||
        !collect_module(root + L"\\.cxxime-ime-" + arch + L".pending", original.c_str(),
                        files.pending, files.conflict)) {
        return false;
    }
    const std::wstring maintenance = root + L"\\maintenance\\";
    const std::wstring pattern = maintenance + L"ime-*-" + arch + L".pending";
    WIN32_FIND_DATAW entry = {};
    HANDLE find = FindFirstFileW(pattern.c_str(), &entry);
    if (find == INVALID_HANDLE_VALUE) {
        return GetLastError() == ERROR_FILE_NOT_FOUND;
    }
    do {
        if (!collect_module(maintenance + entry.cFileName, original.c_str(), files.pending,
                            files.conflict)) {
            FindClose(find);
            return false;
        }
    } while (FindNextFileW(find, &entry));
    const DWORD error = GetLastError();
    FindClose(find);
    return error == ERROR_NO_MORE_FILES;
}

CleanupResult remove_legacy_layouts(HKEY layouts, HKEY preload, const std::wstring& native,
                                    std::vector<DWORD>& removed, bool& conflict) {
    std::vector<std::wstring> matches;
    const std::wstring path = native + L"\\cxxime.ime";
    for (DWORD index = 0;; ++index) {
        wchar_t name[256] = {};
        DWORD length = ARRAYSIZE(name);
        const LONG status =
            RegEnumKeyExW(layouts, index, name, &length, nullptr, nullptr, nullptr, nullptr);
        if (status == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (status != ERROR_SUCCESS) {
            return CleanupResult::kFailed;
        }
        if (length != 8 || wcsspn(name, L"0123456789abcdefABCDEF") != length) {
            continue;
        }
        const DWORD id = wcstoul(name, nullptr, 16);
        if ((id & 0xf000ffff) != (0xe0000000 | kTextServiceLanguageId)) {
            continue;
        }
        wchar_t file[MAX_PATH] = {};
        DWORD size = sizeof(file);
        const LONG result =
            RegGetValueW(layouts, name, L"Ime File", RRF_RT_REG_SZ, nullptr, file, &size);
        if (result == ERROR_FILE_NOT_FOUND) {
            continue;
        }
        if (result == ERROR_MORE_DATA || result == ERROR_UNSUPPORTED_TYPE ||
            result == ERROR_DATATYPE_MISMATCH) {
            continue;
        }
        if (result != ERROR_SUCCESS) {
            return CleanupResult::kFailed;
        }
        if (_wcsicmp(file, L"cxxime.ime") != 0 && _wcsicmp(file, path.c_str()) != 0) {
            continue;
        }
        // Both ImmInstallIMEW and the manual fallback used the product description.
        wchar_t text[64] = {};
        size = sizeof(text);
        const LONG text_result =
            RegGetValueW(layouts, name, L"Layout Text", RRF_RT_REG_SZ, nullptr, text, &size);
        if (text_result == ERROR_FILE_NOT_FOUND || text_result == ERROR_MORE_DATA ||
            text_result == ERROR_UNSUPPORTED_TYPE || text_result == ERROR_DATATYPE_MISMATCH) {
            conflict = true;
            continue;
        }
        if (text_result != ERROR_SUCCESS) {
            return CleanupResult::kFailed;
        }
        if (_wcsicmp(text, L"CxxIME") != 0) {
            conflict = true;
            continue;
        }
        matches.emplace_back(name);
    }
    for (const auto& name : matches) {
        if (!remove_preload_entries(preload, name.c_str()) ||
            RegDeleteKeyW(layouts, name.c_str()) != ERROR_SUCCESS) {
            return CleanupResult::kFailed;
        }
        removed.push_back(wcstoul(name.c_str(), nullptr, 16));
    }
    return CleanupResult::kDone;
}

CleanupResult cleanup_layouts(const LegacyEnvironment& env) {
    HKEY layouts = nullptr;
    if (RegOpenKeyExW(env.machine, kLayouts, 0, KEY_READ, &layouts) != ERROR_SUCCESS) {
        return CleanupResult::kFailed;
    }
    HKEY preload = nullptr;
    const LONG status =
        RegOpenKeyExW(env.user, kPreload, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &preload);
    std::vector<DWORD> removed;
    bool conflict = false;
    const auto result = status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND
                            ? remove_legacy_layouts(layouts, preload, env.native, removed, conflict)
                            : CleanupResult::kFailed;
    if (preload) {
        RegCloseKey(preload);
    }
    RegCloseKey(layouts);
    for (DWORD id : removed) {
        env.unload(id);
    }
    return result == CleanupResult::kDone && conflict ? CleanupResult::kConflict : result;
}

bool regular_file_or_absent(const std::wstring& path, bool& present) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    present = attributes != INVALID_FILE_ATTRIBUTES;
    if (!present) {
        return GetLastError() == ERROR_FILE_NOT_FOUND;
    }
    return !(attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}

bool ensure_removal_marker(const std::wstring& marker) {
    // Older installers check existence only. Never overwrite an existing reboot guard.
    HANDLE file = CreateFileW(marker.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    CloseHandle(file);
    return true;
}

bool schedule_delete(const std::wstring& path) {
    return MoveFileExW(path.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT) != FALSE;
}

void unload_layout(DWORD id) {
    UnloadKeyboardLayout(reinterpret_cast<HKL>(static_cast<ULONG_PTR>(id)));
}

} // namespace

CleanupResult cleanup_legacy_ime(const std::wstring& root, const LegacyEnvironment& env) {
    LegacyFiles files;
    const std::wstring marker = root + L"\\.cxxime-ime-remove-pending";
    const std::wstring update = root + L"\\.cxxime-ime-update";
    bool guarded = false;
    bool updating = false;
    if (!lifecycle_internal::ensure_maintenance_directory(root, nullptr) ||
        !regular_file_or_absent(marker, guarded) || !regular_file_or_absent(update, updating) ||
        !collect_files(root, L"x64", env.native, files) ||
        !collect_files(root, L"x86", env.wow64, files)) {
        return CleanupResult::kFailed;
    }
    // The old files themselves survive an interrupted upgrade. No new lifecycle state is needed.
    if (files.installed.empty() && files.pending.empty() && !updating && !guarded) {
        return files.conflict ? CleanupResult::kConflict : CleanupResult::kDone;
    }
    const auto layouts = cleanup_layouts(env);
    if (layouts == CleanupResult::kFailed) {
        return layouts;
    }
    const bool conflict = files.conflict || layouts == CleanupResult::kConflict;

    // A replacement queued by an older installer must not restore a retired module.
    for (const auto& path : files.pending) {
        if (!DeleteFileW(path.c_str())) {
            return CleanupResult::kFailed;
        }
    }
    for (const auto& path : files.installed) {
        if (DeleteFileW(path.c_str())) {
            continue;
        }
        if (!guarded && !ensure_removal_marker(marker)) {
            return CleanupResult::kFailed;
        }
        guarded = true;
        if (!env.schedule_delete(path)) {
            return CleanupResult::kFailed;
        }
    }
    // The compatibility guard must outlive both architectures, including partial failures.
    if ((updating && !DeleteFileW(update.c_str())) || (guarded && !env.schedule_delete(marker))) {
        return CleanupResult::kFailed;
    }
    if (guarded) {
        return conflict ? CleanupResult::kRebootConflict : CleanupResult::kReboot;
    }
    return conflict ? CleanupResult::kConflict : CleanupResult::kDone;
}

int cleanup_legacy_ime(const wchar_t* install_root) {
    wchar_t native[MAX_PATH] = {};
    wchar_t wow64[MAX_PATH] = {};
    const UINT native_length = GetSystemDirectoryW(native, ARRAYSIZE(native));
    const UINT wow64_length = GetSystemWow64DirectoryW(wow64, ARRAYSIZE(wow64));
    if (!native_length || native_length >= ARRAYSIZE(native) || !wow64_length ||
        wow64_length >= ARRAYSIZE(wow64)) {
        return static_cast<int>(CleanupResult::kFailed);
    }
    const LegacyEnvironment env = {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER, native, wow64,
                                   schedule_delete,    unload_layout};
    return static_cast<int>(cleanup_legacy_ime(install_root, env));
}

} // namespace installer
} // namespace cxxime
