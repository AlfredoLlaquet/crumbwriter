#include "prettytable.h"

#include <QCoreApplication>
#include <QTextBoundaryFinder>
#include <glib.h>
#include <algorithm>
#include <limits>

namespace PrettyTable {
namespace {

QString message(const char *text)
{
    return QCoreApplication::translate("PrettyTable", text);
}

bool fail(QString *error, const QString &reason)
{
    if (error) *error = reason;
    return false;
}

// A generated UTF-16 grid includes a full-width physical line for each row and border.
// Bound the resulting manuscript edit as a whole, including tall wrapped rows.
constexpr qint64 maxGridPositions = 8 * 1024 * 1024;

struct Strokes {
    QChar topLeft, topJoin, topRight, bottomLeft, bottomJoin, bottomRight;
    QChar middleLeft, middleJoin, middleRight, outsideHorizontal, insideHorizontal;
    QChar outsideVertical, insideVertical;
};
constexpr Strokes strokes[] {
    {u'┌',u'┬',u'┐',u'└',u'┴',u'┘',u'├',u'┼',u'┤',u'─',u'─',u'│',u'│'},
    {u'┏',u'┳',u'┓',u'┗',u'┻',u'┛',u'┣',u'╋',u'┫',u'━',u'━',u'┃',u'┃'},
    {u'┏',u'┯',u'┓',u'┗',u'┷',u'┛',u'┠',u'┼',u'┨',u'━',u'─',u'┃',u'│'},
    {u'╔',u'╦',u'╗',u'╚',u'╩',u'╝',u'╠',u'╬',u'╣',u'═',u'═',u'║',u'║'}
};

bool horizontal(QChar c) { return c == u'─' || c == u'━' || c == u'═'; }
bool vertical(QChar c) { return c == u'│' || c == u'┃' || c == u'║'; }
bool bottom(QChar c) { return c == u'└' || c == u'┗' || c == u'╚'; }
bool middle(QChar c) { return c == u'├' || c == u'┣' || c == u'┠' || c == u'╠'; }
bool junction(QChar c)
{
    return QStringView(u"┌┬┐└┴┘├┼┤┏┳┓┗┻┛┣╋┫┯┷┠┨╔╦╗╚╩╝╠╬╣│┃║").contains(c);
}

struct Glyph {
    int start;
    int end;
    int width;
};

int clusterWidth(QStringView cluster)
{
    for (int i = 0; i < cluster.size(); ++i) {
        char32_t cp = cluster[i].unicode();
        if (QChar::isHighSurrogate(cp) && i + 1 < cluster.size() && cluster[i + 1].isLowSurrogate()) {
            cp = QChar::surrogateToUcs4(cluster[i], cluster[i + 1]);
            ++i;
        }
        if (cp >= 0x1100 && (g_unichar_iswide(cp) || cp == 0xfe0f || cp == 0x20e3 || (cp >= 0x1f1e6 && cp <= 0x1f1ff)))
            return 2;
    }
    return 1;
}

QList<Glyph> glyphs(QStringView text)
{
    QList<Glyph> result;
    result.reserve(text.size());
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text.data(), text.size());
    int last = 0;
    for (int end = finder.toNextBoundary(); end >= 0; end = finder.toNextBoundary()) {
        result.append({last, end, clusterWidth(text.mid(last, end - last))});
        last = end;
    }
    return result;
}

int largestGlyph(QStringView text)
{
    // Cluster width is the maximum of its constituent scalars. The same
    // scan gives the widest indivisible character anywhere in the input.
    return clusterWidth(text);
}

int contentWidth(const QList<int> &widths)
{
    int total = 0;
    for (int w : widths) total += w;
    return total;
}

QList<int> minima(const Table &table)
{
    QList<int> result(table.widths.size(), 1);
    for (const auto &row : table.rows) {
        for (int c = 0; c < result.size(); ++c)
            if (result[c] == 1) result[c] = largestGlyph(row[c]);
    }
    return result;
}

// Keep hand-set widths in proportion as far as the character grid permits.
// A largest-remainder pass assigns every spare position, with ties going left.
QList<int> distribute(int target, const QList<int> &old, const QList<int> &minimum)
{
    QList<int> result = minimum;
    int remaining = target - contentWidth(minimum);
    if (remaining < 0 || old.isEmpty()) return {};
    QList<qint64> weights;
    qint64 sum = 0;
    for (int i = 0; i < old.size(); ++i) {
        const int weight = qMax(0, old[i] - minimum[i]);
        weights.append(weight);
        sum += weight;
    }
    if (!sum) { weights.fill(1); sum = weights.size(); }
    QList<int> order;
    int assigned = 0;
    for (int i = 0; i < old.size(); ++i) {
        const qint64 product = qint64(remaining) * weights[i];
        const int share = int(product / sum);
        result[i] += share;
        assigned += share;
        weights[i] = product % sum;
        order.append(i);
    }
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return weights[a] > weights[b]; });
    for (int i = 0; i < remaining - assigned; ++i) ++result[order[i]];
    return result;
}

