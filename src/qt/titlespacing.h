#pragma once
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextFormat>
#include <array>
#include <optional>

struct TitleSpacing {
    enum Side { BlankBefore, BlankAfter, MarginBefore, MarginAfter };
    // Undoable editing metadata on real spacer paragraphs. It has no representation
    // in the manuscript or .fmt; opening a file derives blank roles from its headings.
    static constexpr int blockSideProperty = QTextFormat::UserProperty + 490;
    std::array<bool, 4> enabled { true, true, false, false };
    std::array<int, 4> height { 10, 6, 10, 6 };
    bool operator==(const TitleSpacing& o) const
    {
        return enabled == o.enabled && height == o.height;
    }
    QByteArray encode() const
    {
        QJsonObject all;
        for (int i = 0; i < 4; ++i)
            all.insert(keys[i], QJsonObject { { "enabled", enabled[i] }, { "points", height[i] } });
        return QJsonDocument(all).toJson();
    }
    static std::optional<TitleSpacing> decode(const QByteArray& data)
    {
        TitleSpacing value;
        const auto all = QJsonDocument::fromJson(data).object();
        for (int i = 0; i < 4; ++i) {
            const auto row = all.value(keys[i]).toObject();
            const auto points = row.value("points");
            const int n = points.toInt(-1);
            if (!row.value("enabled").isBool() || n < 0 || n > 1000 || points.toDouble() != n)
                return {};
            value.enabled[i] = row.value("enabled").toBool();
            value.height[i] = n;
        }
        return value;
    }
    inline static constexpr const char* keys[] = { "blankBefore", "blankAfter", "marginBefore", "marginAfter" };
};
