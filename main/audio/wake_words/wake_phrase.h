#pragma once

#include <string_view>

namespace wake_phrase {

// One basic Chinese character per untoned syllable. MultiNet validates the vocabulary.
inline bool Valid(std::string_view text, std::string_view pinyin) {
    if (text.size() < 6 || text.size() > 24 || text.size() % 3 != 0 || pinyin.size() > 55) {
        return false;
    }
    for (size_t i = 0; i < text.size(); i += 3) {
        auto a = static_cast<unsigned char>(text[i]);
        auto b = static_cast<unsigned char>(text[i + 1]);
        auto c = static_cast<unsigned char>(text[i + 2]);
        if (a < 0xe4 || a > 0xe9 || (a == 0xe4 && b < 0xb8) || (b & 0xc0) != 0x80 ||
            (c & 0xc0) != 0x80) {
            return false;
        }
    }
    size_t count = 1;
    size_t length = 0;
    for (char ch : pinyin) {
        if (ch == ' ' && length > 0) {
            ++count;
            length = 0;
        } else if (ch < 'a' || ch > 'z' || ++length > 6) {
            return false;
        }
    }
    return length != 0 && count == text.size() / 3;
}

}  // namespace wake_phrase
