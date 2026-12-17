#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <msctf.h>
#include <msiquery.h>
#include <wrl/client.h>
#include <string>
#include "probe-identity.h"

using Microsoft::WRL::ComPtr;

namespace {
const GUID categories[] = {
    GUID_TFCAT_TIP_KEYBOARD,
    GUID_TFCAT_TIPCAP_UIELEMENTENABLED,
    GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT
};
constexpr wchar_t displayName[] = L"\u5feb\u5009\u516d";

void log(MSIHANDLE install, const wchar_t* action, HRESULT result) {
    MSIHANDLE record = MsiCreateRecord(2);
    if (!record) return;
    MsiRecordSetStringW(record, 0, L"SCJ6: [1] ([2])");
    MsiRecordSetStringW(record, 1, action);
    wchar_t formatted[16]{};
    swprintf_s(formatted, L"0x%08lx", static_cast<unsigned long>(result));
    MsiRecordSetStringW(record, 2, formatted);
    MsiProcessMessage(install, INSTALLMESSAGE_INFO, record);
    MsiCloseHandle(record);
}

HRESULT readIconPath(MSIHANDLE install, std::wstring& path) {
    // Windows paths in an MSI can exceed MAX_PATH.
    wchar_t buffer[32768];
    DWORD size = ARRAYSIZE(buffer);
    const auto result = MsiGetPropertyW(install, L"CustomActionData", buffer, &size);
    if (result != ERROR_SUCCESS) return HRESULT_FROM_WIN32(result);
    if (!size) return E_INVALIDARG;
    path.assign(buffer, size);
    return S_OK;
}

HRESULT changeProfile(MSIHANDLE install, bool add) {
    ComPtr<ITfInputProcessorProfileMgr> profiles;
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(profiles.GetAddressOf()));
    if (FAILED(hr)) return hr;
    ComPtr<ITfCategoryMgr> categoryManager;
    hr = CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                          IID_PPV_ARGS(categoryManager.GetAddressOf()));
    if (FAILED(hr)) return hr;

    if (add) {
        std::wstring icon;
        hr = readIconPath(install, icon);
        if (FAILED(hr)) return hr;
        for (const auto& category : categories) {
            hr = categoryManager->RegisterCategory(scj6::serviceId, category, scj6::serviceId);
            if (FAILED(hr)) return hr;
        }
        return profiles->RegisterProfile(scj6::serviceId, scj6::languageId, scj6::profileId,
                                         displayName, ARRAYSIZE(displayName) - 1,
                                         icon.c_str(), static_cast<ULONG>(icon.size()), 0, nullptr, 0, FALSE, 0);
    }

    auto absent = [](HRESULT result) {
        return result == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) ||
               result == HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    };
    hr = profiles->UnregisterProfile(scj6::serviceId, scj6::languageId, scj6::profileId, 0);
    HRESULT result = absent(hr) ? S_OK : hr;
    for (const auto& category : categories) {
        hr = categoryManager->UnregisterCategory(scj6::serviceId, category, scj6::serviceId);
        if (SUCCEEDED(result) && FAILED(hr) && !absent(hr)) result = hr;
    }
    return result;
}

UINT update(MSIHANDLE install, bool add) {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE) {
        const bool uninitialize = SUCCEEDED(hr);
        try {
            hr = changeProfile(install, add);
        } catch (const std::bad_alloc&) {
            hr = E_OUTOFMEMORY;
        }
        if (uninitialize) CoUninitialize();
    }
    log(install, add ? L"Register the input profile" : L"Remove the input profile", hr);
    return SUCCEEDED(hr) ? ERROR_SUCCESS : ERROR_INSTALL_FAILURE;
}
}

extern "C" UINT __stdcall RegisterScj6Profile(MSIHANDLE install) { return update(install, true); }
extern "C" UINT __stdcall UnregisterScj6Profile(MSIHANDLE install) { return update(install, false); }
