#include "Chalkboard.h"

#include <cstdint>  // for uint32_t

#include "model/BackgroundConfig.h"  // for BackgroundConfig

namespace xoj::aula::board {

auto boardColor(const PageType& pt) -> std::optional<Color> {
    if (pt.isSpecial() || pt.config.empty()) {
        return std::nullopt;
    }
    uint32_t value = 0;
    if (!BackgroundConfig(pt.config).loadValueHex("board", value)) {
        return std::nullopt;
    }
    return Color(value | 0xff000000U);  // the paper is always opaque
}

auto paperColorAfterChange(const PageType& from, const PageType& to) -> std::optional<Color> {
    if (to.isSpecial()) {
        return std::nullopt;
    }
    if (auto color = boardColor(to)) {
        return color;
    }
    if (boardColor(from)) {
        return Colors::white;
    }
    return std::nullopt;
}

}  // namespace xoj::aula::board