bool listItem(QStringView text)
{
    if (text.size() < 2) return false;
    if (QStringView(u"*·•‣–-").contains(text.front())) return text[1] == u' ';
    if (!text.front().isDigit()) return false;
    int i = 0;
    while (i < text.size() && (text[i].isDigit() || text[i] == u'.')) ++i;
    if (i == 0) return false;
    if (i < text.size() && text[i] == u')') ++i;
    else if (text[i - 1] != u'.') return false;
    return i < text.size() && text[i] == u' ';
}

enum Join { Together, Space, Newline };

// With a full line, an unbroken word can continue on the next line. A new
// word too long for the remaining space normally marks a word wrap. Short,
// independently written lines and new list items retain a real line break.
Join naturalJoin(QStringView previous, QStringView next, int width)
{
    if (next.startsWith(u' ')) return Together;
    if (listItem(next)) return Newline;
    const int used = displayWidth(previous);
    if (used >= width) return Together;
    if (used + 1 == width && !next.isEmpty()) {
        int first = next.front().isHighSurrogate() && next.size() > 1 ? 2 : 1;
        if (first < next.size() && (next[first] == u'\ufe0f' || next[first] == u'\u20e3')) ++first;
        if (clusterWidth(next.first(first)) == 2) return Together;
    }
    int wordEnd = next.indexOf(u' ');
    if (wordEnd < 0) wordEnd = next.size();
    if (used + 1 + displayWidth(next.left(wordEnd)) > width) return Space;
    return Newline;
}

struct Piece {
    int start = 0;
    int length = 0;
    int width = 0;
};

QList<Piece> wrapParagraph(QStringView text, int base, int width)
{
    if (text.isEmpty()) return {{base, 0, 0}};
    const auto gs = glyphs(text);
    QList<Piece> result;
    for (int i = 0; i < gs.size();) {
        int end = i, used = 0, wordBreak = -1, beforeSpace = 0;
        while (end < gs.size() && used + gs[end].width <= width) {
            if (end > i && text[gs[end].start] == u' ' && text[gs[end - 1].start] != u' ') {
                wordBreak = end;
                beforeSpace = used;
            }
            used += gs[end].width;
            ++end;
        }
        // A caller which supplies a wider grapheme directly in rows still
        // gets its full original text. Normal editing validates this in setCell.
        if (end == i) { used = gs[end].width; ++end; }
        if (end < gs.size() && wordBreak > i && text[gs[end].start] != u' ') {
            end = wordBreak;
            used = beforeSpace;
        }
        const int finish = gs[end - 1].end;
        result.append({base + gs[i].start, finish - gs[i].start, used});
        if (end < gs.size() && text[gs[end].start] == u' ' && end + 1 < gs.size()
            && text[gs[end + 1].start] != u' ' && used < width
            && naturalJoin(text.mid(gs[i].start, finish - gs[i].start), text.mid(gs[end + 1].start), width) == Space)
            ++end; // the word wrap implicitly carries this one ordinary space
        i = end;
    }
    return result;
}

// A grid made solely of printable characters and padding has an ambiguity
// when a word boundary, an explicit break or several spaces fall exactly
// between two fragments. Ordinary word wraps and short hard lines use zero
// extra physical lines. When necessary, empty fields between the fragments
// record the distinction in the Pretty Text itself, even at a width of one.
int blankLinesForBreak(int count, Join natural)
{
    if (natural == Together) return 2 * count;
    if (natural == Space) return 2 * count - 1;
    return count == 1 ? 0 : 2 * count - 3;
}

int blankLinesForSpaces(int count, Join natural)
{
    if (natural == Together) return count == 0 ? 0 : 2 * count - 1;
    if (natural == Space) return count == 1 ? 0 : 2 * qMax(1, count);
    return 2 * (count + 1);
}

