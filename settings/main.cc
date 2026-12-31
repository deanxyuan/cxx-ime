// Copyright (c) 2026 CxxIME Contributors. Apache License 2.0.

#include "editor_app.h"

#include <shellapi.h>
#include <shellscalingapi.h>

#include <cxxime/data_path.h>
#include <cxxime/settings_route.h>

#pragma comment(lib, "shcore.lib")

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    SetProcessDpiAwareness(PROCESS_PER_MONITOR_DPI_AWARE);

    cxxime::SettingsPanel initialPanel = cxxime::SettingsPanel::kInput;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) {
        for (int i = 1; i < argc; ++i) {
            if (wcscmp(argv[i], cxxime::kSettingsPanelArgument) == 0 && i + 1 < argc) {
                if (wcscmp(argv[i + 1], cxxime::kSettingsDictionaryArgument) == 0) {
                    initialPanel = cxxime::SettingsPanel::kDictionary;
                }
                ++i;
            } else if (wcscmp(argv[i], L"--data") == 0 && i + 1 < argc) {
                std::string dir;
                int len = WideCharToMultiByte(CP_UTF8, 0, argv[i + 1], -1,
                                              nullptr, 0, nullptr, nullptr);
                if (len > 1) {
                    dir.resize(len - 1);
                    WideCharToMultiByte(CP_UTF8, 0, argv[i + 1], -1,
                                       &dir[0], len, nullptr, nullptr);
                }
                cxxime::set_data_dir(dir);
                ++i;
            }
        }
        LocalFree(argv);
    }

    return cxxime::settings::EditorApp::run(hInst, initialPanel);
}
