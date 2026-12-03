#include "tableview.h"

#include <QFontMetricsF>
#include <QPainter>
#include <algorithm>
#include <cmath>
#include <numeric>

namespace {
qreal characterWidth(const PrettyTable::Table& table, const QFont& font, qreal available, QPaintDevice* device)
{
    const int count = 1 + 3 * int(table.widths.size()) + std::accumulate(table.widths.begin(), table.widths.end(), 0);
    return qMin(QFontMetricsF(font, device).horizontalAdvance(u'n'), qMax(1., available - 2.) / count);
}

struct Run {
    int start;
    QString text;
    QFont font;
    bool hidden;
};

qreal fitRun(QFont& font, const QString& text, qreal natural, qreal target, QPaintDevice* device)
{
    if (natural <= target || text.isEmpty()) return natural;
    auto measure = [&] { return QFontMetricsF(font, device).horizontalAdvance(text); };
    // Font backends quantize the requested stretch. For example, a requested
    // 5-pixel W can still take six pixels in a hinted DejaVu Serif face.
    const int normalStretch = font.stretch() ? font.stretch() : 100;
    int high = qBound(1, qFloor(normalStretch * target / natural), normalStretch);
    font.setStretch(high);
    qreal advance = measure();
    if (advance <= target) return advance;
    int low = 1;
    while (low < high) {
        const int next = (low + high + 1) / 2;
        font.setStretch(next);
        if (measure() <= target) low = next;
        else high = next - 1;
    }
    font.setStretch(low);
    advance = measure();
    if (advance <= target) return advance;
    // Some fonts supply a fixed-width glyph even at their minimum stretch.
    // Count the actual shaped spacing intervals (a grapheme may use several
    // UTF-16 units) and subtract the residual from their advances.
    font.setLetterSpacing(QFont::AbsoluteSpacing, 1.);
    const qreal intervals = measure() - advance;
    if (intervals > 0) {
        font.setLetterSpacing(QFont::AbsoluteSpacing, std::floor(64 * (target - advance) / intervals) / 64.);
        return measure();
    }
    font.setLetterSpacing(QFont::AbsoluteSpacing, 0.);
    return advance;
}

QList<Run> contentRuns(const QString& cell, const PrettyText::Line& parsed, int start, int count, const QFont& font)
{
    if (!count) return {};
    if (parsed.spans.isEmpty()) return {{0, cell.mid(start, count), font, false}};
    QList<Run> runs;
    int visible = parsed.visibleOffset(start);
    for (int i = start; i < start + count; ++i) {
        const bool hidden = visible >= parsed.source.size() || parsed.source[visible] != i;
        QFont face = font;
        if (!hidden) {
            if (parsed.styles[visible] & PrettyText::Bold) face.setBold(true);
            if (parsed.styles[visible] & PrettyText::Italic) face.setItalic(true);
            ++visible;
        }
        if (runs.isEmpty() || runs.last().font != face || runs.last().hidden != hidden)
            runs.append({i - start, {}, face, hidden});
        runs.last().text += cell[i];
    }
    return runs;
}
}

QList<QTextLayout::FormatRange> TableView::Formatter::formats(const PrettyTable::Parsed& parsed, int line, const QFont& font,
                                                              qreal available, QPaintDevice* device)
{
    const auto& text = parsed.layout.lines.at(line);
    const auto& physical = parsed.layout.mapping.at(line);
    const qreal unit = characterWidth(parsed.table, font, available, device);
    const QFontMetricsF metrics(font, device);
    QList<QTextLayout::FormatRange> result;
    auto space = [&](int start, int count, qreal width) {
        if (count <= 0) return;
        QTextCharFormat format;
        format.setFont(font);
        format.setForeground(Qt::transparent);
        format.setFontLetterSpacingType(QFont::AbsoluteSpacing);
        format.setFontLetterSpacing(std::floor(64 * (width - metrics.horizontalAdvance(text.mid(start, count))) / count) / 64.);
        result.append({start, count, format});
    };
    if (physical.row < 0) {
        space(0, int(text.size()), unit * text.size());
        return result;
    }
    const auto& row = parsed.table.rows[physical.row];
    if (row_.constData() != row.constData()) {
        row_ = row;
        styles_.clear();
        styles_.reserve(row.size());
        for (const auto& cell : row)
            styles_.append(PrettyText::hasPresentation(cell, false) ? PrettyText::analyze(cell, false) : PrettyText::Line{});
    }

    int start = 0;
    for (int col = 0; col < physical.cells.size(); ++col) {
        const auto& span = physical.cells[col];
        space(start, span.begin - start, 2 * unit); // vertical border and left margin
        const int chars = qMin(span.length, span.end - span.begin);
        const auto runs = contentRuns(row[col], styles_[col], span.offset, chars, font);
        qreal natural = 0;
        for (const auto& run : runs)
            if (!run.hidden) natural += QFontMetricsF(run.font, device).horizontalAdvance(run.text);
        const qreal capacity = parsed.table.widths[col] * unit;
        const qreal scale = natural > capacity ? capacity / natural : 1.;
        qreal used = 0;
        for (const auto& run : runs) {
            if (run.hidden) {
                space(span.begin + run.start, int(run.text.size()), 0);
                continue;
            }
            auto face = run.font;
            const qreal normalAdvance = QFontMetricsF(face, device).horizontalAdvance(run.text);
            const qreal advance = fitRun(face, run.text, normalAdvance, normalAdvance * scale, device);
            QTextCharFormat format;
            format.setFont(face);
            result.append({span.begin + run.start, int(run.text.size()), format});
            used += advance;
        }
        start = span.end + 1; // points at the next vertical border
        space(span.begin + chars, start - span.begin - chars, qMax(0., capacity - used) + unit);
    }
    space(start, int(text.size()) - start, unit);
    return result;
}

void TableView::drawBorders(QPainter& painter, const PrettyTable::Parsed& parsed, int line, const QRectF& bounds,
                            qreal left, qreal available, const QFont& font)
{
    const auto& table = parsed.table;
    const qreal unit = characterWidth(table, font, available, painter.device());
    const bool first = line == 0, last = line + 1 == parsed.layout.lines.size();
    const bool separator = parsed.layout.mapping[line].row < 0;
    const bool doubled = table.border == PrettyTable::Border::Double;
    const auto ink = painter.pen().color();
    auto stroke = [&](QLineF path, bool outer) {
        const bool heavy = table.border == PrettyTable::Border::Thick || (outer && table.border == PrettyTable::Border::Mixed);
        painter.setPen(QPen(ink, heavy ? 2. : 1., Qt::SolidLine, Qt::FlatCap));
        if (doubled) {
            const bool vertical = path.x1() == path.x2();
            painter.drawLine(path.translated(vertical ? -1.3 : 0., vertical ? 0. : -1.3));
            painter.drawLine(path.translated(vertical ? 1.3 : 0., vertical ? 0. : 1.3));
        } else painter.drawLine(path);
    };
    const qreal y = bounds.center().y();
    qreal x = left + unit * .5;
    const qreal x0 = x;
    for (int col = 0; col <= table.widths.size(); ++col) {
        stroke(QLineF(x, first ? y : bounds.top(), x, last ? y : bounds.bottom()), col == 0 || col == table.widths.size());
        if (col < table.widths.size()) x += unit * (table.widths[col] + 3);
    }
    if (separator) stroke(QLineF(x0, y, x, y), first || last);
}