QString readGap(int blanks, Join natural)
{
    if (!blanks) {
        if (natural == Newline) return QStringLiteral("\n");
        if (natural == Space) return QStringLiteral(" ");
        return {};
    }
    const bool odd = blanks % 2;
    if (natural == Together)
        return odd ? QString((blanks + 1) / 2, u' ') : QString(blanks / 2, u'\n');
    if (natural == Space)
        return odd ? QString((blanks + 1) / 2, u'\n') : QString(blanks == 2 ? 0 : blanks / 2, u' ');
    return odd ? QString((blanks + 3) / 2, u'\n') : QString(blanks / 2 - 1, u' ');
}

QList<Piece> paragraphPieces(QStringView value, int base, int width)
{
    const auto raw = wrapParagraph(value, base, width);
    if (raw.size() <= 1) return raw;
    QList<Piece> output;
    for (Piece part : raw) {
        const int offset = part.start - base;
        while (part.length && value[offset + part.length - 1] == u' ') {
            --part.length;
            --part.width;
        }
        if (!part.length) continue;
        if (!output.isEmpty()) {
            const Piece previous = output.last();
            const int start = previous.start + previous.length;
            const int spaces = part.start - start;
            if (spaces && spaces <= width - part.width) {
                // A spare position can carry an actual leading word space.
                // Keep the usual word-wrap appearance when its space is implicit.
                const auto natural = naturalJoin(value.mid(previous.start - base, previous.length),
                                                 value.mid(offset, part.length), width);
                if (spaces != 1 || natural != Space) {
                    part.start = start;
                    part.length += spaces;
                    part.width += spaces;
                }
            }
            const auto natural = naturalJoin(value.mid(previous.start - base, previous.length),
                                             value.mid(part.start - base, part.length), width);
            const int gap = part.start - start;
            const int blank = blankLinesForSpaces(gap, natural);
            for (int i = 0; i < blank; ++i) output.append({start + qMin(i, gap), 0, 0});
        } else {
            // Leading all-space segments can be genuine list indentation.
            for (const Piece &initial : raw) {
                if (initial.start >= part.start) break;
                output.append(initial);
            }
        }
        output.append(part);
    }
    if (output.isEmpty()) return raw;
    // Leave trailing editing space addressable by the live cell cursor.
    const int last = output.last().start + output.last().length - base;
    if (last < value.size()) {
        const int count = qMin(int(value.size()) - last, width - output.last().width);
        output.last().length += count;
        output.last().width += count;
        for (int i = last + count; i < value.size(); i += width) {
            const int n = qMin(width, int(value.size()) - i);
            output.append({base + i, n, n});
        }
    }
    return output;
}

QList<Piece> wrapCell(const QString &text, int width)
{
    QList<Piece> result;
    const QStringView value(text);
    int lineStart = 0, previousEnd = -1;
    while (lineStart <= value.size()) {
        int end = value.indexOf(u'\n', lineStart);
        if (end < 0) end = value.size();
        int significant = end;
        if (end < value.size()) {
            while (significant > lineStart && value[significant - 1] == u' ') --significant;
        }
        if (significant > lineStart) {
            auto physical = paragraphPieces(value.mid(lineStart, significant - lineStart), lineStart, width);
            int blanks = lineStart;
            if (previousEnd >= 0) {
                // A completely blank indented fragment next to a real newline
                // is indistinguishable from vertical padding in the saved grid.
                // Keep the explicit newline and any indent attached to text.
                while (physical.size() > 1) {
                    const Piece &head = physical.first();
                    const auto fragment = value.mid(head.start, head.length);
                    if (std::any_of(fragment.begin(), fragment.end(), [](QChar c) { return c != u' '; })) break;
                    physical.removeFirst();
                }
                const Piece &a = result.back(), &b = physical.first();
                const Join natural = naturalJoin(value.mid(a.start, a.length), value.mid(b.start, b.length), width);
                const int breakCount = value.mid(previousEnd, lineStart - previousEnd).count(u'\n');
                blanks = blankLinesForBreak(breakCount, natural);
            }
            for (int i = 0; i < blanks; ++i)
                result.append({qMin(lineStart, qMax(0, previousEnd + 1) + i), 0, 0});
            result += physical;
            previousEnd = end;
        }
        if (end == value.size()) break;
        lineStart = end + 1;
    }
    for (int i = qMax(0, previousEnd + 1); i <= int(value.size()); ++i)
        result.append({i, 0, 0});
    return result;
}

