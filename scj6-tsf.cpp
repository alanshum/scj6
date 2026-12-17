#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <msctf.h>
#include <oleauto.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <functional>
#include <new>
#include <string>
#include <utility>
#include <vector>
#include "candidate-window.h"
#include "probe-identity.h"
#include "typing-engine.h"
#include "preferences.h"
#include "punctuation.h"
#include <initguid.h>
#include <inputscope.h>

using Microsoft::WRL::ComPtr;

namespace {
volatile LONG serverReferences = 0;

class ComLifetime {
protected:
    ComLifetime() { InterlockedIncrement(&serverReferences); }
    ~ComLifetime() { InterlockedDecrement(&serverReferences); }
    ULONG retain() { return InterlockedIncrement(&references_); }
    ULONG relinquish() { return InterlockedDecrement(&references_); }
private:
    volatile LONG references_ = 1;
};

class EditSession final : public ITfEditSession, private ComLifetime {
public:
    explicit EditSession(std::function<HRESULT(TfEditCookie)> run) : run_(std::move(run)) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** result) override {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (iid != IID_IUnknown && iid != IID_ITfEditSession) return E_NOINTERFACE;
        *result = static_cast<ITfEditSession*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return retain(); }
    ULONG STDMETHODCALLTYPE Release() override {
        const auto remaining = relinquish();
        if (!remaining) delete this;
        return remaining;
    }
    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie cookie) override {
        try {
            return run_(cookie);
        } catch (const std::bad_alloc&) {
            return E_OUTOFMEMORY;
        }
    }
private:
    std::function<HRESULT(TfEditCookie)> run_;
};

