#define WIN32_LEAN_AND_MEAN
#include "candidate-window.h"
#include <commctrl.h>
#include <ole2.h>
#include <UIAutomation.h>
#include <oleauto.h>
#include <atomic>
#include <new>
#include <algorithm>
#include "resource.h"

namespace scj6 {
namespace {
class WindowProvider final : public IRawElementProviderSimple {
public:
    explicit WindowProvider(HWND window) : window_(window) { retainProviderModule(); }
    ~WindowProvider() { releaseProviderModule(); }
    void detach() { window_ = nullptr; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** result) override {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (iid != IID_IUnknown && iid != __uuidof(IRawElementProviderSimple)) return E_NOINTERFACE;
        *result = static_cast<IRawElementProviderSimple*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override {
        const auto remaining = --refs_;
        if (!remaining) delete this;
        return remaining;
    }
    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* options) override {
        if (!options) return E_POINTER;
        *options = static_cast<ProviderOptions>(ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID, IUnknown** provider) override {
        if (!provider) return E_POINTER;
        *provider = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID property, VARIANT* value) override {
        if (!value) return E_POINTER;
        VariantInit(value);
        switch (property) {
        case UIA_AutomationIdPropertyId:
        case UIA_NamePropertyId:
            value->bstrVal = SysAllocString(property == UIA_AutomationIdPropertyId
                ? L"IME_Candidate_Window" : L"\u5feb\u5009\u516d \u5019\u9078\u5b57");
            if (!value->bstrVal) return E_OUTOFMEMORY;
            value->vt = VT_BSTR;
            break;
        case UIA_ControlTypePropertyId:
            value->vt = VT_I4;
            value->lVal = UIA_PaneControlTypeId;
            break;
        default: break;
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** provider) override {
        if (!provider) return E_POINTER;
        *provider = nullptr;
        const HWND window = window_.load();
        return window ? UiaHostProviderFromHwnd(window, provider) : UIA_E_ELEMENTNOTAVAILABLE;
    }
private:
    std::atomic<ULONG> refs_{1};
    std::atomic<HWND> window_;
};
}

void CandidateWindow::releaseAccessibility() {
    if (!accessibility_) return;
    static_cast<WindowProvider*>(accessibility_)->detach();
    UiaDisconnectProvider(accessibility_);
    accessibility_->Release();
    accessibility_ = nullptr;
}
void CandidateWindow::fontForDpi(UINT dpi) {
    if (!dpi) dpi = USER_DEFAULT_SCREEN_DPI;
    if (dpi == dpi_) return;
    NONCLIENTMETRICSW metrics{};
    metrics.cbSize = sizeof(metrics);
    LOGFONTW font{};
    if (SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi))
        font = metrics.lfMessageFont;
    font.lfHeight = -MulDiv(12, dpi, 72);
    HFONT replacement = CreateFontIndirectW(&font);
    if (!replacement) return;
    SendMessageW(header_, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), TRUE);
    SendMessageW(list_, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), TRUE);
    SendMessageW(list_, LB_SETITEMHEIGHT, 0, MulDiv(27, dpi, 96));
    if (font_) DeleteObject(font_);
    font_ = replacement;
    dpi_ = dpi;
}

