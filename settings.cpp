#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <string_view>
#include "settings-resource.h"
#include "preferences.h"

namespace {
constexpr wchar_t title[] = L"\u5feb\u5009\u516d";
bool saveDirectSelection(bool enabled) {
    HKEY key = nullptr;
    LSTATUS status = RegCreateKeyExW(HKEY_CURRENT_USER, scj6::settingsKey, 0, nullptr, 0,
                                    KEY_SET_VALUE, nullptr, &key, nullptr);
    if (status != ERROR_SUCCESS) return false;

    const DWORD value = enabled ? 1 : 0;
    status = RegSetValueExW(key, scj6::directSelectionValue, 0, REG_DWORD,
                           reinterpret_cast<const BYTE*>(&value), sizeof(value));
    RegCloseKey(key);
    return status == ERROR_SUCCESS;
}

bool openHelp(HWND window) {
    wchar_t path[32768]{};
    const DWORD length = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (!length || length >= ARRAYSIZE(path)) return false;
    std::wstring filename(path, length);
    const auto separator = filename.find_last_of(L"\\/");
    if (separator == std::wstring::npos) return false;
    filename.resize(separator + 1);
    filename += L"SCJ6-Help.html";
    return reinterpret_cast<INT_PTR>(
        ShellExecuteW(window, L"open", filename.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}

void showHelpError(HWND window) {
    MessageBoxW(window, L"\u7121\u6cd5\u958b\u555f\u4f7f\u7528\u8aaa\u660e\u3002", title, MB_ICONERROR | MB_OK);
}

INT_PTR CALLBACK settingsDialog(HWND window, UINT message, WPARAM control, LPARAM) {
    switch (message) {
    case WM_INITDIALOG:
        CheckDlgButton(window, IDC_DIRECT_SELECTION, scj6::readDirectSelection() ? BST_CHECKED : BST_UNCHECKED);
        return TRUE;
    case WM_CLOSE:
        EndDialog(window, IDCANCEL);
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(control)) {
        case IDOK:
            if (saveDirectSelection(IsDlgButtonChecked(window, IDC_DIRECT_SELECTION) == BST_CHECKED))
                EndDialog(window, IDOK);
            else
                MessageBoxW(window, L"\u7121\u6cd5\u5132\u5b58\u8a2d\u5b9a\u3002", title, MB_ICONERROR | MB_OK);
            return TRUE;
        case IDCANCEL:
            EndDialog(window, IDCANCEL);
            return TRUE;
        case IDC_OFFLINE_HELP:
            if (!openHelp(window)) showHelpError(window);
            return TRUE;
        case IDC_LANGUAGE_SETTINGS:
            if (reinterpret_cast<INT_PTR>(
                    ShellExecuteW(window, L"open", L"ms-settings:regionlanguage", nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
                MessageBoxW(window, L"\u7121\u6cd5\u958b\u555f Windows \u8a9e\u8a00\u8a2d\u5b9a\u3002",
                            title, MB_ICONERROR | MB_OK);
            return TRUE;
        default:
            break;
        }
        break;
    default:
        break;
    }
    return FALSE;
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR commandLine, int) {
    if (std::wstring_view(commandLine) == L"--help") {
        if (openHelp(nullptr)) return 0;
        showHelpError(nullptr);
        return 1;
    }
    const INT_PTR result = DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_SETTINGS), nullptr, settingsDialog, 0);
    if (result != -1) return 0;

    MessageBoxW(nullptr, L"\u7121\u6cd5\u958b\u555f\u8a2d\u5b9a\u3002", title, MB_ICONERROR | MB_OK);
    return 1;
}