class CandidateElement final : public ITfCandidateListUIElement, private ComLifetime {
public:
    explicit CandidateElement(ITfDocumentMgr* document, std::function<void(bool)> visibility)
        : document_(document), visibility_(std::move(visibility)) {}
    void update(const scj6::TypingEngine& engine) {
        const auto& list = engine.candidates();
        candidates_.assign(list.begin(), list.end());
        selected_ = static_cast<UINT>(engine.selection());
    }
    void detach() {
        visibility_ = nullptr;
        document_.Reset();
        candidates_.clear();
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** result) override {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (iid != IID_IUnknown && iid != IID_ITfUIElement && iid != IID_ITfCandidateListUIElement)
            return E_NOINTERFACE;
        *result = static_cast<ITfCandidateListUIElement*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return retain(); }
    ULONG STDMETHODCALLTYPE Release() override {
        const auto remaining = relinquish();
        if (!remaining) delete this;
        return remaining;
    }
    HRESULT STDMETHODCALLTYPE GetDescription(BSTR* description) override {
        if (!description) return E_POINTER;
        *description = SysAllocString(L"\u5feb\u5009\u516d");
        return *description ? S_OK : E_OUTOFMEMORY;
    }
    HRESULT STDMETHODCALLTYPE GetGUID(GUID* guid) override {
        if (!guid) return E_POINTER;
        *guid = scj6::profileId;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Show(BOOL show) override {
        shown_ = show != FALSE;
        if (visibility_) visibility_(shown_);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE IsShown(BOOL* show) override {
        if (!show) return E_POINTER;
        *show = shown_;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetUpdatedFlags(DWORD* flags) override {
        if (!flags) return E_POINTER;
        *flags = TF_CLUIE_DOCUMENTMGR | TF_CLUIE_COUNT | TF_CLUIE_SELECTION |
                 TF_CLUIE_STRING | TF_CLUIE_PAGEINDEX | TF_CLUIE_CURRENTPAGE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetDocumentMgr(ITfDocumentMgr** document) override {
        if (!document) return E_POINTER;
        return document_.CopyTo(document);
    }
    HRESULT STDMETHODCALLTYPE GetCount(UINT* count) override {
        if (!count) return E_POINTER;
        *count = static_cast<UINT>(candidates_.size());
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetSelection(UINT* selected) override {
        if (!selected) return E_POINTER;
        *selected = selected_;
        return candidates_.empty() ? S_FALSE : S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetString(UINT index, BSTR* text) override {
        if (!text) return E_POINTER;
        *text = nullptr;
        if (index >= candidates_.size()) return E_INVALIDARG;
        try {
            const auto& candidate = candidates_[index];
            std::wstring label(candidate.text == L"\u3000" ? L"\u5168\u5F62\u7A7A\u683C" : candidate.text);
            if (!candidate.remainingCode.empty()) {
                label += L"  ";
                label.append(candidate.remainingCode.begin(), candidate.remainingCode.end());
            } else if (candidate.shortcut) {
                label += L"  ";
                label += static_cast<wchar_t>(candidate.shortcut);
            }
            *text = SysAllocStringLen(label.data(), static_cast<UINT>(label.size()));
            return *text ? S_OK : E_OUTOFMEMORY;
        } catch (const std::bad_alloc&) {
            return E_OUTOFMEMORY;
        }
    }
    HRESULT STDMETHODCALLTYPE GetPageIndex(UINT* indices, UINT capacity, UINT* pages) override {
        if (!pages || (capacity && !indices)) return E_POINTER;
        *pages = static_cast<UINT>((candidates_.size() + scj6::TypingEngine::pageSize - 1) /
                                   scj6::TypingEngine::pageSize);
        for (UINT i = 0; i < std::min(capacity, *pages); ++i)
            indices[i] = i * static_cast<UINT>(scj6::TypingEngine::pageSize);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetPageIndex(UINT*, UINT) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetCurrentPage(UINT* page) override {
        if (!page) return E_POINTER;
        *page = selected_ / static_cast<UINT>(scj6::TypingEngine::pageSize);
        return S_OK;
    }
private:
    ComPtr<ITfDocumentMgr> document_;
    std::function<void(bool)> visibility_;
    std::vector<scj6::Candidate> candidates_;
    UINT selected_ = 0;
    bool shown_ = true;
};

bool disabled(ITfContext* context) {
    TF_STATUS status{};
    if (SUCCEEDED(context->GetStatus(&status)) && (status.dwDynamicFlags & TF_SD_READONLY)) return true;
    ComPtr<ITfCompartmentMgr> manager;
    if (FAILED(context->QueryInterface(IID_PPV_ARGS(manager.GetAddressOf())))) return false;
    for (const GUID& id : {GUID_COMPARTMENT_KEYBOARD_DISABLED, GUID_COMPARTMENT_EMPTYCONTEXT}) {
        ComPtr<ITfCompartment> compartment;
        if (FAILED(manager->GetCompartment(id, &compartment))) continue;
        VARIANT value{};
        const bool set = SUCCEEDED(compartment->GetValue(&value)) && value.vt == VT_I4 && value.lVal != 0;
        VariantClear(&value);
        if (set) return true;
    }
    return false;
}

bool restrictedScope(ITfContext* context, TfEditCookie cookie) {
    ComPtr<ITfReadOnlyProperty> property;
    if (FAILED(context->GetAppProperty(GUID_PROP_INPUTSCOPE, &property))) return false;
    TF_SELECTION selection{};
    ULONG found = 0;
    if (FAILED(context->GetSelection(cookie, TF_DEFAULT_SELECTION, 1, &selection, &found)) || !found)
        return false;
    ComPtr<ITfRange> range;
    range.Attach(selection.range);
    if (!range) return false;
    VARIANT value{};
    ComPtr<ITfInputScope> inputScope;
    if (SUCCEEDED(property->GetValue(cookie, range.Get(), &value)) && value.vt == VT_UNKNOWN && value.punkVal)
        value.punkVal->QueryInterface(IID_PPV_ARGS(inputScope.GetAddressOf()));
    VariantClear(&value);
    if (!inputScope) return false;
    InputScope* scopes = nullptr;
    UINT count = 0;
    if (FAILED(inputScope->GetInputScopes(&scopes, &count)) || !scopes) return false;
    bool restricted = false;
    for (UINT i = 0; i < count; ++i) {
        const auto scope = scopes[i];
        if (scope == IS_PASSWORD || scope == IS_NUMERIC_PASSWORD || scope == IS_NUMERIC_PIN ||
            scope == IS_ALPHANUMERIC_PIN || scope == IS_ALPHANUMERIC_PIN_SET) {
            restricted = true;
            break;
        }
    }
    CoTaskMemFree(scopes);
    return restricted;
}

bool shortcutModifiersDown() {
    return ((GetKeyState(VK_CONTROL) | GetKeyState(VK_MENU) |
             GetKeyState(VK_LWIN) | GetKeyState(VK_RWIN)) & 0x8000) != 0;
}

bool shiftDown() {
    return (GetKeyState(VK_SHIFT) & 0x8000) != 0;
}

wchar_t standardLayoutPunctuation(WPARAM key, bool shifted) {
    // The TSF profile can expose an IME locale handle instead of a translatable HKL.
    // Windows still reports the physical layout's KLID without changing it.
    wchar_t layout[KL_NAMELENGTH]{};
    if (!GetKeyboardLayoutNameW(layout)) return 0;
    const bool uk = std::wstring_view(layout) == L"00000809";
    const bool us = std::wstring_view(layout) == L"00000409";
    if (!uk && !us) return 0;
    if (!shifted) {
        switch (key) {
        case VK_OEM_1: return L';';
        case VK_OEM_3: return scj6::symbolPrefix;
        case VK_OEM_4: return L'[';
        case VK_OEM_6: return L']';
        default: return 0;
        }
    }
    switch (key) {
    case '1': return L'!';
    case '2': return uk ? L'"' : 0;
    case '9': return L'(';
    case '0': return L')';
    case VK_OEM_1: return L':';
    case VK_OEM_2: return L'?';
    case VK_OEM_3: return us ? L'~' : 0;
    case VK_OEM_5: return uk ? L'~' : 0;
    case VK_OEM_7: return us ? L'"' : 0;
    default: return 0;
    }
}

wchar_t fallbackPunctuation(WPARAM key, bool shifted, HKL layout) {
    // A layout can report no composed character while its key mapping is still available.
    constexpr std::wstring_view supported = L"`,.[];~:!?()\"";
    for (wchar_t character : supported) {
        const SHORT mapped = VkKeyScanExW(character, layout);
        if (mapped != -1 && LOBYTE(mapped) == key && HIBYTE(mapped) == (shifted ? 1 : 0))
            return character;
    }
    return standardLayoutPunctuation(key, shifted);
}

wchar_t punctuationKey(WPARAM key, LPARAM flags) {
    const bool shifted = shiftDown();
    // These two virtual keys have the same unshifted meaning across layouts.
    if (!shifted && key == VK_OEM_COMMA) return L',';
    if (!shifted && key == VK_OEM_PERIOD) return L'.';

    // The extra ISO key beside Z is distinct from the ordinary backslash key.
    // Some host layouts report the same virtual key, so also recognise its scan code.
    const auto scanWithExtension = static_cast<UINT>((static_cast<ULONG_PTR>(flags) >> 16) & 0x1FF);
    const bool isoBackslashPosition = !shifted && (key == VK_OEM_102 || scanWithExtension == 0x56);
    if (isoBackslashPosition) {
        wchar_t name[KL_NAMELENGTH]{};
        if (GetKeyboardLayoutNameW(name) &&
            (std::wstring_view(name) == L"00000809" || std::wstring_view(name) == L"00000409"))
            return L'\u3001';
    }

    const bool oem = (key >= VK_OEM_1 && key <= VK_OEM_8) || key == VK_OEM_102;
    if (!oem && !(key >= '0' && key <= '9' && shifted)) return 0;
    const HKL layout = GetKeyboardLayout(0);
    BYTE state[256]{};
    if (!GetKeyboardState(state)) return fallbackPunctuation(key, shifted, layout);
    auto scan = static_cast<UINT>((static_cast<ULONG_PTR>(flags) >> 16) & 0xFF);
    if (!scan) scan = MapVirtualKeyExW(static_cast<UINT>(key), MAPVK_VK_TO_VSC, layout);
    wchar_t translated[4]{};
    // Bit 2 makes the layout lookup independent of the keyboard's dead-key state.
    const int count = ToUnicodeEx(static_cast<UINT>(key), scan, state, translated,
                                  ARRAYSIZE(translated), 4, layout);
    if (isoBackslashPosition && count == 1 && translated[0] == L'\\') return L'\u3001';
    if (count == 0) return fallbackPunctuation(key, shifted, layout);
    return count == 1 && scj6::isPunctuation(translated[0]) ? translated[0] : 0;
}

using Key = scj6::TypingEngine::Key;
bool controlKey(WPARAM key, wchar_t punctuation, Key& mapped) {
    if (punctuation == L'[') { mapped = Key::PreviousPage; return true; }
    if (punctuation == L']') { mapped = Key::NextPage; return true; }
    if (shiftDown()) return false;
    switch (key) {
    case VK_SPACE: mapped = Key::Space; return true;
    case VK_RETURN: mapped = Key::Enter; return true;
    case VK_BACK: mapped = Key::Backspace; return true;
    case VK_ESCAPE: mapped = Key::Escape; return true;
    case VK_PRIOR: mapped = Key::PreviousPage; return true;
    case VK_NEXT: mapped = Key::NextPage; return true;
    case VK_UP: mapped = Key::Up; return true;
    case VK_DOWN: mapped = Key::Down; return true;
    default: return false;
    }
}

ComPtr<ITfRange> selectionRange(ITfContext* context, TfEditCookie cookie) {
    TF_SELECTION selection{};
    ULONG found = 0;
    ComPtr<ITfRange> range;
    if (SUCCEEDED(context->GetSelection(cookie, TF_DEFAULT_SELECTION, 1, &selection, &found)) && found)
        range.Attach(selection.range);
    return range;
}

std::wstring precedingText(ITfContext* context, TfEditCookie cookie) {
    auto range = selectionRange(context, cookie);
    if (!range || FAILED(range->Collapse(cookie, TF_ANCHOR_START))) return {};
    wchar_t text[64]{};
    LONG moved = 0;
    ULONG read = 0;
    if (FAILED(range->ShiftStart(cookie, -static_cast<LONG>(ARRAYSIZE(text)), &moved, nullptr)) ||
        !moved || FAILED(range->GetText(cookie, 0, text, ARRAYSIZE(text), &read))) return {};
    return std::wstring(text, read);
}

class TextService final : public ITfTextInputProcessorEx, public ITfKeyEventSink,
                          public ITfThreadMgrEventSink, public ITfTextLayoutSink, public ITfTextEditSink,
                          private ComLifetime {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** result) override {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (iid == IID_IUnknown || iid == IID_ITfTextInputProcessor || iid == IID_ITfTextInputProcessorEx)
            *result = static_cast<ITfTextInputProcessorEx*>(this);
        else if (iid == IID_ITfKeyEventSink) *result = static_cast<ITfKeyEventSink*>(this);
        else if (iid == IID_ITfThreadMgrEventSink) *result = static_cast<ITfThreadMgrEventSink*>(this);
        else if (iid == IID_ITfTextLayoutSink) *result = static_cast<ITfTextLayoutSink*>(this);
        else if (iid == IID_ITfTextEditSink) *result = static_cast<ITfTextEditSink*>(this);
        else return E_NOINTERFACE;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return retain(); }
    ULONG STDMETHODCALLTYPE Release() override {
        const auto remaining = relinquish();
        if (!remaining) delete this;
        return remaining;
    }
    HRESULT STDMETHODCALLTYPE Activate(ITfThreadMgr* manager, TfClientId client) override {
        return ActivateEx(manager, client, 0);
    }
    HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr* manager, TfClientId client, DWORD flags) override {
        if (!manager) return E_INVALIDARG;
        if (manager_) return E_UNEXPECTED;
        manager_ = manager;
        client_ = client;
        uiLess_ = (flags & TF_TMAE_UIELEMENTENABLEDONLY) != 0;
        HRESULT hr = manager_.As(&keyboard_);
        if (SUCCEEDED(hr)) hr = manager_.As(&uiManager_);
        if (SUCCEEDED(hr)) hr = manager_.As(&threadSource_);
        if (SUCCEEDED(hr)) hr = threadSource_->AdviseSink(IID_ITfThreadMgrEventSink,
                 static_cast<ITfThreadMgrEventSink*>(this), &threadCookie_);
        if (SUCCEEDED(hr)) {
            hr = keyboard_->AdviseKeyEventSink(client, this, TRUE);
            haveKeyboardSink_ = SUCCEEDED(hr);
        }
        if (FAILED(hr)) Deactivate();
        return hr;
    }
    HRESULT STDMETHODCALLTYPE Deactivate() override {
        quoteContext_.Reset();
        endContext();
        if (haveKeyboardSink_) keyboard_->UnadviseKeyEventSink(client_);
        if (threadCookie_ != TF_INVALID_COOKIE) threadSource_->UnadviseSink(threadCookie_);
        haveKeyboardSink_ = false;
        threadCookie_ = TF_INVALID_COOKIE;
        keyboard_.Reset();
        uiManager_.Reset();
        threadSource_.Reset();
        manager_.Reset();
        client_ = TF_CLIENTID_NULL;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnSetFocus(BOOL foreground) override {
        if (!foreground) {
            quoteContext_.Reset();
            endContext();
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnSetFocus(ITfDocumentMgr* next, ITfDocumentMgr* previous) override {
        if (next != previous) quoteContext_.Reset();
        endContext();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnInitDocumentMgr(ITfDocumentMgr*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnUninitDocumentMgr(ITfDocumentMgr*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnPushContext(ITfContext*) override {
        endContext();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnPopContext(ITfContext* context) override {
        if (quoteContext_.Get() == context) quoteContext_.Reset();
        if (context_.Get() == context) endContext();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnLayoutChange(ITfContext* context, TfLayoutCode code, ITfContextView*) override {
        if (context_.Get() != context) return S_OK;
        if (code == TF_LC_DESTROY) endContext();
        else if (!engine_.code().empty()) refreshPosition();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnEndEdit(ITfContext* context, TfEditCookie, ITfEditRecord* record) override {
        if (context_.Get() != context) return S_OK;
        if (ignoreOwnEdit_) {
            ignoreOwnEdit_ = false;
            return S_OK;
        }
        BOOL changed = FALSE;
        if (record && SUCCEEDED(record->GetSelectionStatus(&changed)) && changed) {
            endContext();
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnTestKeyDown(ITfContext* context, WPARAM key, LPARAM flags, BOOL* eaten) override {
        if (!eaten) return E_POINTER;
        *eaten = handles(context, key, punctuationKey(key, flags));
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnKeyDown(ITfContext* context, WPARAM key, LPARAM flags, BOOL* eaten) override {
        if (!eaten) return E_POINTER;
        const wchar_t punctuation = punctuationKey(key, flags);
        *eaten = handles(context, key, punctuation);
        if (!*eaten) return S_OK;

        try {
            if (context_.Get() != context) beginContext(context);
            const bool active = !engine_.code().empty();
            const char group = active && engine_.showingSymbols() ? engine_.code().front() : 0;
            const char menu = scj6::isSymbolMenu(group) ? group : 0;

            if (punctuation == scj6::symbolPrefix) {
                // A held key must not count as the deliberate second press for a literal backtick.
                if (flags & 0x40000000) return S_OK;
                return enterSymbolPrefix(menu);
            }

            if (menu) {
                const wchar_t choice = key >= 'A' && key <= 'Z' ? static_cast<wchar_t>(key - 'A' + 'a') : punctuation;
                if (scj6::isMenuChoice(menu, choice)) return showSymbolGroup(static_cast<char>(choice), menu);
            }

            Key mapped{};
            const bool control = active && controlKey(key, punctuation, mapped);
            if (punctuation && !control) return enterPunctuation(punctuation);

            if (!active) engine_ = scj6::TypingEngine(scj6::readDirectSelection());
            scj6::TypingEngine::Result result;
            if (key >= 'A' && key <= 'Z') result = engine_.letter(static_cast<char>(key - 'A' + 'a'));
            else if (key >= '0' && key <= '9') result = engine_.digit(static_cast<char>(key));
            else if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9)
                result = engine_.digit(static_cast<char>(key - VK_NUMPAD0 + '0'));
            else if (control) result = engine_.control(mapped);
            return finishKey(result, group);
        } catch (const std::bad_alloc&) {
            endContext();
            return E_OUTOFMEMORY;
        }
    }

    HRESULT STDMETHODCALLTYPE OnTestKeyUp(ITfContext*, WPARAM, LPARAM, BOOL* eaten) override {
        if (!eaten) return E_POINTER;
        *eaten = FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnKeyUp(ITfContext* context, WPARAM key, LPARAM flags, BOOL* eaten) override {
        return OnTestKeyUp(context, key, flags, eaten);
    }
    HRESULT STDMETHODCALLTYPE OnPreservedKey(ITfContext*, REFGUID, BOOL* eaten) override {
        if (!eaten) return E_POINTER;
        *eaten = FALSE;
        return S_OK;
    }

private:
    bool handles(ITfContext* context, WPARAM key, wchar_t punctuation) const {
        if (!context || shortcutModifiersDown() || disabled(context)) return false;
        if (context_.Get() == context && restricted_) return false;
        if (punctuation) return true;
        if (shiftDown()) return false;
        if (key >= 'A' && key <= 'Z') return true;
        if (context_.Get() != context || engine_.code().empty()) return false;
        if ((key >= '0' && key <= '9') || (key >= VK_NUMPAD0 && key <= VK_NUMPAD9)) return true;
        Key mapped{};
        return controlKey(key, 0, mapped);
    }

    void beginContext(ITfContext* context) {
        endContext();
        context_ = context;
        if (SUCCEEDED(context_.As(&contextSource_))) {
            contextSource_->AdviseSink(IID_ITfTextLayoutSink, static_cast<ITfTextLayoutSink*>(this), &layoutCookie_);
            contextSource_->AdviseSink(IID_ITfTextEditSink, static_cast<ITfTextEditSink*>(this), &editCookie_);
        }
    }
    void endContext() {
        ++generation_;
        positionPending_ = false;
        restricted_ = false;
        ignoreOwnEdit_ = false;
        engine_.clear();
        hideCandidates();
        if (contextSource_) {
            if (layoutCookie_ != TF_INVALID_COOKIE) contextSource_->UnadviseSink(layoutCookie_);
            if (editCookie_ != TF_INVALID_COOKIE) contextSource_->UnadviseSink(editCookie_);
        }
        layoutCookie_ = editCookie_ = TF_INVALID_COOKIE;
        contextSource_.Reset();
        context_.Reset();
    }
    void hideCandidates() {
        popup_.close();
        if (element_) element_->detach();
        if (uiId_ != TF_INVALID_UIELEMENTID) uiManager_->EndUIElement(uiId_);
        uiId_ = TF_INVALID_UIELEMENTID;
        element_.Reset();
    }
    HRESULT insertText(ITfContext* context, TfEditCookie cookie, std::wstring_view text,
                       bool placeCaretInsidePair = false) {
        ComPtr<ITfInsertAtSelection> insert;
        HRESULT hr = context->QueryInterface(IID_PPV_ARGS(insert.GetAddressOf()));
        if (FAILED(hr)) return hr;
        ignoreOwnEdit_ = true;
        ComPtr<ITfRange> inserted;
        hr = insert->InsertTextAtSelection(cookie, 0, text.data(), static_cast<LONG>(text.size()), &inserted);
        if (FAILED(hr)) {
            ignoreOwnEdit_ = false;
            return hr;
        }
        auto beforeCaret = text;
        if (inserted && placeCaretInsidePair && text.size() == 2) {
            if (SUCCEEDED(selectInsidePair(context, cookie, inserted.Get())))
                beforeCaret.remove_suffix(1);
            restorePairCaret(context, inserted, {text[0], text[1]});
        } else if (inserted && SUCCEEDED(inserted->Collapse(cookie, TF_ANCHOR_END))) {
            TF_SELECTION selection{inserted.Get(), {TF_AE_NONE, FALSE}};
            context->SetSelection(cookie, 1, &selection);
        }
        rememberQuote(context, beforeCaret);
        return S_OK;
    }

    HRESULT selectInsidePair(ITfContext* context, TfEditCookie cookie, ITfRange* inserted) {
        ComPtr<ITfRange> caret;
        HRESULT hr = inserted->Clone(&caret);
        if (FAILED(hr)) return hr;
        hr = caret->Collapse(cookie, TF_ANCHOR_END);
        if (FAILED(hr)) return hr;
        LONG moved = 0;
        hr = caret->ShiftStart(cookie, -1, &moved, nullptr);
        if (FAILED(hr)) return hr;
        if (moved != -1) return E_FAIL;
        hr = caret->Collapse(cookie, TF_ANCHOR_START);
        if (FAILED(hr)) return hr;
        TF_SELECTION selection{caret.Get(), {TF_AE_NONE, FALSE}};
        return context->SetSelection(cookie, 1, &selection);
    }

    void restorePairCaret(ITfContext* context, ComPtr<ITfRange> inserted, std::array<wchar_t, 2> pair) {
        // Some text stores move the selection to the end when they finish processing an insertion.
        // Check again after that edit ends, and leave selections made elsewhere alone.
        ComPtr<TextService> self(this);
        ComPtr<ITfContext> target(context);
        const auto generation = generation_;
        requestEdit(context, TF_ES_READWRITE,
            [self, target, inserted, pair, generation](TfEditCookie cookie) {
                if (self->generation_ != generation) return S_FALSE;
                auto selection = selectionRange(target.Get(), cookie);
                LONG start = 0;
                LONG end = 0;
                if (!selection ||
                    FAILED(selection->CompareStart(cookie, inserted.Get(), TF_ANCHOR_END, &start)) || start ||
                    FAILED(selection->CompareEnd(cookie, inserted.Get(), TF_ANCHOR_END, &end)) || end) return S_FALSE;

                wchar_t actual[3]{};
                ULONG read = 0;
                if (FAILED(inserted->GetText(cookie, 0, actual, ARRAYSIZE(actual), &read)) ||
                    read != pair.size() || !std::equal(pair.begin(), pair.end(), actual)) return S_FALSE;

                self->ignoreOwnEdit_ = true;
                const HRESULT hr = self->selectInsidePair(target.Get(), cookie, inserted.Get());
                if (SUCCEEDED(hr)) self->rememberQuote(target.Get(), {pair.data(), 1});
                else self->ignoreOwnEdit_ = false;
                return hr;
            }, TF_ES_ASYNC);
    }

    void rememberQuote(ITfContext* context, std::wstring_view beforeCaret) {
        // Retain the last corner quote before the caret for hosts without surrounding text.
        const auto lastQuote = beforeCaret.find_last_of(L"\u300C\u300D");
        if (lastQuote != std::wstring_view::npos) {
            quoteOpen_ = beforeCaret[lastQuote] == L'\u300C';
            quoteContext_ = context;
        }
    }

    HRESULT showSymbolGroup(char key, char fromMenu = 0) {
        if (fromMenu == ';') {
            if (key == 'a') key = 'A';
            if (key == 'm') key = 'M';
        }
        const auto choices = scj6::symbolChoices(key);
        if (!choices.empty()) {
            engine_.openSymbols(key, choices);
        } else {
            const auto mapCode = scj6::symbolMapCode(key);
            if (mapCode.empty()) return E_INVALIDARG;
            engine_.openMapSymbols(key, mapCode);
        }
        publishCandidates();
        return S_OK;
    }

    HRESULT enterSymbolPrefix(char currentMenu) {
        if (currentMenu == scj6::symbolPrefix) return enterPunctuation(scj6::symbolPrefix);
        if (!engine_.code().empty() && !engine_.showingSymbols()) {
            if (engine_.candidates().empty()) return S_OK;
            const HRESULT hr = finishKey(engine_.control(Key::Enter));
            if (FAILED(hr)) return hr;
        }
        return showSymbolGroup(scj6::symbolPrefix);
    }

    HRESULT enterPunctuation(wchar_t key) {
        std::wstring_view candidate;
        if (!engine_.code().empty()) {
            if (engine_.showingSymbols()) {
                engine_.clear();
            } else {
                if (engine_.candidates().empty()) return S_OK;
                candidate = engine_.control(Key::Enter).commit;
            }
            hideCandidates();
        }
        const auto generation = generation_;
        ComPtr<ITfContext> context(context_);
        ComPtr<TextService> self(this);
        return requestEdit(context.Get(), TF_ES_READWRITE,
            [self, context, generation, key, candidate](TfEditCookie cookie) {
                if (self->generation_ != generation || disabled(context.Get()) ||
                    restrictedScope(context.Get(), cookie)) return S_FALSE;
                auto preceding = precedingText(context.Get(), cookie);
                preceding += candidate;
                std::wstring text(candidate);
                const bool quoteOpen = self->quoteContext_.Get() == context.Get() && self->quoteOpen_;
                text += scj6::singlePunctuation(key, preceding, quoteOpen);
                return self->insertText(context.Get(), cookie, text);
            });
    }

    HRESULT finishKey(scj6::TypingEngine::Result result, char group = 0) {
        if (scj6::isSymbolMenu(group) && !result.commit.empty())
            return showSymbolGroup(static_cast<char>(result.commit.front()), group);
        if (engine_.code().empty()) hideCandidates();
        else publishCandidates();
        if (result.commit.empty()) return S_OK;
        const auto text = result.commit;
        const auto generation = generation_;
        ComPtr<ITfContext> context(context_);
        ComPtr<TextService> self(this);
        return requestEdit(context.Get(), TF_ES_READWRITE, [self, context, text, generation, group](TfEditCookie cookie) {
            if (self->generation_ != generation || disabled(context.Get()) ||
                restrictedScope(context.Get(), cookie)) return S_FALSE;
            return self->insertText(context.Get(), cookie, text, scj6::isPairGroup(group));
        });
    }

    HRESULT requestEdit(ITfContext* context, DWORD access, std::function<HRESULT(TfEditCookie)> callback,
                        DWORD scheduling = TF_ES_SYNC) {
        ComPtr<ITfEditSession> session;
        session.Attach(new (std::nothrow) EditSession(std::move(callback)));
        if (!session) return E_OUTOFMEMORY;
        HRESULT result = E_FAIL;
        HRESULT hr = context->RequestEditSession(client_, session.Get(), scheduling | access, &result);
        if (scheduling == TF_ES_SYNC &&
            (hr == TF_E_SYNCHRONOUS || (SUCCEEDED(hr) && result == TF_E_SYNCHRONOUS)))
            hr = context->RequestEditSession(client_, session.Get(), TF_ES_ASYNC | access, &result);
        return FAILED(hr) ? hr : result;
    }
    void publishCandidates() {
        if (!element_) {
            ComPtr<ITfDocumentMgr> document;
            context_->GetDocumentMgr(&document);
            element_.Attach(new CandidateElement(document.Get(), [this](bool show) {
                showPopup_ = show && !uiLess_;
                if (showPopup_ && !beginningUi_) refreshPosition();
                else popup_.close();
            }));
            element_->update(engine_);
            BOOL allowed = TRUE;
            beginningUi_ = true;
            const HRESULT hr = uiManager_->BeginUIElement(element_.Get(), &allowed, &uiId_);
            beginningUi_ = false;
            showPopup_ = SUCCEEDED(hr) && allowed && !uiLess_;
            if (FAILED(hr)) uiId_ = TF_INVALID_UIELEMENTID;
        } else {
            element_->update(engine_);
        }
        if (uiId_ != TF_INVALID_UIELEMENTID) uiManager_->UpdateUIElement(uiId_);
        refreshPosition();
    }
    void refreshPosition() {
        if (!context_ || engine_.code().empty() || positionPending_ || restricted_) return;
        try {
            ComPtr<ITfContext> context(context_);
            ComPtr<TextService> self(this);
            const auto generation = generation_;
            positionPending_ = true;
            const HRESULT hr = requestEdit(context.Get(), TF_ES_READ, [self, context, generation](TfEditCookie cookie) {
                if (self->generation_ != generation) return S_FALSE;
                self->positionPending_ = false;
                self->restricted_ = restrictedScope(context.Get(), cookie);
                if (self->restricted_) {
                    self->engine_.clear();
                    self->hideCandidates();
                    return S_FALSE;
                }
                if (!self->showPopup_ || self->engine_.code().empty()) return S_FALSE;
                self->position(context.Get(), cookie);
                return S_OK;
            });
            if (FAILED(hr)) {
                positionPending_ = false;
                popup_.close();
            }
        } catch (const std::bad_alloc&) {
            positionPending_ = false;
            popup_.close();
        }
    }
    void position(ITfContext* context, TfEditCookie cookie) {
        ComPtr<ITfContextView> view;
        if (FAILED(context->GetActiveView(&view))) return;
        HWND owner = nullptr;
        view->GetWnd(&owner);
        if (!owner) owner = GetFocus();
        TF_SELECTION selection{};
        ULONG found = 0;
        RECT caret{};
        BOOL clipped = FALSE;
        bool anchored = false;
        if (SUCCEEDED(context->GetSelection(cookie, TF_DEFAULT_SELECTION, 1, &selection, &found)) && found) {
            ComPtr<ITfRange> range;
            range.Attach(selection.range);
            if (range) {
                range->Collapse(cookie, selection.style.ase == TF_AE_START ? TF_ANCHOR_START : TF_ANCHOR_END);
                anchored = SUCCEEDED(view->GetTextExt(cookie, range.Get(), &caret, &clipped));
            }
        }
        if (!anchored || clipped || (caret.left == 0 && caret.right == 0 && caret.top == 0 && caret.bottom == 0)) {
            GUITHREADINFO info{};
            info.cbSize = sizeof(info);
            if (!GetGUIThreadInfo(GetCurrentThreadId(), &info) || !info.hwndCaret) {
                popup_.close();
                return;
            }
            caret = info.rcCaret;
            MapWindowPoints(info.hwndCaret, nullptr, reinterpret_cast<POINT*>(&caret), 2);
        }
        scj6::PopupContent content;
        content.status.assign(engine_.code().begin(), engine_.code().end());
        if (engine_.showingSymbols()) {
            content.status += L"   ";
            content.status += scj6::symbolCategory(engine_.code().front());
        }
        const auto& candidates = engine_.candidates();
        const auto start = engine_.page() * scj6::TypingEngine::pageSize;
        if (candidates.empty()) {
            content.status += L"   \u7121\u5019\u9078\u5b57";
        } else {
            const auto pages = (candidates.size() + scj6::TypingEngine::pageSize - 1) / scj6::TypingEngine::pageSize;
            content.status += L"   " + std::to_wstring(engine_.page() + 1) + L"/" + std::to_wstring(pages);
            content.selected = static_cast<unsigned>(engine_.selection() - start);
            constexpr std::wstring_view digits = L"1234567890";
            for (auto i = start; i < std::min(start + scj6::TypingEngine::pageSize, candidates.size()); ++i) {
                const auto& candidate = candidates[i];
                std::wstring line(1, digits[i - start]);
                line += L"  ";
                line += candidate.text == L"\u3000" ? L"\u5168\u5F62\u7A7A\u683C" : candidate.text;
                if (!candidate.remainingCode.empty()) {
                    line += L"  ";
                    line.append(candidate.remainingCode.begin(), candidate.remainingCode.end());
                } else if (candidate.shortcut) {
                    line += L"  ";
                    line += static_cast<wchar_t>(candidate.shortcut);
                }
                content.rows.push_back(std::move(line));
            }
        }
        popup_.show(owner, caret, content, &onPick, this);
    }
    static void onPick(void* data, unsigned index) {
        auto* self = static_cast<TextService*>(data);
        if (!self->context_ || index >= scj6::TypingEngine::pageSize) return;
        try {
            constexpr std::string_view digits = "1234567890";
            const char group = self->engine_.showingSymbols() ? self->engine_.code().front() : 0;
            self->finishKey(self->engine_.digit(digits[index]), group);
        } catch (const std::bad_alloc&) {
            self->endContext();
        }
    }

    ComPtr<ITfThreadMgr> manager_;
    ComPtr<ITfKeystrokeMgr> keyboard_;
    ComPtr<ITfUIElementMgr> uiManager_;
    ComPtr<ITfSource> threadSource_;
    ComPtr<ITfContext> context_;
    ComPtr<ITfContext> quoteContext_;
    bool quoteOpen_ = false;
    ComPtr<ITfSource> contextSource_;
    ComPtr<CandidateElement> element_;
    scj6::TypingEngine engine_;
    scj6::CandidateWindow popup_;
    TfClientId client_ = TF_CLIENTID_NULL;
    DWORD threadCookie_ = TF_INVALID_COOKIE;
    DWORD layoutCookie_ = TF_INVALID_COOKIE;
    DWORD editCookie_ = TF_INVALID_COOKIE;
    DWORD uiId_ = TF_INVALID_UIELEMENTID;
    unsigned generation_ = 0;
    bool haveKeyboardSink_ = false;
    bool showPopup_ = false;
    bool beginningUi_ = false;
    bool uiLess_ = false;
    bool positionPending_ = false;
    bool ignoreOwnEdit_ = false;
    bool restricted_ = false;
};

class Factory final : public IClassFactory, private ComLifetime {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** result) override {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (iid != IID_IUnknown && iid != IID_IClassFactory) return E_NOINTERFACE;
        *result = static_cast<IClassFactory*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return retain(); }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG remaining = relinquish();
        if (!remaining) delete this;
        return remaining;
    }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer, REFIID iid, void** result) override {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        auto* service = new (std::nothrow) TextService;
        if (!service) return E_OUTOFMEMORY;
        const HRESULT hr = service->QueryInterface(iid, result);
        service->Release();
        return hr;
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) override {
        if (lock) InterlockedIncrement(&serverReferences);
        else InterlockedDecrement(&serverReferences);
        return S_OK;
    }
};
}

void scj6::retainProviderModule() { InterlockedIncrement(&serverReferences); }
void scj6::releaseProviderModule() { InterlockedDecrement(&serverReferences); }

STDAPI DllGetClassObject(REFCLSID clsid, REFIID iid, void** result) {
    if (!result) return E_POINTER;
    *result = nullptr;
    if (clsid != scj6::serviceId) return CLASS_E_CLASSNOTAVAILABLE;
    auto* factory = new (std::nothrow) Factory;
    if (!factory) return E_OUTOFMEMORY;
    const HRESULT hr = factory->QueryInterface(iid, result);
    factory->Release();
    return hr;
}

STDAPI DllCanUnloadNow() {
    return InterlockedCompareExchange(&serverReferences, 0, 0) ? S_FALSE : S_OK;
}
