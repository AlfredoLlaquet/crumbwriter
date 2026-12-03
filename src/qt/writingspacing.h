#pragma once
#include <array>

struct TitleSpacing {
    enum Side { BlankBefore, BlankAfter };
    std::array<bool, 2> enabled{true, true};
    std::array<int, 2> height{60, 60};

    bool operator==(const TitleSpacing& other) const
    {
        return enabled == other.enabled && height == other.height;
    }
};

// All heights are percentages of the regular writing font.
struct WritingSpacing {
    TitleSpacing titles;
    int blankHeight = 60;
    int crumbGap = 25;
    bool autoBlank = true;
    static constexpr int maxPercent = 1000;

    bool operator==(const WritingSpacing& other) const
    {
        return titles == other.titles && blankHeight == other.blankHeight &&
               crumbGap == other.crumbGap && autoBlank == other.autoBlank;
    }
};