void CandidateWindow::place(const RECT& caret, unsigned rows) {
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    HMONITOR target = MonitorFromRect(&caret, MONITOR_DEFAULTTONEAREST);
    if (placing_ || !GetMonitorInfoW(target, &monitor)) return;
    placing_ = true;
    const bool movedMonitor = target != MonitorFromWindow(window_, MONITOR_DEFAULTTONEAREST);
    if (movedMonitor) {
        SetWindowPos(window_, nullptr, caret.left, caret.bottom, 0, 0,
                     SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    fontForDpi(GetDpiForWindow(window_));
    const UINT dpi = dpi_ ? dpi_ : USER_DEFAULT_SCREEN_DPI;
    const int gap = MulDiv(5, dpi, 96);
    const int headerHeight = MulDiv(25, dpi, 96);
    int width = MulDiv(240, dpi, 96);
    if (HDC dc = GetDC(list_)) {
        const HGDIOBJ previous = font_ ? SelectObject(dc, font_) : nullptr;
        const LRESULT count = SendMessageW(list_, LB_GETCOUNT, 0, 0);
        for (LRESULT i = 0; i < count; ++i) {
            const LRESULT chars = SendMessageW(list_, LB_GETTEXTLEN, static_cast<WPARAM>(i), 0);
            if (chars < 0 || chars > 2048) continue;
            std::wstring value(static_cast<std::size_t>(chars) + 1, L'\0');
            SendMessageW(list_, LB_GETTEXT, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(value.data()));
            SIZE measured{};
            if (GetTextExtentPoint32W(dc, value.c_str(), static_cast<int>(chars), &measured))
                width = std::max(width, static_cast<int>(measured.cx) + 4 * gap);
        }
        if (previous) SelectObject(dc, previous);
        ReleaseDC(list_, dc);
    }
    const int listHeight = static_cast<int>(rows) * MulDiv(27, dpi, 96) + 2;
    const int clientHeight = headerHeight + (rows ? listHeight + gap : 0);
    RECT bounds{0, 0, width, clientHeight};
    AdjustWindowRectExForDpi(&bounds, WS_POPUP | WS_BORDER, FALSE, WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, dpi);
    const RECT& work = monitor.rcWork;
    const LONG outerWidth = std::min(bounds.right - bounds.left, work.right - work.left);
    const LONG outerHeight = std::min(bounds.bottom - bounds.top, work.bottom - work.top);
    const LONG x = std::clamp(caret.left, work.left, work.right - outerWidth);
    const LONG below = caret.bottom + gap;
    const LONG wanted = below + outerHeight <= work.bottom ? below : caret.top - outerHeight - gap;
    const LONG y = std::clamp(wanted, work.top, work.bottom - outerHeight);
    MoveWindow(header_, gap, gap, std::max(1, static_cast<int>(outerWidth) - 3 * gap), headerHeight - gap, TRUE);
    MoveWindow(list_, gap, headerHeight, std::max(1, static_cast<int>(outerWidth) - 3 * gap),
               std::max(0, std::min(listHeight, static_cast<int>(outerHeight) - headerHeight - gap)), TRUE);
    ShowWindow(list_, rows ? SW_SHOWNA : SW_HIDE);
    SetWindowPos(window_, HWND_TOP, x, y, outerWidth, outerHeight, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    placing_ = false;
}

void CandidateWindow::show(HWND owner, const RECT& caret, const PopupContent& content, Pick pick, void* data) {
    if (!IsWindow(owner)) {
        close();
        return;
    }
    if (owner_ != owner || !window_) close();
    pick_ = pick;
    pickData_ = data;
    if (!window_) {
        HMODULE module = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(&dialogProc), &module))
            return;
        owner_ = owner;
        window_ = CreateDialogParamW(module, MAKEINTRESOURCEW(IDD_CANDIDATES), owner, &dialogProc,
                                     reinterpret_cast<LPARAM>(this));
        if (!window_) return;
        accessibility_ = new (std::nothrow) WindowProvider(window_);
    }
    SetWindowTextW(header_, content.status.c_str());
    SendMessageW(list_, WM_SETREDRAW, FALSE, 0);
    SendMessageW(list_, LB_RESETCONTENT, 0, 0);
    for (const auto& row : content.rows)
        SendMessageW(list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(row.c_str()));
    if (!content.rows.empty()) SendMessageW(list_, LB_SETCURSEL, content.selected, 0);
    SendMessageW(list_, WM_SETREDRAW, TRUE, 0);
    const bool visible = IsWindowVisible(window_) != FALSE;
    caret_ = caret;
    rows_ = static_cast<unsigned>(content.rows.size());
    place(caret_, rows_);
    NotifyWinEvent(visible ? EVENT_OBJECT_IME_CHANGE : EVENT_OBJECT_IME_SHOW, window_, OBJID_CLIENT, CHILDID_SELF);
    if (!visible) {
        NotifyWinEvent(EVENT_SYSTEM_MENUPOPUPSTART, window_, OBJID_CLIENT, CHILDID_SELF);
        if (accessibility_ && UiaClientsAreListening())
            UiaRaiseAutomationEvent(accessibility_, UIA_MenuOpenedEventId);
    }
    if (!content.rows.empty())
        NotifyWinEvent(EVENT_OBJECT_SELECTION, list_, OBJID_CLIENT, static_cast<LONG>(content.selected) + 1);
    InvalidateRect(list_, nullptr, TRUE);
}

void CandidateWindow::close() {
    if (window_) {
        NotifyWinEvent(EVENT_OBJECT_IME_HIDE, window_, OBJID_CLIENT, CHILDID_SELF);
        NotifyWinEvent(EVENT_SYSTEM_MENUPOPUPEND, window_, OBJID_CLIENT, CHILDID_SELF);
        if (accessibility_ && UiaClientsAreListening())
            UiaRaiseAutomationEvent(accessibility_, UIA_MenuClosedEventId);
        DestroyWindow(window_);
    }
    releaseAccessibility();
    if (font_) DeleteObject(font_);
    window_ = owner_ = header_ = list_ = nullptr;
    font_ = nullptr;
    dpi_ = 0;
    placing_ = false;
}

INT_PTR CALLBACK CandidateWindow::dialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<CandidateWindow*>(GetWindowLongPtrW(window, DWLP_USER));
    if (message == WM_INITDIALOG) {
        self = reinterpret_cast<CandidateWindow*>(lParam);
        SetWindowLongPtrW(window, DWLP_USER, reinterpret_cast<LONG_PTR>(self));
        SetDialogDpiChangeBehavior(window, DDC_DISABLE_ALL, DDC_DISABLE_ALL);
        self->header_ = GetDlgItem(window, IDC_CODE);
        self->list_ = GetDlgItem(window, IDC_ROWS);
        SetWindowSubclass(self->list_, listProc, 1, reinterpret_cast<DWORD_PTR>(self));
        return FALSE;
    }
    if (message == WM_GETOBJECT && self && self->accessibility_ && static_cast<LONG>(lParam) == UiaRootObjectId) {
        SetWindowLongPtrW(window, DWLP_MSGRESULT,
            UiaReturnRawElementProvider(window, wParam, lParam, self->accessibility_));
        return TRUE;
    }
    if (message == WM_DPICHANGED && self && self->window_ == window) {
        if (!self->placing_) {
            try {
                self->place(self->caret_, self->rows_);
            } catch (const std::bad_alloc&) {
                self->close();
            }
        }
        return TRUE;
    }
    if (message == WM_MOUSEACTIVATE) {
        SetWindowLongPtrW(window, DWLP_MSGRESULT, MA_NOACTIVATE);
        return TRUE;
    }
    if (message == WM_APP + 1 && self && self->pick_) {
        self->pick_(self->pickData_, static_cast<unsigned>(wParam));
        return TRUE;
    }
    if (message == WM_NCDESTROY && self && self->window_ == window) self->window_ = nullptr;
    return FALSE;
}

LRESULT CALLBACK CandidateWindow::listProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
                                           UINT_PTR, DWORD_PTR data) {
    if (message == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK) return 0;
    if (message == WM_LBUTTONUP) {
        const LRESULT item = SendMessageW(window, LB_ITEMFROMPOINT, 0, lParam);
        if (!HIWORD(item)) {
            auto* self = reinterpret_cast<CandidateWindow*>(data);
            PostMessageW(self->window_, WM_APP + 1, LOWORD(item), 0);
        }
        return 0;
    }
    if (message == WM_NCDESTROY) RemoveWindowSubclass(window, listProc, 1);
    return DefSubclassProc(window, message, wParam, lParam);
}
}
