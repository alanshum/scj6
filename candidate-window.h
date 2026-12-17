#pragma once
#include <windows.h>
#include <string>
#include <vector>

struct IRawElementProviderSimple;

namespace scj6 {
void retainProviderModule();
void releaseProviderModule();
struct PopupContent {
    std::wstring status;
    std::vector<std::wstring> rows;
    unsigned selected = 0;
};

class CandidateWindow {
public:
    using Pick = void (*)(void*, unsigned);
    CandidateWindow() = default;
    ~CandidateWindow() { close(); }
    CandidateWindow(const CandidateWindow&) = delete;
    CandidateWindow& operator=(const CandidateWindow&) = delete;

    void show(HWND owner, const RECT& caret, const PopupContent& content, Pick pick, void* data);
    void close();

private:
    static INT_PTR CALLBACK dialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK listProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
                                     UINT_PTR subclass, DWORD_PTR data);
    void place(const RECT& caret, unsigned rows);
    void fontForDpi(UINT dpi);
    void releaseAccessibility();

    HWND window_ = nullptr;
    HWND owner_ = nullptr;
    HWND header_ = nullptr;
    HWND list_ = nullptr;
    HFONT font_ = nullptr;
    UINT dpi_ = 0;
    Pick pick_ = nullptr;
    void* pickData_ = nullptr;
    IRawElementProviderSimple* accessibility_ = nullptr;
    RECT caret_{};
    unsigned rows_ = 0;
    bool placing_ = false;
};
}
