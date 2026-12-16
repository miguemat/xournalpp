#include "Formula.h"

#include <cctype>   // for isdigit, isalpha
#include <utility>  // for pair

namespace xoj::aula {

auto superscriptOf(char c) -> std::string {
    switch (c) {
        case '0': return "⁰";
        case '1': return "¹";
        case '2': return "²";
        case '3': return "³";
        case '4': return "⁴";
        case '5': return "⁵";
        case '6': return "⁶";
        case '7': return "⁷";
        case '8': return "⁸";
        case '9': return "⁹";
        case '+': return "⁺";
        case '-': return "⁻";
        case '=': return "⁼";
        case '(': return "⁽";
        case ')': return "⁾";
        case 'n': return "ⁿ";
        case 'i': return "ⁱ";
        case 'x': return "ˣ";
        case 'y': return "ʸ";
        case 'a': return "ᵃ";
        case 'b': return "ᵇ";
        case 'c': return "ᶜ";
        case 'd': return "ᵈ";
        case 'e': return "ᵉ";
        case 'k': return "ᵏ";
        case 'm': return "ᵐ";
        case 't': return "ᵗ";
        default: return "";
    }
}

auto subscriptOf(char c) -> std::string {
    switch (c) {
        case '0': return "₀";
        case '1': return "₁";
        case '2': return "₂";
        case '3': return "₃";
        case '4': return "₄";
        case '5': return "₅";
        case '6': return "₆";
        case '7': return "₇";
        case '8': return "₈";
        case '9': return "₉";
        case '+': return "₊";
        case '-': return "₋";
        case '=': return "₌";
        case '(': return "₍";
        case ')': return "₎";
        case 'a': return "ₐ";
        case 'e': return "ₑ";
        case 'o': return "ₒ";
        case 'x': return "ₓ";
        case 'i': return "ᵢ";
        case 'n': return "ₙ";
        case 'm': return "ₘ";
        case 'k': return "ₖ";
        case 't': return "ₜ";
        case 'f': return "f";  // no subscript f in Unicode: keep it
        default: return "";
    }
}

namespace {
auto isDigit(char c) -> bool { return c >= '0' && c <= '9'; }
auto isLetter(char c) -> bool { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }

/// Convert a group (after ^ or _): one character, a signed number, or a parenthesized group
auto readGroup(const std::string& s, size_t& i, std::string (*conv)(char)) -> std::string {
    std::string out;
    auto add = [&](char c) {
        std::string t = conv(c);
        out += t.empty() ? std::string(1, c) : t;
    };
    if (i < s.size() && s[i] == '(') {
        int depth = 0;
        size_t j = i;
        for (; j < s.size(); ++j) {
            if (s[j] == '(') {
                depth++;
            } else if (s[j] == ')' && --depth == 0) {
                break;
            }
        }
        for (size_t k = i + 1; k < j && k < s.size(); ++k) {
            add(s[k]);
        }
        i = j < s.size() ? j + 1 : j;
        return out;
    }
    if (i < s.size() && (s[i] == '-' || s[i] == '+')) {
        add(s[i++]);
    }
    if (i < s.size() && isDigit(s[i])) {
        while (i < s.size() && isDigit(s[i])) {
            add(s[i++]);
        }
        return out;
    }
    if (i < s.size()) {
        add(s[i++]);
    }
    return out;
}
}  // namespace

auto formatFormula(const std::string& text) -> std::string {
    // Arrows and symbols first (longest first)
    std::string s;
    const std::pair<const char*, const char*> arrows[] = {
            {"<=>", "⇌"}, {"<->", "⇄"}, {"-->", "→"}, {"->", "→"}, {"<-", "←"}, {"=>", "⇒"},
            {"!=", "≠"},  {"<=", "≤"},  {">=", "≥"},  {"+-", "±"}, {"~=", "≈"}};
    for (size_t i = 0; i < text.size();) {
        bool done = false;
        for (const auto& [from, to]: arrows) {
            const std::string f(from);
            if (text.compare(i, f.size(), f) == 0) {
                // "Cl-" followed by ">"? not an arrow if it is a charge: "->" always means an arrow
                s += to;
                i += f.size();
                done = true;
                break;
            }
        }
        if (!done) {
            s += text[i++];
        }
    }

    std::string out;
    // Whether we are inside a chemical/physical symbol (after a letter, a ')' or a subscript)
    bool afterSymbol = false;
    for (size_t i = 0; i < s.size();) {
        const char c = s[i];
        if (c == '^') {
            i++;
            out += readGroup(s, i, superscriptOf);
            afterSymbol = true;
            continue;
        }
        if (c == '_') {
            i++;
            out += readGroup(s, i, subscriptOf);
            afterSymbol = true;
            continue;
        }
        if (c == '*') {
            out += "·";
            i++;
            afterSymbol = false;
            continue;
        }
        if (isDigit(c) && afterSymbol) {
            // Digits after an element: a subscript (H2), or a charge if followed by + or - at the end of the token
            size_t j = i;
            while (j < s.size() && isDigit(s[j])) {
                j++;
            }
            const bool charge = j < s.size() && (s[j] == '+' || s[j] == '-') &&
                                (j + 1 == s.size() || s[j + 1] == ' ' || s[j + 1] == ')' || s[j + 1] == ']');
            if (charge) {
                for (size_t k = i; k <= j; ++k) {
                    out += superscriptOf(s[k]);
                }
                i = j + 1;
            } else {
                for (size_t k = i; k < j; ++k) {
                    out += subscriptOf(s[k]);
                }
                i = j;
            }
            continue;
        }
        if ((c == '+' || c == '-') && afterSymbol &&
            (i + 1 == s.size() || s[i + 1] == ' ' || s[i + 1] == ')' || s[i + 1] == ']')) {
            // Na+ , Cl-  (a sign right after an element, at the end of the token)
            out += superscriptOf(c);
            i++;
            continue;
        }
        if (c == ' ' && afterSymbol && i + 2 < s.size() + 1) {
            // "SO4 2-": a charge written after a space
            size_t j = i + 1;
            while (j < s.size() && isDigit(s[j])) {
                j++;
            }
            if (j > i + 1 && j < s.size() && (s[j] == '+' || s[j] == '-') &&
                (j + 1 == s.size() || s[j + 1] == ' ')) {
                for (size_t k = i + 1; k <= j; ++k) {
                    out += superscriptOf(s[k]);
                }
                i = j + 1;
                continue;
            }
        }
        out += c;
        afterSymbol = isLetter(c) || c == ')' || c == ']';
        i++;
    }
    return out;
}

}  // namespace xoj::aula