bool fitsTable(const Table &table, QString *error)
{
    const int width = table.width();
    qint64 lines = 1;
    for (const auto &row : table.rows) {
        int height = 1;
        for (int c = 0; c < row.size(); ++c) {
            // Most cells occupy a single physical row.
            if (row[c].size() > table.widths[c] / 2 || row[c].contains(u'\n'))
                height = qMax(height, int(wrapCell(row[c], table.widths[c]).size()));
        }
        lines += height + 1;
        if (lines * (width + 1) > maxGridPositions)
            return fail(error, message("The table would be too large to edit. Use fewer rows or a smaller table width."));
    }
    return true;
}

QString rail(const QList<int> &widths, QChar left, QChar between, QChar right, QChar stroke)
{
    QString line(left);
    for (int w : widths) {
        if (line.size() > 1) line += between;
        line += QString(w + 2, stroke);
    }
    return line + right;
}

} // namespace

int displayWidth(QStringView text)
{
    for (QChar c : text) {
        if (c.unicode() >= 0x0300) {
            int sum = 0;
            for (const auto &g : glyphs(text)) sum += g.width;
            return sum;
        }
    }
    return int(text.size());
}

int Table::width() const { return 1 + 3 * int(widths.size()) + contentWidth(widths); }

QString Table::sizeError(int nrows, int columns, int w)
{
    if (nrows < 1 || columns < 1) return message("A table needs at least one row and one column.");
    if (w < qint64(columns) * 4 + 1)
        return message("This table is too narrow for that many columns. Increase the table width or use fewer columns.");
    if (w > maxWidth || nrows > maxRows || (qint64(nrows) * 2 + 1) * (w + 1) > maxGridPositions)
        return message("The table would be too large to edit. Use fewer rows or a smaller table width.");
    return {};
}

std::optional<Table> Table::create(int nrows, int columns, int w, Border style, QString *error)
{
    const QString invalid = sizeError(nrows, columns, w);
    if (!invalid.isEmpty()) { fail(error, invalid); return {}; }
    Table result;
    result.border = style;
    const int available = w - 3 * columns - 1;
    result.widths.fill(available / columns, columns);
    for (int c = 0; c < available % columns; ++c) ++result.widths[c];
    result.rows.fill(QStringList(columns, QString()), nrows);
    return result;
}

bool Table::addRow(int after, QString *error)
{
    if (after < 0 || after >= rows.size()) return fail(error, message("Choose a cell in the table first."));
    const auto invalid = sizeError(rows.size() + 1, widths.size(), width());
    if (!invalid.isEmpty()) return fail(error, invalid);
    Table changed = *this;
    changed.rows.insert(after + 1, QStringList(widths.size(), QString()));
    if (!fitsTable(changed, error)) return false;
    *this = std::move(changed);
    return true;
}

bool Table::deleteRow(int index, QString *error)
{
    if (index < 0 || index >= rows.size()) return fail(error, message("Choose a cell in the table first."));
    if (rows.size() == 1) return fail(error, message("This is the only row. Use Delete Table to remove the table."));
    rows.removeAt(index);
    return true;
}

bool Table::addColumn(int after, QString *error)
{
    if (after < 0 || after >= widths.size()) return fail(error, message("Choose a cell in the table first."));
    const int columns = widths.size() + 1;
    QList<int> minimum = minima(*this);
    minimum.insert(after + 1, 1);
    QList<int> weights = widths;
    weights.insert(after + 1, qMax(1, contentWidth(widths) / int(widths.size())));
    const auto adjusted = distribute(width() - 3 * columns - 1, weights, minimum);
    if (adjusted.isEmpty()) return fail(error, message("This table is too narrow for another column. Increase its width using Table → Change Table Width."));
    Table changed = *this;
    changed.widths = adjusted;
    for (auto &row : changed.rows) row.insert(after + 1, QString());
    if (!fitsTable(changed, error)) return false;
    *this = std::move(changed);
    return true;
}

bool Table::deleteColumn(int column, QString *error)
{
    if (column < 0 || column >= widths.size()) return fail(error, message("Choose a cell in the table first."));
    if (widths.size() == 1) return fail(error, message("This is the only column. Use Delete Table to remove the table."));
    const int previousWidth = width();
    widths.removeAt(column);
    for (auto &row : rows) row.removeAt(column);
    widths = distribute(previousWidth - 3 * widths.size() - 1, widths, minima(*this));
    return true;
}

