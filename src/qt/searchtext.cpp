#include "searchtext.h"
#include "manuscripteditor.h"
#include <algorithm>

QString WritingSearchText::reset(ManuscriptEditor *editor)
{
    tables_.clear();
    const auto *doc = editor->document();
    const auto plain = prose_.reset(doc, !editor->showManuscriptMarkup());
    if (editor->showManuscriptMarkup() || !editor->model().isGeneric() ||
        !(plain.contains(u'┌') || plain.contains(u'┏') || plain.contains(u'╔'))) return plain;

    int copied = 0;
    QString result;
    for (auto block = doc->begin(); block.isValid(); block = block.next()) {
        if (!PrettyTable::isOpening(block.text())) continue;
        auto found = editor->tableAt(block);
        if (!found || found->firstBlock != block.blockNumber()) continue;
        const int from = prose_.visiblePosition(block.position());
        result += QStringView(plain).mid(copied, from - copied);
        const auto &table = found->parsed.table;
        Grid grid{};
        grid.start = result.size();
        grid.sourceStart = block.position();
        grid.columns = table.widths.size();
        for (const auto &row : table.rows) {
            for (const auto &cell : row) {
                if (!grid.cells.isEmpty()) result += u'\n';
                auto parsed = PrettyText::analyze(cell, false);
                const int start = result.size();
                result += parsed.words;
                grid.cells.append({start, std::move(parsed)});
            }
        }
        grid.layout = std::move(found->parsed.layout);
        for (int i = 0; i < grid.layout.lines.size(); ++i) {
            if (i) block = block.next();
            grid.lineStarts.append(block.position());
        }
        grid.sourceEnd = block.position() + block.length() - 1;
        grid.plainEnd = prose_.visiblePosition(grid.sourceEnd);
        grid.end = result.size();
        copied = grid.plainEnd;
        tables_.append(std::move(grid));
    }
    if (tables_.isEmpty()) return plain;
    result += QStringView(plain).mid(copied);
    return result;
}

int WritingSearchText::tableIndex(int visible) const
{
    const auto it = std::lower_bound(tables_.cbegin(), tables_.cend(), visible,
        [](const Grid &grid, int value) { return grid.end < value; });
    return int(it - tables_.cbegin());
}

bool WritingSearchText::crossesTableBoundary(int start, int end) const
{
    const int i = tableIndex(start);
    if (i == tables_.size()) return false;
    const auto &grid = tables_[i];
    return (start < grid.start && end >= grid.start) || (start >= grid.start && end > grid.end);
}

int WritingSearchText::Grid::cellAt(int visible) const
{
    const auto next = std::upper_bound(cells.cbegin(), cells.cend(), visible,
        [](int value, const Cell &cell) { return value < cell.start; });
    return qMax(0, int(next - cells.cbegin()) - 1);
}

int WritingSearchText::Grid::position(int visible, bool afterHidden) const
{
    const int index = cellAt(visible);
    const auto &cell = cells[index];
    const int offset = visible - cell.start;
    const int raw = afterHidden && offset < cell.text.source.size() ? cell.text.source[offset] : cell.text.caretAfter(offset);
    const auto point = layout.source({index / columns, index % columns, raw});
    return lineStarts[point.line] + point.offset;
}

int WritingSearchText::sourcePosition(int visible, bool afterHidden) const
{
    const int i = tableIndex(visible);
    if (i < tables_.size() && visible >= tables_[i].start) return tables_[i].position(visible, afterHidden);
    const int shift = i ? tables_[i-1].plainEnd - tables_[i-1].end : 0;
    return prose_.sourcePosition(visible + shift, afterHidden);
}

int WritingSearchText::visiblePosition(int source) const
{
    const auto grid = std::lower_bound(tables_.cbegin(), tables_.cend(), source,
        [](const Grid &g, int value) { return g.sourceEnd < value; });
    if (grid != tables_.cend() && source >= grid->sourceStart) {
        const auto next = std::upper_bound(grid->lineStarts.cbegin(), grid->lineStarts.cend(), source);
        const int y = int(next - grid->lineStarts.cbegin()) - 1;
        if (!y) return grid->start;
        if (y + 1 == grid->lineStarts.size()) return grid->end;
        const auto pos = grid->layout.position(y, source - grid->lineStarts[y]);
        const auto &cell = grid->cells[pos.row * grid->columns + pos.column];
        return cell.start + cell.text.visibleOffset(pos.offset);
    }
    const int shift = grid == tables_.cbegin() ? 0 : (grid-1)->end - (grid-1)->plainEnd;
    return prose_.visiblePosition(source) + shift;
}

QPair<int, int> WritingSearchText::visibleBounds(int first, int last) const
{
    // Physical lines interleave columns. A viewport showing the middle of
    // a tall row can include words from anywhere in each of its cells.
    int lo = visiblePosition(first), hi = visiblePosition(last);
    for (const auto &grid : tables_) {
        if (grid.sourceStart > last) break;
        if (grid.sourceEnd >= first) {
            lo = qMin(lo, grid.start);
            hi = qMax(hi, grid.end);
        }
    }
    return {lo, hi};
}

int WritingSearchText::liveSourcePosition(ManuscriptEditor *editor, int visible, bool afterHidden) const
{
    const int i = tableIndex(visible);
    if (i == tables_.size() || visible < tables_[i].start) return sourcePosition(visible, afterHidden);
    // Later replacements in this grid may already have changed its wrapping.
    // The logical prefix preceding this match and the opening border are stable.
    const auto &snapshot = tables_[i];
    const auto grid = editor->tableAt(editor->document()->findBlock(snapshot.sourceStart));
    if (!grid) return sourcePosition(visible, afterHidden);
    const int index = snapshot.cellAt(visible);
    const int row = index / snapshot.columns, col = index % snapshot.columns;
    const auto line = PrettyText::analyze(grid->parsed.table.rows[row][col], false);
    const int offset = visible - snapshot.cells[index].start;
    const int raw = afterHidden && offset < line.source.size() ? line.source[offset] : line.caretAfter(offset);
    const auto point = grid->parsed.layout.source({row, col, raw});
    return editor->document()->findBlockByNumber(grid->firstBlock + point.line).position() + point.offset;
}

QVector<QPair<int, int>> WritingSearchText::highlights(int start, int end) const
{
    const int i = tableIndex(start);
    if (i == tables_.size() || start < tables_[i].start || end > tables_[i].end)
        return {{sourcePosition(start, true), sourcePosition(end)}};
    QVector<QPair<int, int>> result;
    const auto &grid = tables_[i];
    const int first = grid.cellAt(start), last = grid.cellAt(end);
    for (int index = first; index <= last; ++index) {
        const auto &cell = grid.cells[index];
        const int lo = qMax(0, start - cell.start), hi = qMin(int(cell.text.words.size()), end - cell.start);
        if (lo >= hi) continue;
        const int rawStart = cell.text.source[lo], rawEnd = cell.text.source[hi-1] + 1;
        const int row = index / grid.columns, col = index % grid.columns;
        const auto from = grid.layout.source({row, col, rawStart});
        const auto to = grid.layout.source({row, col, rawEnd});
        for (int y = from.line; y <= to.line; ++y) {
            const auto &span = grid.layout.mapping[y].cells[col];
            const int a = qMax(rawStart, span.offset), b = qMin(rawEnd, span.offset + span.length);
            if (b > a) result.append({grid.lineStarts[y] + span.begin + a - span.offset,
                                      grid.lineStarts[y] + span.begin + b - span.offset});
        }
    }
    return result;
}
