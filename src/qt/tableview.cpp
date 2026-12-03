#include "tableview.h"
#include "manuscriptlinks.h"
#include <QFontMetricsF>
#include <QPainter>
#include <algorithm>
#include <cmath>

using namespace TableView;

int Row::Cell::visible(int source, bool composition) const
{
    const int v = content.visibleOffset(source);
    if (draftAt < 0 || v < draftAt) return v;
    if (v == draftAt) return v + (composition ? draftCursor : 0);
    return v + draftSize;
}

int Row::Cell::source(int v) const
{
    if (draftAt >= 0 && v > draftAt) v -= qMin(draftSize, v - draftAt);
    return content.caretAfter(v);
}

int Row::Cell::lineAt(int v, bool trailing) const
{
    auto after = std::upper_bound(lines.cbegin(), lines.cend(), v,
        [](int index, const Line& line) { return index < line.start(); });
    const int i = qMax(0, int(after - lines.cbegin()) - 1);
    if (trailing && i > 0 && lines[i].start() == v && lines[i].paragraphStart == lines[i-1].paragraphStart) return i-1;
    return i;
}

Row::Row(const PrettyTable::Table& table, int row, qreal width, const QFont& font, QPaintDevice* device,
         int blankPercent, PrettyTable::Position fresh, const Draft& draft)
    : row_(row), border_(table.border)
{
    const QFontMetricsF metrics(font, device);
    const qreal normal = qMax(1., std::ceil(metrics.height()));
    const qreal padY = 3;
    width = qMax(1., width);
    height_ = normal + 2 * padY;
    // Retain a readable minimum for a very narrow column. Extra width is
    // distributed in manuscript proportions among the remaining columns.
    const qreal padding = qMax(2., metrics.horizontalAdvance(u' '));
    const qreal minimum = std::ceil(qMax(metrics.horizontalAdvance(u'W'), metrics.height()*1.5) + 2*padding);
    qreal remaining = qMax(width, minimum * table.widths.size());
    int units = table.width() - 1;
    QList<int> sorted = table.widths;
    std::sort(sorted.begin(), sorted.end());
    for (int chars : sorted) {
        if (remaining * (chars+3) >= minimum * units) break;
        units -= chars+3;
        remaining -= minimum;
    }
    const qreal unit = units ? remaining / units : 0;
    edges_.append(0);
    for (int col = 0; col < table.widths.size(); ++col) {
        const qreal left = edges_.last();
        const qreal right = left + qMax(minimum, unit * (table.widths[col] + 3));
        edges_.append(right);
        const qreal padX = qMin(qMax(2., metrics.horizontalAdvance(u' ')), (right - left) / 5);
        auto& cell = cells_.emplace_back();
        cell.content = PrettyText::analyze(table.rows[row][col], false);
        QString words = cell.content.words;
        auto styles = cell.content.styles;
        QList<QTextLayout::FormatRange> ranges;
        if (draft.column == col && !draft.text.isEmpty()) {
            cell.draftAt = cell.content.visibleOffset(draft.offset);
            cell.draftSize = draft.text.size();
            cell.draftCursor = draft.cursor;
            words.insert(cell.draftAt, draft.text);
            styles.insert(cell.draftAt, cell.draftSize, cell.content.styleAtCaret(draft.offset));
            for (auto format : draft.formats) {
                format.start += cell.draftAt;
                ranges.append(format);
            }
        }
        for (const auto& link : ManuscriptLinks::findAll(words)) {
            QTextCharFormat ink;
            ink.setFontUnderline(true);
            ranges.append({link.start, link.end - link.start, ink});
        }
        for (int i = 0; i < styles.size();) {
            const auto mask = styles[i];
            int end = i + 1;
            while (end < styles.size() && styles[end] == mask) ++end;
            QTextCharFormat format;
            if (mask & PrettyText::Bold) format.setFontWeight(QFont::Bold);
            if (mask & PrettyText::Italic) format.setFontItalic(true);
            if (mask) ranges.prepend({i, end - i, format});
            i = end;
        }
        qreal y = padY;
        for (int start = 0; start <= words.size();) {
            int end = words.indexOf(u'\n', start);
            if (end < 0) end = words.size();
            auto face = font;
            if (end == start && !(fresh.row == row && fresh.column == col && cell.visible(fresh.offset) == start)) {
                if (face.pixelSize() > 0) face.setPixelSize(qMax(1, qRound(face.pixelSize() * blankPercent / 100.)));
                else face.setPointSizeF(qMax(1., face.pointSizeF() * blankPercent / 100.));
            }
            auto layout = std::make_unique<QTextLayout>(words.mid(start, end-start), face, device);
            QTextOption options;
            options.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
            options.setFlags(QTextOption::IncludeTrailingSpaces);
            layout->setTextOption(options);
            QList<QTextLayout::FormatRange> local;
            for (const auto& format : ranges) {
                const int a = qMax(start, format.start), b = qMin(end, format.start + format.length);
                if (b > a) local.append({a - start, b - a, format.format});
            }
            layout->setFormats(local);
            layout->setCacheEnabled(true);
            layout->beginLayout();
            for (;;) {
                auto line = layout->createLine();
                if (!line.isValid()) break;
                line.setLeadingIncluded(true);
                line.setLineWidth(qMax(1., right - left - 2 * padX));
                line.setPosition({left + padX, y});
                cell.lines.append({line, start});
                y += line.height();
            }
            layout->endLayout();
            cell.paragraphs.push_back({start, std::move(layout)});
            start = end + 1;
        }
        height_ = qMax(height_, y + padY);
    }
    steps_ = qMax(1, qRound(height_ / normal));
}