bool Table::setWidth(int w, QString *error)
{
    const auto invalid = sizeError(rows.size(), widths.size(), w);
    if (!invalid.isEmpty()) return fail(error, invalid);
    const auto adjusted = distribute(w - 3 * widths.size() - 1, widths, minima(*this));
    if (adjusted.isEmpty()) return fail(error, message("This width leaves too little room for a wide character in the table."));
    Table changed = *this;
    changed.widths = adjusted;
    if (!fitsTable(changed, error)) return false;
    *this = std::move(changed);
    return true;
}

bool Table::setColumnWidth(int c, int w, QString *error)
{
    if (c < 0 || c >= widths.size()) return fail(error, message("Choose a cell in the table first."));
    if (w == widths[c]) return true;
    const auto limits = minima(*this);
    if (w < limits[c])
        return fail(error, limits[c] == 1 ? message("A column needs room for at least one character.")
            : message("This column contains a wide character and needs at least two character positions."));
    if (widths.size() == 1) {
        if (w > maxWidth - 4) return fail(error, message("This column width would make the table too wide."));
        return setWidth(w + 4, error);
    }
    QList<int> other = widths, minimum = limits;
    other.removeAt(c);
    minimum.removeAt(c);
    auto adjusted = distribute(contentWidth(widths) - w, other, minimum);
    if (adjusted.isEmpty())
        return fail(error, message("The other columns need more room. Increase the table width or choose a smaller column width."));
    adjusted.insert(c, w);
    Table changed = *this;
    changed.widths = adjusted;
    if (!fitsTable(changed, error)) return false;
    *this = std::move(changed);
    return true;
}

bool Table::setCell(int r, int c, const QString &text, QString *error)
{
    if (r < 0 || r >= rows.size() || c < 0 || c >= widths.size())
        return fail(error, message("Choose a cell in the table first."));
    if (widths[c] < largestGlyph(text))
        return fail(error, message("This character needs two positions. Increase the column width to insert it."));
    if (text.size() > maxGridPositions) return fail(error, message("The cell text is too large for this table."));
    Table changed = *this;
    changed.rows[r][c] = text;
    if (!fitsTable(changed, error)) return false;
    *this = std::move(changed);
    return true;
}

bool Table::fitImportedContents(QString *error)
{
    qint64 total = 1 + 3 * qint64(widths.size());
    for (int w : widths) {
        if (w < 1) return fail(error, message("Each column needs room for at least one character."));
        total += w;
    }
    if (total > maxWidth) return fail(error, message("The imported table is too wide to edit."));
    const auto invalid = sizeError(rows.size(), widths.size(), int(total));
    if (!invalid.isEmpty()) return fail(error, invalid);
    qint64 characters = 0;
    for (const auto &row : rows) {
        if (row.size() != widths.size()) return fail(error, message("The imported rows have different numbers of columns."));
        for (const auto &cell : row) {
            characters += cell.size();
            if (characters > maxGridPositions) return fail(error, message("The imported table contains too much text to edit."));
        }
    }
    // A wide grapheme may require one additional position in a narrow
    // imported column. Validate the entire candidate before accepting it.
    Table fitted = *this;
    const auto required = minima(*this);
    for (int c = 0; c < widths.size(); ++c) fitted.widths[c] = qMax(widths[c], required[c]);
    const auto resized = sizeError(rows.size(), widths.size(), fitted.width());
    if (!resized.isEmpty()) return fail(error, resized);
    if (!fitsTable(fitted, error)) return false;
    widths = std::move(fitted.widths);
    return true;
}

Layout Table::render() const
{
    Layout result;
    if (widths.isEmpty() || rows.isEmpty()) return result;
    const Strokes &s = strokes[int(border)];
    const QString separator = rail(widths, s.middleLeft, s.middleJoin, s.middleRight, s.insideHorizontal);
    auto addRail = [&](const QString &line) { result.lines.append(line); result.mapping.append(Line{}); };
    addRail(rail(widths, s.topLeft, s.topJoin, s.topRight, s.outsideHorizontal));
    for (int r = 0; r < rows.size(); ++r) {
        QList<QList<Piece>> wrapped;
        int height = 1;
        for (int c = 0; c < widths.size(); ++c) {
            wrapped.append(wrapCell(rows[r][c], widths[c]));
            height = qMax(height, int(wrapped.last().size()));
        }
        for (int y = 0; y < height; ++y) {
            QString physical(s.outsideVertical);
            Line map;
            map.row = r;
            for (int c = 0; c < widths.size(); ++c) {
                if (c) physical += s.insideVertical;
                physical += u' ';
                const int begin = physical.size();
                const Piece p = y < wrapped[c].size() ? wrapped[c][y] : Piece{int(rows[r][c].size()), 0, 0};
                physical += QStringView(rows[r][c]).mid(p.start, p.length);
                physical += QString(qMax(0, widths[c] - p.width), u' ');
                map.cells.append({begin, int(physical.size()), p.start, p.length});
                physical += u' ';
            }
            physical += s.outsideVertical;
            result.lines.append(std::move(physical));
            result.mapping.append(std::move(map));
        }
        if (r + 1 < rows.size()) addRail(separator);
    }
    addRail(rail(widths, s.bottomLeft, s.bottomJoin, s.bottomRight, s.outsideHorizontal));
    return result;
}

