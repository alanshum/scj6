// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>

namespace scj6 {
inline constexpr wchar_t settingsKey[] = L"Software\\SCJ6";
inline constexpr wchar_t directSelectionValue[] = L"DirectSelection";
inline constexpr bool defaultDirectSelection = true;

inline bool readDirectSelection() {
    DWORD enabled = 0;
    DWORD size = sizeof(enabled);
    const LSTATUS status = RegGetValueW(HKEY_CURRENT_USER, settingsKey, directSelectionValue,
                                        RRF_RT_REG_DWORD, nullptr, &enabled, &size);
    return status == ERROR_SUCCESS ? enabled != 0 : defaultDirectSelection;
}
}
