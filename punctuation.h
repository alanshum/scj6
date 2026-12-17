// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <span>
#include <string_view>

namespace scj6 {

using namespace std::literals::string_view_literals;

// Common selections from the map's x, z, sbl, circ and star listings.
// The doubled ellipsis and dash are added as convenience entries.
inline constexpr auto endings = std::array{
    L"\u3002"sv, L"\uFF1F"sv, L"\uFF01"sv, L"\u2026\u2026"sv, L"\uFF0E"sv, L"\u2026"sv, L"\u2025"sv
};
inline constexpr auto opening = std::array{
    L"\u300C"sv, L"\u300E"sv, L"\u3010"sv, L"\uFF08"sv, L"\u300A"sv, L"\u3008"sv, L"\u3014"sv, L"\uFF5B"sv, L"\u201C"sv, L"\u2018"sv
};
inline constexpr auto closing = std::array{
    L"\u300D"sv, L"\u300F"sv, L"\u3011"sv, L"\uFF09"sv, L"\u300B"sv, L"\u3009"sv, L"\u3015"sv, L"\uFF5D"sv, L"\u201D"sv, L"\u2019"sv
};
inline constexpr auto basic = std::array{
    L"\uFF0C"sv, L"\u3002"sv, L"\u3001"sv, L"\uFF1B"sv, L"\uFF1A"sv, L"\uFF1F"sv, L"\uFF01"sv, L"\u2026\u2026"sv, L"\u2014\u2014"sv
};
inline constexpr auto quotePairs = std::array{
    L"\u300C\u300D"sv, L"\u300E\u300F"sv, L"\u300A\u300B"sv, L"\u3008\u3009"sv, L"\u2018\u2019"sv, L"\u201C\u201D"sv
};
inline constexpr auto bracketPairs = std::array{
    L"\uFF08\uFF09"sv, L"\uFF3B\uFF3D"sv, L"\uFF5B\uFF5D"sv, L"\u3010\u3011"sv, L"\u3014\u3015"sv, L"\u3016\u3017"sv
};
inline constexpr auto typography = std::array{
    L"\u00B7"sv, L"\u2027"sv, L"\uFF5E"sv, L"\uFF0F"sv, L"\uFF3C"sv, L"\uFF5C"sv, L"\uFF06"sv, L"\uFF0D"sv, L"\u2014"sv, L"\u2013"sv, L"\u2026"sv, L"\uFE4F"sv
};
inline constexpr auto shapes = std::array{
    L"\u2022"sv, L"\u25E6"sv, L"\u25CF"sv, L"\u25CB"sv, L"\u25CE"sv, L"\u25A0"sv, L"\u25A1"sv, L"\u25C6"sv, L"\u25C7"sv, L"\u2605"sv, L"\u2606"sv, L"\u203B"sv, L"\uFF0A"sv, L"\u3003"sv, L"\u25B3"sv, L"\u25B2"sv, L"\u25BD"sv, L"\u25BC"sv
};
inline constexpr auto numbering = std::array{
    L"\u2460"sv, L"\u2461"sv, L"\u2462"sv, L"\u2463"sv, L"\u2464"sv, L"\u2465"sv, L"\u2466"sv, L"\u2467"sv, L"\u2468"sv, L"\u2469"sv, L"\u3220"sv, L"\u3221"sv, L"\u3222"sv, L"\u3223"sv, L"\u3224"sv, L"\u3225"sv, L"\u3226"sv, L"\u3227"sv, L"\u3228"sv, L"\u3229"sv
};
inline constexpr auto statusMarks = std::array{
    L"\u2713"sv, L"\u2714"sv, L"\u2717"sv, L"\u2718"sv, L"\u2611"sv, L"\u2612"sv, L"\u2610"sv
};
inline constexpr auto arrows = std::array{
    L"\u2190"sv, L"\u2191"sv, L"\u2192"sv, L"\u2193"sv, L"\u2194"sv, L"\u2195"sv, L"\u2196"sv, L"\u2197"sv, L"\u2198"sv, L"\u2199"sv, L"\u21D2"sv, L"\u279C"sv, L"\u27A4"sv, L"\u21B8"sv, L"\u21B9"sv, L"\u21E7"sv
};
inline constexpr auto math = std::array{
    L"\uFF0B"sv, L"\uFF0D"sv, L"\u00D7"sv, L"\u00F7"sv, L"\uFF1D"sv, L"\u2260"sv, L"\u2248"sv, L"\u2264"sv, L"\u2265"sv, L"\u00B1"sv, L"\uFF05"sv, L"\u2103"sv, L"\u2109"sv, L"\u00B0"sv, L"\u221A"sv, L"\u221E"sv, L"\u2266"sv, L"\u2267"sv, L"\u2220"sv, L"\u222B"sv
};
inline constexpr auto misc = std::array{
    L"\u00A9"sv, L"\u00AE"sv, L"\u2122"sv, L"\u00A7"sv, L"\u00B6"sv, L"\u2020"sv, L"\u2021"sv, L"\uFF03"sv, L"\uFF20"sv, L"\u2116"sv, L"\u2121"sv, L"\u3012"sv
};
inline constexpr auto primaryMenu = std::array{
    L",  \u57FA\u672C\u6A19\u9EDE"sv, L"\"  \u5F15\u865F\u53CA\u66F8\u540D\u865F"sv, L"b  \u5404\u5F0F\u62EC\u865F"sv, L"~  \u9023\u63A5\u53CA\u5206\u9694"sv, L"s  \u9805\u76EE\u53CA\u8A3B\u91CB"sv, L"n  \u5E38\u7528\u5E8F\u865F"sv, L"v  \u52FE\u9078\u53CA\u72C0\u614B"sv, L"a  \u65B9\u5411\u7BAD\u5634"sv, L"m  \u6578\u5B78\u53CA\u8A08\u91CF"sv, L"o  \u5176\u4ED6\u5BE6\u7528\u7B26\u865F"sv, L";  \u78BC\u8868\u7E3D\u89BD"sv
};
inline constexpr auto catalog = std::array{
    L"x  \u6A19\u9EDE\u8207\u76F4\u6392"sv, L"q  \u5F15\u865F\u53CA\u62EC\u865F"sv, L"a  \u539F\u78BC\u8868\u7BAD\u5634"sv, L"m  \u539F\u78BC\u8868\u6578\u5B78"sv, L"u  \u55AE\u4F4D\u8207\u8CA8\u5E63"sv, L"s  \u5716\u5F62\u8207\u6A19\u8A18"sv, L"r  \u6578\u5B57\u8207\u7F85\u99AC\u6578\u5B57"sv, L"t  \u8868\u683C\u6846\u7DDA"sv
};

inline constexpr char symbolPrefix = '`';

inline bool isSymbolMenu(char key) {
    return key == symbolPrefix || key == ';';
}

inline std::span<const std::wstring_view> symbolChoices(char key) {
    switch (key) {
    case ',': return basic;
    case '.': return endings;
    case '[': return opening;
    case ']': return closing;
    case '~': return typography;
    case '"': return quotePairs;
    case 'b': return bracketPairs;
    case 'n': return numbering;
    case 'v': return statusMarks;
    case 'o': return misc;
    case 'a': return arrows;
    case 'm': return math;
    case 's': return shapes;
    case ';': return catalog;
    case symbolPrefix: return primaryMenu;
    default: return {};
    }
}

inline bool isPairGroup(char group) {
    return group == '"' || group == 'b';
}

inline bool isMenuChoice(char menu, wchar_t key) {
    // Keep the existing direct shortcuts on the main menu even when not numbered.
    if (menu == symbolPrefix && (key == L'.' || key == L'[' || key == L']' || key == L'u'))
        return true;
    for (auto choice : symbolChoices(menu)) {
        if (choice.front() == key) return true;
    }
    return false;
}

// Exact CIN codes provide complete sets in their original map order.
inline std::string_view symbolMapCode(char key) {
    switch (key) {
    case 'x': return "x";
    case 'q': return "sbl";
    case 'A': return "arrow";
    case 'M': return "math";
    case 'u': return "unit";
    case 'r': return "num";
    case 't': return "table";
    default: return {};
    }
}

inline std::wstring_view symbolCategory(char key) {
    switch (key) {
    case symbolPrefix: return L"\u7B26\u865F";
    case ';': return L"\u7B26\u865F\u7E3D\u89BD";
    case ',': return L"\u57FA\u672C\u6A19\u9EDE";
    case '.': return L"\u53E5\u672B\u6A19\u9EDE";
    case '[': return L"\u5DE6\u5F15\u865F\u53CA\u62EC\u865F";
    case ']': return L"\u53F3\u5F15\u865F\u53CA\u62EC\u865F";
    case 'A': return L"\u539F\u78BC\u8868\u7BAD\u5634";
    case 'M': return L"\u539F\u78BC\u8868\u6578\u5B78";
    default:
        for (auto choice : primaryMenu) {
            if (choice.front() == key) return choice.substr(3);
        }
        for (auto choice : catalog) {
            if (choice.front() == key) return choice.substr(3);
        }
        return L"";
    }
}

inline bool isPunctuation(wchar_t key) {
    switch (key) {
    case static_cast<wchar_t>(symbolPrefix):
    case L',': case L'.': case L';': case L':':
    case L'!': case L'?': case L'(': case L')':
    case L'"': case L'[': case L']': case L'~':
        return true;
    default: return false;
    }
}

inline wchar_t singlePunctuation(wchar_t key, std::wstring_view preceding, bool quoteOpen = false) {
    const bool afterDigit = !preceding.empty() && preceding.back() >= L'0' && preceding.back() <= L'9';
    switch (key) {
    case L',': return afterDigit ? L',' : L'\uFF0C';
    case L'.': return afterDigit ? L'.' : L'\u3002';
    case L';': return L'\uFF1B';
    case L':': return L'\uFF1A';
    case L'!': return L'\uFF01';
    case L'?': return L'\uFF1F';
    case L'(': return L'\uFF08';
    case L')': return L'\uFF09';
    case L'"': {
        for (auto it = preceding.rbegin(); it != preceding.rend(); ++it) {
            if (*it == L'\u300C') return L'\u300D';
            if (*it == L'\u300D') return L'\u300C';
        }
        return quoteOpen ? L'\u300D' : L'\u300C';
    }
    default: return key;
    }
}
}