QRectF Row::caret(int column, int offset, bool trailing) const
{
    const auto& cell = cells_[column];
    const int v = cell.visible(offset, true);
    const auto& line = cell.lines[cell.lineAt(v, trailing)];
    return {line.text.cursorToX(v - line.paragraphStart), line.text.y(), 1, line.text.height()};
}

PrettyTable::Position Row::hit(QPointF point, bool onCharacter, bool* trailing) const
{
    const auto it = std::upper_bound(edges_.cbegin(), edges_.cend(), point.x());
    const int col = qBound(0, int(it - edges_.cbegin()) - 1, int(cells_.size()) - 1);
    const auto& cell = cells_[col];
    const auto after = std::upper_bound(cell.lines.cbegin(), cell.lines.cend(), point.y(),
        [](qreal y, const Line& line) { return y < line.text.y(); });
    const auto& line = cell.lines[qMax(0, int(after - cell.lines.cbegin()) - 1)];
    if (onCharacter && !line.text.naturalTextRect().contains(point)) return {};
    const int v = line.paragraphStart + line.text.xToCursor(point.x(), onCharacter ? QTextLine::CursorOnCharacter : QTextLine::CursorBetweenCharacters);
    if (trailing) *trailing = cell.lines[cell.lineAt(v)].start() != line.start();
    const int offset = onCharacter ? cell.content.source.value(cell.content.visibleOffset(cell.source(v)), cell.source(v)) : cell.source(v);
    return {row_, col, offset};
}

int Row::Cell::offsetAt(int index, qreal x, bool& trailing) const
{
    const auto& line = lines[index];
    const int v = line.paragraphStart + line.text.xToCursor(x);
    trailing = lineAt(v) != index;
    return source(v);
}

int Row::move(int column, int offset, int delta, qreal x, bool trailing, bool& newTrailing) const
{
    const auto& cell = cells_[column];
    const int index = cell.lineAt(cell.visible(offset), trailing) + delta;
    if (index < 0 || index >= cell.lines.size()) return -1;
    return cell.offsetAt(index, x, newTrailing);
}

int Row::enter(int column, bool bottom, qreal x, bool& trailing) const
{
    const auto& cell = cells_[column];
    return cell.offsetAt(bottom ? int(cell.lines.size()) - 1 : 0, x, trailing);
}

int Row::edge(int column, int offset, bool end, bool trailing) const
{
    const auto& cell = cells_[column];
    const auto& line = cell.lines[cell.lineAt(cell.visible(offset), trailing)];
    return cell.source(line.start() + (end ? line.text.textLength() : 0));
}

void Row::stroke(QPainter& painter, QLineF line, bool outer) const
{
    const bool heavy = border_ == PrettyTable::Border::Thick || (outer && border_ == PrettyTable::Border::Mixed);
    auto pen = painter.pen();
    pen.setWidthF(heavy ? 2 : 1);
    pen.setCapStyle(Qt::FlatCap);
    painter.setPen(pen);
    if (border_ == PrettyTable::Border::Double) {
        const bool vertical = line.x1() == line.x2();
        const QPointF d(vertical ? 1.3 : 0, vertical ? 0 : 1.3);
        painter.drawLine(line.translated(d));
        painter.drawLine(line.translated(-d));
    } else painter.drawLine(line);
}

void Row::drawHorizontal(QPainter& painter, QPointF origin, bool first, bool last) const
{
    for (int i = 0; i < edges_.size(); ++i) {
        const auto center = origin + QPointF(edges_[i], 0);
        stroke(painter, {center - QPointF(0, first ? 0 : 2), center + QPointF(0, last ? 0 : 2)}, i == 0 || i + 1 == edges_.size());
    }
    stroke(painter, {origin, origin + QPointF(width(), 0)}, first || last);
}

void Row::draw(QPainter& painter, QPointF origin, const QList<Highlight>& highlights) const
{
    for (int col = 0; col < int(cells_.size()); ++col) {
        const auto& cell = cells_[col];
        painter.save();
        painter.setClipRect(QRectF(origin + QPointF(edges_[col], 0), QSizeF(edges_[col+1]-edges_[col], height_)), Qt::IntersectClip);
        for (const auto& p : cell.paragraphs) {
            QList<QTextLayout::FormatRange> ranges;
            for (const auto& mark : highlights) {
                if (mark.column != col) continue;
                const int a = qMax(0, cell.visible(mark.first) - p.start);
                const int b = qMin(int(p.layout->text().size()), cell.visible(mark.last) - p.start);
                if (a < b) ranges.append({a, b-a, mark.format});
            }
            p.layout->draw(&painter, origin, ranges);
        }
        painter.restore();
    }
    for (int i = 0; i < edges_.size(); ++i) {
        QPointF top = origin + QPointF(edges_[i], 0);
        stroke(painter, {top, top + QPointF(0, height_)}, i == 0 || i + 1 == edges_.size());
    }
}