QString Table::normalText() const
{
    QStringList paragraphs;
    for (const auto &row : rows) {
        QStringList content;
        for (QString cell : row) {
            cell.replace(u'\n', u' ');
            if (!cell.isEmpty()) content.append(cell);
        }
        paragraphs.append(content.join(u' '));
    }
    return paragraphs.join(u'\n');
}

Position Layout::position(int line, int x) const
{
    if (mapping.isEmpty()) return {};
    line = qBound(0, line, int(mapping.size()) - 1);
    // A row separator belongs to the following row. The bottom rail belongs to
    // the last row, allowing menu operations when a raw-source caret is on a rail.
    if (mapping[line].row < 0) line += line + 1 < mapping.size() ? 1 : -1;
    if (line < 0 || line >= mapping.size() || mapping[line].row < 0) return {};
    const auto &m = mapping[line];
    for (int c = 0; c < m.cells.size(); ++c) {
        const auto &span = m.cells[c];
        if (c + 1 < m.cells.size() && x >= (span.end + m.cells[c + 1].begin + 1) / 2) continue;
        return {m.row, c, span.offset + qBound(0, x - span.begin, span.length)};
    }
    return {};
}

Source Layout::source(Position p) const
{
    Source best;
    bool seen = false;
    int distance = std::numeric_limits<int>::max();
    for (int y = 0; y < mapping.size(); ++y) {
        const Line &line = mapping[y];
        if (seen && line.row != p.row) break;
        if (line.row != p.row || p.column < 0 || p.column >= line.cells.size()) continue;
        const Span &s = line.cells[p.column];
        const int offset = qBound(0, p.offset - s.offset, s.length);
        const int d = qAbs(s.offset + offset - p.offset);
        // Prefer the start of the next actual fragment for a soft-wrap boundary,
        // but never move the caret into the trailing filler of a tall neighbor.
        if (d < distance || (d == 0 && s.length > 0 && p.offset == s.offset)) {
            best = {y, s.begin + offset};
            distance = d;
        }
        seen = true;
    }
    return best;
}

bool isOpening(QStringView line)
{
    return !line.isEmpty() && (line.front() == u'┌' || line.front() == u'┏' || line.front() == u'╔');
}

bool isFrameLine(QStringView line)
{
    return !line.isEmpty() && (isOpening(line) || vertical(line.front()) || middle(line.front()) || bottom(line.front()));
}

