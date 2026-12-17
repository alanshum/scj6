#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace scj6 {

struct Candidate {
    std::wstring_view text;
    std::string_view remainingCode;
    char shortcut = '\0';
};

class TypingEngine {
public:
    static constexpr std::size_t pageSize = 10;
    enum class Key { Space, Enter, Backspace, Escape, PreviousPage, NextPage, Up, Down };
    struct Result {
        bool handled = false;
        std::wstring_view commit;
    };

    explicit TypingEngine(bool directSelection = false) : directSelection_(directSelection) {}
    Result letter(char key);
    Result digit(char key);
    Result control(Key key);
    void clear();
    void openSymbols(char key, std::span<const std::wstring_view> choices);
    void openMapSymbols(char key, std::string_view mapCode);
    bool showingSymbols() const { return symbols_; }

    const std::string& code() const { return code_; }
    const std::vector<Candidate>& candidates() const { return candidates_; }
    std::size_t page() const { return selected_ / pageSize; }
    std::size_t selection() const { return selected_; }

private:
    void refresh();
    Result commit(std::size_t index);

    bool directSelection_;
    bool symbols_ = false;
    std::string code_;
    std::vector<Candidate> candidates_;
    std::size_t selected_ = 0;
};

}
