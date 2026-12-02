#pragma once
#include <QJsonDocument>
#include <QJsonObject>
#include <array>
#include <optional>

struct TitleSpacing {
    enum Side { BlankBefore, BlankAfter, MarginBefore, MarginAfter };
    std::array<bool, 4> enabled { true, true, false, false };
    std::array<int, 4> height { 10, 6, 10, 6 };
    bool operator==(const TitleSpacing& other) const
    {
        return enabled == other.enabled && height == other.height;
    }
};

struct ParagraphSpacing {
    int crumb = 25;
    int generic = 0;
    static constexpr int maxPercent = 1000;
    bool operator==(const ParagraphSpacing& other) const
    {
        return crumb == other.crumb && generic == other.generic;
    }
};

struct WritingSpacing {
    TitleSpacing titles;
    ParagraphSpacing paragraphs;
    bool operator==(const WritingSpacing& other) const
    {
        return titles == other.titles && paragraphs == other.paragraphs;
    }
    QByteArray encode() const
    {
        QJsonObject all;
        for (int i = 0; i < 4; ++i)
            all.insert(keys[i], QJsonObject {{ "enabled", titles.enabled[i] }, { "points", titles.height[i] }});
        all.insert("paragraphSpacing", QJsonObject {{ "crumb", paragraphs.crumb }, { "generic", paragraphs.generic }});
        return QJsonDocument(all).toJson();
    }
    static std::optional<WritingSpacing> decode(const QByteArray& data)
    {
        WritingSpacing value;
        const auto all = QJsonDocument::fromJson(data).object();
        for (int i = 0; i < 4; ++i) {
            const auto row = all.value(keys[i]).toObject();
            const auto points = row.value("points");
            const int n = points.toInt(-1);
            if (!row.value("enabled").isBool() || n < 0 || n > 1000 || points.toDouble() != n)
                return {};
            value.titles.enabled[i] = row.value("enabled").toBool();
            value.titles.height[i] = n;
        }
        // Earlier .fmt files keep their title settings and start at the factory paragraph values.
        if (all.contains("paragraphSpacing")) {
            const auto row = all.value("paragraphSpacing").toObject();
            const int crumb = row.value("crumb").toInt(-1);
            const int generic = row.value("generic").toInt(-1);
            if (crumb < 0 || crumb > ParagraphSpacing::maxPercent || generic < 0 || generic > ParagraphSpacing::maxPercent)
                return {};
            value.paragraphs = {crumb, generic};
        }
        return value;
    }
private:
    inline static constexpr const char* keys[] = { "blankBefore", "blankAfter", "marginBefore", "marginAfter" };
};