namespace {

QList<int> railWidths(QStringView line)
{
    if (line.size() < 3 || !junction(line.back())) return {};
    QList<int> result;
    int count = 0;
    for (int x = 1; x < line.size(); ++x) {
        const QChar ch = line[x];
        if (horizontal(ch)) { ++count; continue; }
        if (!junction(ch) || !count) return {};
        result.append(qMax(1, count - 2));
        count = 0;
    }
    return result;
}

Border detectBorder(const QStringList &lines, int first, int last)
{
    // Use all the structural strokes: a single damaged corner or junction
    // must not change the style of the entire table. Cell content never votes.
    int best = -1;
    Border chosen = Border::Fine;
    for (int kind = 0; kind < 4; ++kind) {
        const auto &s = strokes[kind];
        int score = 0;
        for (int y = first; y <= last; ++y) {
            const auto &line = lines[y];
            if (vertical(line.front())) {
                score += (line.front() == s.outsideVertical) + (line.back() == s.outsideVertical);
                continue;
            }
            const bool top = y == first, base = y == last;
            const QChar left = top ? s.topLeft : base ? s.bottomLeft : s.middleLeft;
            const QChar right = top ? s.topRight : base ? s.bottomRight : s.middleRight;
            const QChar connection = top ? s.topJoin : base ? s.bottomJoin : s.middleJoin;
            const QChar stroke = top || base ? s.outsideHorizontal : s.insideHorizontal;
            score += (line.front() == left) + (line.back() == right);
            for (int i = 1; i + 1 < line.size(); ++i)
                score += line[i] == (horizontal(line[i]) ? stroke : connection);
        }
        // Thick and Mixed are identical for one cell; retain the first tied style.
        if (score > best) { best = score; chosen = Border(kind); }
    }
    return chosen;
}

// Read only dividers at the expected character positions. Thus a real box
// character in cell text is ordinary content even if it matches the border.
QList<int> alignedDividers(QStringView line, const QList<int> &widths, bool *repair = nullptr)
{
    if (line.isEmpty() || !vertical(line.front())) return {};
    QList<int> result{0};
    int target = 0, col = 0, x = 0;
    const auto chars = glyphs(line);
    for (int w : widths) {
        target += w + 3;
        while (col < target && x < chars.size()) col += chars[x++].width;
        if (col != target) return {};
        const bool rightEdge = result.size() == widths.size();
        if (x == chars.size()) {
            if (repair && rightEdge && line.endsWith(u' ')) {
                *repair = true;
                result.append(line.size());
                return result; // the final border alone is missing
            }
            return {};
        }
        const int offset = chars[x].start;
        if (!vertical(line[offset])) {
            // An empty or damaged junction flanked by padding at the exact
            // original divider position can be repaired without consuming text.
            if (!repair || rightEdge || offset < 1 || offset + 1 >= line.size()
                || line[offset - 1] != u' ' || line[offset + 1] != u' '
                || (line[offset] != u' ' && !junction(line[offset]))) return {};
            *repair = true;
        }
        result.append(offset);
    }
    return result.last() + 1 == line.size() ? result : QList<int>{};
}

QList<int> literalDividers(QStringView line, int columns)
{
    QList<int> result;
    for (int x = 0; x < line.size(); ++x) {
        if (vertical(line[x])) result.append(x);
        if (result.size() > columns + 1) return {};
    }
    if (result.size() != columns + 1 || result.front() != 0 || result.back() != line.size() - 1) return {};
    for (int c = 1; c < columns; ++c) {
        const int x = result[c];
        if (line[x - 1] != u' ' && line[x + 1] != u' ') return {}; // possibly a literal stroke in the text
    }
    return result;
}

struct Field {
    QString text;
    int begin = 0, end = 0;
};

void decodeRow(Parsed &parsed, const QList<QList<Field>> &source, int firstMap)
{
    QStringList row;
    for (int c = 0; c < parsed.table.widths.size(); ++c) {
        QString text;
        int previous = -1;
        for (int y = 0; y < source.size(); ++y) {
            const Field &field = source[y][c];
            Span &span = parsed.layout.mapping[firstMap + y].cells[c];
            span = {field.begin, field.end, int(text.size()), int(field.text.size())};
            if (field.text.isEmpty()) continue;
            const int blanks = y - previous - 1;
            if (previous < 0) {
                text += QString(blanks, u'\n');
                for (int k = 0; k < blanks; ++k)
                    parsed.layout.mapping[firstMap + k].cells[c].offset = k;
            } else {
                const Join join = naturalJoin(source[previous][c].text, field.text, parsed.table.widths[c]);
                const int start = text.size();
                const QString gap = readGap(blanks, join);
                text += gap;
                for (int k = 0; k < blanks; ++k)
                    parsed.layout.mapping[firstMap + previous + 1 + k].cells[c].offset = start + qMin(k, int(gap.size()));
            }
            span.offset = text.size();
            text += field.text;
            previous = y;
        }
        // In a single-column grid no neighboring cell can have supplied the
        // extra vertical padding. Those last source lines are real cell breaks.
        if (parsed.table.widths.size() == 1) {
            const int lastContent = qMax(0, previous);
            for (int y = lastContent + 1; y < source.size(); ++y) {
                text += u'\n';
                parsed.layout.mapping[firstMap + y].cells[c].offset = text.size();
            }
        }
        row.append(text);
    }
    parsed.table.rows.append(row);
}

int alignedRows(const QStringList &lines, int first, int last, const QList<int> &widths)
{
    int score = 0;
    for (int i = first + 1; i < last; ++i)
        if (vertical(lines[i].front()) && !alignedDividers(lines[i], widths).isEmpty()) ++score;
    return score;
}

} // namespace

