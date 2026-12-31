// Copyright (c) 2026 CxxIME Contributors. Apache License 2.0.
//
// The input profile icon is registered from cxxime-resources.dll. The TSF
// module does not embed icon resources.

#include "register.h"

#include <cwchar>

#include <shlwapi.h>

#include "globals.h"
#include "resource_loader.h"

#pragma comment(lib, "shlwapi.lib")

HRESULT register_server() {
    WCHAR dll_path[MAX_PATH] = {};
    const DWORD module_length = GetModuleFileNameW(g_hInst, dll_path, MAX_PATH);
    if (module_length == 0 || module_length >= MAX_PATH) {
        return HRESULT_FROM_WIN32(GetLastError());
    }

    WCHAR key_path[256] = {};
    wsprintfW(key_path, L"CLSID\\{%08lX-%04hX-%04hX-%02X%02X-%02X%02X%02X%02X%02X%02X}",
              c_clsidTextService.Data1, c_clsidTextService.Data2, c_clsidTextService.Data3,
              c_clsidTextService.Data4[0], c_clsidTextService.Data4[1], c_clsidTextService.Data4[2],
              c_clsidTextService.Data4[3], c_clsidTextService.Data4[4], c_clsidTextService.Data4[5],
              c_clsidTextService.Data4[6], c_clsidTextService.Data4[7]);

    HKEY hKey = nullptr;
    LONG lr = RegCreateKeyExW(HKEY_CLASSES_ROOT, key_path, 0, nullptr, 0, KEY_WRITE, nullptr, &hKey, nullptr);
    if (lr != ERROR_SUCCESS)
        return E_FAIL;

    lr = RegSetValueExW(hKey, nullptr, 0, REG_SZ, (const BYTE*)TEXTSERVICE_DESC,
                        (DWORD)((wcslen(TEXTSERVICE_DESC) + 1) * sizeof(WCHAR)));
    if (lr != ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return HRESULT_FROM_WIN32(lr);
    }

    HKEY hSubKey = nullptr;
    lr = RegCreateKeyExW(hKey, L"InprocServer32", 0, nullptr, 0, KEY_WRITE, nullptr, &hSubKey, nullptr);
    if (lr != ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return HRESULT_FROM_WIN32(lr);
    }
    lr = RegSetValueExW(hSubKey, nullptr, 0, REG_SZ, (const BYTE*)dll_path,
                        (DWORD)((wcslen(dll_path) + 1) * sizeof(WCHAR)));
    if (lr == ERROR_SUCCESS) {
        lr = RegSetValueExW(hSubKey, L"ThreadingModel", 0, REG_SZ,
                            (const BYTE*)TEXTSERVICE_MODEL,
                            (DWORD)((wcslen(TEXTSERVICE_MODEL) + 1) * sizeof(WCHAR)));
    }
    RegCloseKey(hSubKey);
    RegCloseKey(hKey);
    return lr == ERROR_SUCCESS ? S_OK : HRESULT_FROM_WIN32(lr);
}

HRESULT unregister_server() {
    WCHAR key_path[256] = {};
    wsprintfW(key_path, L"CLSID\\{%08lX-%04hX-%04hX-%02X%02X-%02X%02X%02X%02X%02X%02X}",
              c_clsidTextService.Data1, c_clsidTextService.Data2, c_clsidTextService.Data3,
              c_clsidTextService.Data4[0], c_clsidTextService.Data4[1], c_clsidTextService.Data4[2],
              c_clsidTextService.Data4[3], c_clsidTextService.Data4[4], c_clsidTextService.Data4[5],
              c_clsidTextService.Data4[6], c_clsidTextService.Data4[7]);

    const LONG lr = SHDeleteKeyW(HKEY_CLASSES_ROOT, key_path);
    return lr == ERROR_SUCCESS || lr == ERROR_FILE_NOT_FOUND
               ? S_OK
               : HRESULT_FROM_WIN32(lr);
}

// Profile registration (Windows 8+ API).

HRESULT register_profiles() {
    WCHAR achIconFile[MAX_PATH] = {};
    if (!cxxime_tsf::get_resource_dll_path(achIconFile, ARRAYSIZE(achIconFile))) {
        return E_FAIL;
    }
    ULONG cchIconFile = (ULONG)wcslen(achIconFile);

    ITfInputProcessorProfileMgr* pProfileMgr = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_ALL,
                                  IID_ITfInputProcessorProfileMgr, (void**)&pProfileMgr);
    if (FAILED(hr))
        return hr;

    hr = pProfileMgr->RegisterProfile(
        c_clsidTextService,
        TEXTSERVICE_LANGID_HANS,
        c_guidProfile,
        TEXTSERVICE_DESC,
        (ULONG)wcslen(TEXTSERVICE_DESC),
        achIconFile,
        cchIconFile,
        TEXTSERVICE_ICON_INDEX,
        nullptr,  // No substitute keyboard layout.
        0,
        TRUE,
        0);

    pProfileMgr->Release();
    return hr;
}

HRESULT unregister_profiles() {
    ITfInputProcessorProfileMgr* pProfileMgr = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_ALL,
                                  IID_ITfInputProcessorProfileMgr, (void**)&pProfileMgr);
    if (FAILED(hr))
        return hr;

    // Ask TSF to deactivate loaded instances first so TextService::Deactivate can
    // remove its language bar item before the profile registration disappears.
    pProfileMgr->ReleaseInputProcessor(c_clsidTextService,
                                       TF_RIP_FLAG_FREEUNUSEDLIBRARIES);

    hr = pProfileMgr->UnregisterProfile(c_clsidTextService, TEXTSERVICE_LANGID_HANS,
                                        c_guidProfile, 0);
    pProfileMgr->Release();
    return hr;
}

// Category registration.

static const GUID kSupportCategories[] = {
    GUID_TFCAT_TIP_KEYBOARD,
    GUID_TFCAT_TIPCAP_SECUREMODE,
    GUID_TFCAT_TIPCAP_UIELEMENTENABLED,
    GUID_TFCAT_TIPCAP_INPUTMODECOMPARTMENT,
    GUID_TFCAT_TIPCAP_COMLESS,
    GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT,
    GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT,
    GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER,
};

HRESULT register_categories() {
    ITfCategoryMgr* pCategoryMgr = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_ITfCategoryMgr, (void**)&pCategoryMgr);
    if (FAILED(hr)) {
        return hr;
    }

    // Older builds incorrectly advertised activation support for 16-bit tasks.
    pCategoryMgr->UnregisterCategory(
        c_clsidTextService, GUID_TFCAT_TIPCAP_WOW16, c_clsidTextService);

    for (const auto& guid : kSupportCategories) {
        hr = pCategoryMgr->RegisterCategory(c_clsidTextService, guid, c_clsidTextService);
        if (FAILED(hr)) {
            break;
        }
    }

    pCategoryMgr->Release();
    return hr;
}

HRESULT unregister_categories() {
    ITfCategoryMgr* pCategoryMgr = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_ITfCategoryMgr, (void**)&pCategoryMgr);
    if (FAILED(hr)) {
        return hr;
    }

    for (const auto& guid : kSupportCategories) {
        pCategoryMgr->UnregisterCategory(c_clsidTextService, guid, c_clsidTextService);
    }
    pCategoryMgr->UnregisterCategory(
        c_clsidTextService, GUID_TFCAT_TIPCAP_WOW16, c_clsidTextService);

    pCategoryMgr->Release();
    return S_OK;
}
