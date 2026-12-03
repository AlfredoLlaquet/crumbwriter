#include "formattables.h"
#include "documentformats.h"
#include "prettytext.h"

#include <QTextDocumentFragment>
#include <QTextTable>

namespace DocumentFormats {
namespace {
void markSpacer(QTextCursor cursor)
{
    QTextBlockFormat spacer;
    spacer.setProperty(TableSpacerProperty, true);
    spacer.setLineHeight(1, QTextBlockFormat::FixedHeight);
    cursor.setBlockFormat(spacer);
}

void fillCell(QTextTableCell cell, const QString &text)
{
    auto cursor = cell.firstCursorPosition();
    const auto line = PrettyText::analyze(text, false);
    for (int start = 0; start < line.words.size();) {
        if (line.words[start] == u'\n') {
            cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
            ++start;
            continue;
        }
        const auto mask = line.styles[start];
        int end = start + 1;
        while (end < line.words.size() && line.words[end] != u'\n' && line.styles[end] == mask) ++end;
        QTextCharFormat format;
        format.setProperty(ExplicitEmphasisProperty, mask);
        if (mask & PrettyText::Bold) format.setFontWeight(QFont::Bold);
        if (mask & PrettyText::Italic) format.setFontItalic(true);
        cursor.insertText(line.words.mid(start, end - start), format);
        start = end;
    }
}

QString richCellText(const QTextTableCell &cell)
{
    QStringList lines;
    for (auto block = cell.firstCursorPosition().block(); block.isValid(); block = block.next()) {
        QString words;
        QVector<quint8> styles;
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto run = it.fragment();
            const auto format = run.charFormat();
            const int mask = (format.fontWeight() >= QFont::Bold ? PrettyText::Bold : 0)
                | (format.fontItalic() ? PrettyText::Italic : 0);
            words += run.text();
            styles.append(QVector<quint8>(run.length(), mask));
        }
        lines << PrettyText::marked(words, styles);
        if (block == cell.lastCursorPosition().block()) break;
    }
    return joinCellParagraphs(lines).replace(QChar::LineSeparator, u'\n');
}
}

QString joinCellParagraphs(const QStringList &paragraphs)
{
    QString words;
    QVector<quint8> styles;
    for (int i = 0; i < paragraphs.size(); ++i) {
        const auto part = PrettyText::analyze(paragraphs[i], false);
        if (i) {
            // A word processor ends its formatting runs at a paragraph break.
            // Retain common emphasis across the break when rebuilding the cell.
            const auto across = !styles.isEmpty() && !part.styles.isEmpty() ? styles.last() & part.styles.first() : 0;
            words += u'\n';
            styles.append(quint8(across));
        }
        words += part.words;
        styles.append(part.styles);
    }
    return PrettyText::marked(words, styles);
}

QList<ExportElement> documentElements(const QTextDocument &document)
{
    QList<ExportElement> elements;
    for (auto it = document.rootFrame()->begin(); !it.atEnd(); ++it) {
        if (auto *frame = it.currentFrame()) {
            if (auto *table = qobject_cast<QTextTable *>(frame)) elements.append(ExportElement{{}, table});
        } else {
            auto block = it.currentBlock();
            if (block.isValid() && !block.blockFormat().boolProperty(TableSpacerProperty))
                elements.append(ExportElement{block, nullptr});
        }
    }
    return elements;
}