std::optional<Parsed> parse(const QStringList &lines, int first)
{
    if (first < 0 || first >= lines.size() || !isOpening(lines[first])) return {};
    int last = first + 1;
    qint64 size = lines[first].size();
    for (; last < lines.size(); ++last) {
        const QString &line = lines[last];
        if (!isFrameLine(line) || isOpening(line) || line.size() < 2) return {};
        size += line.size() + 1;
        if (size > maxGridPositions) return {};
        if (bottom(line.front())) break;
    }
    if (last >= lines.size() || last < first + 2) return {};
    const QList<int> topWidths = railWidths(lines[first]);
    const QList<int> endWidths = railWidths(lines[last]);
    if (topWidths.isEmpty() && endWidths.isEmpty()) return {};
    // Never discard nonborder text in a damaged structural line.
    auto structural = [](QStringView line) {
        return std::all_of(line.begin(), line.end(), [](QChar c) {
            return horizontal(c) || junction(c) || c == u' ';
        });
    };
    if (!structural(lines[first]) || !structural(lines[last])) return {};
    Parsed parsed;
    parsed.table.border = detectBorder(lines, first, last);
    parsed.table.widths = topWidths.isEmpty() ? endWidths : topWidths;
    if (!topWidths.isEmpty() && !endWidths.isEmpty() && topWidths != endWidths) {
        const int top = alignedRows(lines, first, last, topWidths);
        const int end = alignedRows(lines, first, last, endWidths);
        if (top == end && topWidths.size() != endWidths.size()) return {};
        if (end > top) parsed.table.widths = endWidths;
    }
    if (!Table::sizeError(1, parsed.table.widths.size(), parsed.table.width()).isEmpty()) return {};
    const Strokes &s = strokes[int(parsed.table.border)];
    parsed.repaired = lines[first] != rail(parsed.table.widths, s.topLeft, s.topJoin, s.topRight, s.outsideHorizontal)
        || lines[last] != rail(parsed.table.widths, s.bottomLeft, s.bottomJoin, s.bottomRight, s.outsideHorizontal);
    const QString separator = rail(parsed.table.widths, s.middleLeft, s.middleJoin, s.middleRight, s.insideHorizontal);
    parsed.layout.lines = lines.mid(first, last - first + 1);
    parsed.layout.mapping.resize(parsed.layout.lines.size());
    QList<QList<Field>> fields;
    int groupStart = 1;
    for (int i = first + 1; i <= last; ++i) {
        const QString &line = lines[i];
        if (!vertical(line.front())) {
            if (fields.isEmpty() || !structural(line)) return {};
            if (i < last && line != separator) parsed.repaired = true;
            decodeRow(parsed, fields, groupStart);
            fields.clear();
            groupStart = i - first + 1;
            continue;
        }
        QList<int> dividers = alignedDividers(line, parsed.table.widths, &parsed.repaired);
        if (dividers.isEmpty()) {
            // Recover an uneven edge or missing padding only when every literal
            // vertical stroke has one unambiguous role in the grid.
            dividers = literalDividers(line, parsed.table.widths.size());
            if (dividers.isEmpty()) return {};
            parsed.repaired = true;
        }
        if (line.front() != s.outsideVertical || line.back() != s.outsideVertical) parsed.repaired = true;
        QList<Field> cells;
        for (int c = 0; c < parsed.table.widths.size(); ++c) {
            int begin = dividers[c] + 1;
            int end = dividers[c + 1];
            if (c && line[dividers[c]] != s.insideVertical) parsed.repaired = true;
            if (begin < end && line[begin] == u' ') ++begin;
            else parsed.repaired = true;
            if (begin < end && line[end - 1] == u' ') --end;
            else parsed.repaired = true;
            int used = end;
            while (used > begin && line[used - 1] == u' ') --used;
            const QString text = line.mid(begin, used - begin);
            if (largestGlyph(text) > parsed.table.widths[c]) return {};
            cells.append({text, begin, end});
        }
        auto &map = parsed.layout.mapping[i - first];
        map.row = parsed.table.rows.size();
        map.cells.resize(cells.size());
        fields.append(std::move(cells));
    }
    if (!Table::sizeError(parsed.table.rows.size(), parsed.table.widths.size(), parsed.table.width()).isEmpty()) return {};
    if (parsed.repaired && !fitsTable(parsed.table, nullptr)) return {};
    return parsed;
}

} // namespace PrettyTable
