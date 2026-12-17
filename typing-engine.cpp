#include "typing-engine.h"

#include <algorithm>
#include <cstdint>
#include <iterator>

namespace scj6 {
namespace {
struct Entry {
    std::string_view code;
    std::wstring_view text;
    std::uint32_t order;
    bool privateUse;
};

constexpr Entry entries[] = {
#include "scj6-index.inc"
};

constexpr std::string_view shortcuts = "sdfg";

const Entry* lowerBound(std::string_view code) {
    return std::lower_bound(std::begin(entries), std::end(entries), code,
                            [](const Entry& entry, std::string_view value) { return entry.code < value; });
}

bool terminalAlias(const Entry* entry, std::string_view code, std::wstring_view text) {
    return entry != std::end(entries) && entry->code == code && entry->text == text &&
           (entry + 1 == std::end(entries) || !(entry + 1)->code.starts_with(code));
}
}

void TypingEngine::clear() {
    symbols_ = false;
    code_.clear();
    candidates_.clear();
    selected_ = 0;
}

void TypingEngine::openSymbols(char key, std::span<const std::wstring_view> choices) {
    clear();
    code_.assign(1, key);
    symbols_ = true;
    for (const auto choice : choices) candidates_.push_back({choice, {}});
}

void TypingEngine::openMapSymbols(char key, std::string_view mapCode) {
    openSymbols(key, {});
    for (const Entry* entry = lowerBound(mapCode);
         entry != std::end(entries) && entry->code == mapCode; ++entry) {
        if (!entry->privateUse && std::none_of(candidates_.begin(), candidates_.end(),
             [entry](const Candidate& candidate) { return candidate.text == entry->text; }))
            candidates_.push_back({entry->text, {}});
    }
}

void TypingEngine::refresh() {
    candidates_.clear();
    selected_ = 0;
    if (code_.empty()) return;

    const Entry* next = lowerBound(code_);
    while (next != std::end(entries) && next->code == code_) {
        candidates_.push_back({next->text, {}});
        ++next;
    }

    std::string aliasCode = code_;
    aliasCode.push_back('\0');
    if (directSelection_) {
        for (std::size_t rank = 1; rank < candidates_.size() && rank <= shortcuts.size(); ++rank) {
            aliasCode.back() = shortcuts[rank - 1];
            if (terminalAlias(lowerBound(aliasCode), aliasCode, candidates_[rank].text))
                candidates_[rank].shortcut = shortcuts[rank - 1];
        }
    }

    std::vector<const Entry*> completions;
    for (; next != std::end(entries) && next->code.starts_with(code_); ++next) {
        if (next->privateUse) continue;
        const auto suffix = next->code.substr(code_.size());
        if (suffix.size() == 1) {
            const auto shortcut = shortcuts.find(suffix.front());
            if (shortcut != std::string_view::npos && shortcut + 1 < candidates_.size() &&
                candidates_[shortcut + 1].shortcut == suffix.front())
                continue;
        }
        completions.push_back(next);
    }
    std::sort(completions.begin(), completions.end(),
              [](const Entry* left, const Entry* right) { return left->order < right->order; });
    for (const Entry* entry : completions)
        candidates_.push_back({entry->text, entry->code.substr(code_.size())});
}

TypingEngine::Result TypingEngine::commit(std::size_t index) {
    if (index >= candidates_.size()) return {true, {}};
    const auto text = candidates_[index].text;
    clear();
    return {true, text};
}

TypingEngine::Result TypingEngine::letter(char key) {
    if (key < 'a' || key > 'z') return {};
    if (symbols_) clear();
    const std::size_t rank = shortcuts.find(key);
    if (rank != std::string_view::npos && rank + 1 < candidates_.size() &&
        candidates_[rank + 1].shortcut == key)
        return commit(rank + 1);

    code_.push_back(key);
    refresh();
    return {true, {}};
}

TypingEngine::Result TypingEngine::digit(char key) {
    if (code_.empty() || key < '0' || key > '9') return {};
    const std::size_t slot = key == '0' ? 9 : static_cast<std::size_t>(key - '1');
    return commit(page() * pageSize + slot);
}

TypingEngine::Result TypingEngine::control(Key key) {
    if (code_.empty()) return {};
    const auto firstOnPage = page() * pageSize;
    switch (key) {
    case Key::Space:
        return commit(firstOnPage);
    case Key::Enter:
        return commit(selected_);
    case Key::Backspace:
        if (symbols_) clear();
        else {
            code_.pop_back();
            refresh();
        }
        break;
    case Key::Escape:
        clear();
        break;
    case Key::PreviousPage:
        if (firstOnPage >= pageSize) selected_ = firstOnPage - pageSize;
        break;
    case Key::NextPage:
        if (firstOnPage + pageSize < candidates_.size()) selected_ = firstOnPage + pageSize;
        break;
    case Key::Up:
        if (selected_) --selected_;
        break;
    case Key::Down:
        if (selected_ + 1 < candidates_.size()) ++selected_;
        break;
    }
    return {true, {}};
}

}