void insertFormattedTable(QTextCursor &cursor, const PrettyTable::Parsed &parsed, bool unusedParagraph)
{
    const auto &source = parsed.table;
    QTextTableFormat format;
    format.setProperty(TableSourceProperty, parsed.layout.lines);
    format.setWidth(QTextLength(QTextLength::PercentageLength, 100));
    format.setCellSpacing(0);
    format.setCellPadding(3);
    format.setBorderCollapse(true);
    format.setBorder(0);
    QList<QTextLength> columns;
    const int usable = source.width() - source.widths.size() - 1;
    for (const int width : source.widths)
        columns.append(QTextLength(QTextLength::PercentageLength, (width + 2) * 100. / usable));
    format.setColumnWidthConstraints(columns);
    if (unusedParagraph) markSpacer(cursor);
    auto *table = cursor.insertTable(source.rows.size(), source.widths.size(), format);
    for (int row = 0; row < table->rows(); ++row) {
        for (int col = 0; col < table->columns(); ++col) {
            auto cell = table->cellAt(row, col);
            auto borders = cell.format().toTableCellFormat();
            const bool heavy = source.border == PrettyTable::Border::Thick || source.border == PrettyTable::Border::Double;
            const bool mixed = source.border == PrettyTable::Border::Mixed;
            borders.setBorderStyle(source.border == PrettyTable::Border::Double
                ? QTextFrameFormat::BorderStyle_Double : QTextFrameFormat::BorderStyle_Solid);
            borders.setBorderBrush(Qt::black);
            borders.setTopBorder(heavy || (mixed && !row) ? 3 : 1);
            borders.setBottomBorder(heavy || (mixed && row + 1 == table->rows()) ? 3 : 1);
            borders.setLeftBorder(heavy || (mixed && !col) ? 3 : 1);
            borders.setRightBorder(heavy || (mixed && col + 1 == table->columns()) ? 3 : 1);
            cell.setFormat(borders);
            fillCell(cell, source.rows[row][col]);
        }
    }
    cursor.setPosition(table->lastPosition() + 1);
    markSpacer(cursor);
}

std::optional<PrettyTable::Table> prettyTable(const QTextTable &table)
{
    const auto original = PrettyTable::parse(table.format().property(TableSourceProperty).toStringList());
    auto value = original && original->table.widths.size() == table.columns() && original->table.rows.size() == table.rows()
        ? std::optional<PrettyTable::Table>(original->table)
        : PrettyTable::Table::create(table.rows(), table.columns(), qMax(120, 4 * table.columns() + 1), PrettyTable::Border::Fine);
    if (!value) return {};
    for (int row = 0; row < table.rows(); ++row)
        for (int col = 0; col < table.columns(); ++col)
            value->rows[row][col] = richCellText(table.cellAt(row, col));
    return value->fitImportedContents() ? value : std::nullopt;
}

QString tableMarkdown(const QTextDocument &document)
{
    if (document.rootFrame()->childFrames().isEmpty()) return document.toMarkdown();
    QStringList parts;
    QTextBlock first, last;
    auto flush = [&] {
        if (!first.isValid()) return;
        QTextCursor prose(first);
        prose.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
        QTextDocument chunk;
        QTextCursor(&chunk).insertFragment(QTextDocumentFragment(prose));
        QString md = chunk.toMarkdown();
        // Qt terminates a Markdown paragraph with two newlines. We supply the
        // blank separator between block elements once, including adjacent tables.
        if (md.endsWith("\n\n")) md.chop(2);
        parts.append(md);
        first = {};
    };
    for (const auto &element : documentElements(document)) {
        if (element.table) {
            flush();
            const auto lines = element.table->format().property(TableSourceProperty).toStringList();
            parts.append(QStringLiteral("```text\n") + lines.join(u'\n') + QStringLiteral("\n```"));
        } else {
            if (!first.isValid()) first = element.paragraph;
            last = element.paragraph;
        }
    }
    flush();
    return parts.join(QStringLiteral("\n\n")) + u'\n';
}

QString fromMarkdown(const QString &text)
{
    // CommonMark fenced blocks keep the grid's explicit spaces, borders and
    // individual lines, including a one-column table or an empty cell.
    const auto lines = text.split(u'\n');
    QStringList result, prose;
    auto flush = [&](bool boundary) {
        if (prose.isEmpty()) return;
        QTextDocument chunk;
        const QString content = prose.join(u'\n');
        if (!boundary || !content.trimmed().isEmpty()) {
            chunk.setMarkdown(content);
            result.append(fromRichText(chunk, true));
        }
        prose.clear();
    };
    for (int i = 0; i < lines.size(); ++i) {
        if ((lines[i] == u"```text" || lines[i] == u"```") && i + 1 < lines.size() && PrettyTable::isOpening(lines[i + 1])) {
            const auto grid = PrettyTable::parse(lines, i + 1);
            const int end = grid ? i + 1 + grid->layout.lines.size() : i;
            if (grid && end < lines.size() && lines[end] == u"```") {
                flush(true);
                result.append(grid->table.render().lines.join(u'\n'));
                i = end;
                continue;
            }
        }
        prose.append(lines[i]);
    }
    flush(!result.isEmpty());
    return result.join(u'\n');
}
}
