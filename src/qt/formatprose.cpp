#include "documentformats.h"
#include "genericparagraph.h"
#include "prettytext.h"
#include "manuscripteditor.h"
#include "manuscripttext.h"
#include <QFontInfo>
#include "formattables.h"
#include <QTextTable>
#include <QTextDocumentFragment>
#include <QDomDocument>
#include <QXmlStreamWriter>
#include <QTextList>

namespace DocumentFormats {
std::unique_ptr<QTextDocument> formattedDocument(ManuscriptEditor *editor)
{
    auto result = std::make_unique<QTextDocument>();
    auto font = editor->showManuscriptMarkup() ? editor->writingFont() : editor->font();
    font.setFamily(QFontInfo(font).family());
    result->setDefaultFont(font);
    QTextCursor cursor(result.get());
    bool unusedParagraph = true;
    for (auto block = editor->document()->begin(); block.isValid(); block = block.next()) {
        const auto &rec = editor->model().record(block.blockNumber());
        const bool generic = editor->model().isGeneric();
        if (generic && rec.role == ParagraphRole::TitleMarker) continue;
        if (generic && rec.tableLine) {
            if (const auto grid = editor->tableAt(block); grid && grid->firstBlock == block.blockNumber()) {
                insertFormattedTable(cursor, grid->parsed, unusedParagraph);
                block = editor->document()->findBlockByNumber(grid->firstBlock + grid->parsed.layout.lines.size() - 1);
                unusedParagraph = true;
                continue;
            }
        }
        if (!unusedParagraph) cursor.insertBlock();
        unusedParagraph = false;
        QTextBlockFormat paragraph;
        QTextCharFormat style;
        style.setFont(font);
        const int level = generic ? rec.headingLevel : 0;
        const int percent = editor->blankLinePercent(block);
        if (percent >= 0)
            style.setFontPointSize(qMax<qreal>(1, font.pointSizeF() * percent / 100.));
        if (level) {
            const qreal scale = rec.role == ParagraphRole::DocumentTitle
                ? GenericParagraph::mainTitleScale : GenericParagraph::titleScales[level - 1];
            style.setFontPointSize(font.pointSizeF() * scale);
            style.setFontWeight(QFont::Bold);
            paragraph.setHeadingLevel(level);
            paragraph.setProperty(MainTitleProperty, rec.role == ParagraphRole::DocumentTitle);
        }
        cursor.setBlockFormat(paragraph);
        cursor.setBlockCharFormat(style);
        const auto text = ManuscriptText::blockText(block);
        const auto parsed = PrettyText::analyze(text, generic);
        if (parsed.horizontal) {
            paragraph.setProperty(QTextFormat::BlockTrailingHorizontalRulerWidth,
                QVariant::fromValue(QTextLength(QTextLength::PercentageLength, 100)));
            cursor.setBlockFormat(paragraph);
        } else {
            for (int i = 0; i < parsed.words.size();) {
                auto run = style;
                auto recordMask = [&](int pos) {
                    const int source = parsed.source[pos];
                    if (!generic && rec.valid) {
                        if (source >= rec.headerStart && source < rec.headerEnd)
                            return int(PrettyText::Italic);
                        if (source >= rec.titleStart && source < rec.titleEnd)
                            return int(PrettyText::Bold);
                    }
                    return 0;
                };
                const int explicitStyle = parsed.styles[i];
                const int recordStyle = recordMask(i);
                int end = i + 1;
                while (end < parsed.words.size() && parsed.styles[end] == explicitStyle && recordMask(end) == recordStyle)
                    ++end;
                run.setProperty(ExplicitEmphasisProperty, explicitStyle);
                run.setProperty(RecordEmphasisProperty, recordStyle);
                if ((explicitStyle | recordStyle) & PrettyText::Bold)
                    run.setFontWeight(QFont::Bold);
                if ((explicitStyle | recordStyle) & PrettyText::Italic)
                    run.setFontItalic(true);
                cursor.insertText(parsed.words.mid(i, end - i), run);
                i = end;
            }
        }
    }
    return result;
}

QString fromRichText(const QTextDocument &document, bool markdown)
{
    QStringList lines;
    for (const auto &element : documentElements(document)) {
        if (element.table) {
            if (const auto grid = prettyTable(*element.table)) {
                lines.append(grid->render().lines);
            } else {
                // A foreign table can be too wide for Pretty Text. Keep the
                // wording in reading order even when its geometry cannot fit.
                QTextCursor cells = element.table->firstCursorPosition();
                cells.setPosition(element.table->lastPosition(), QTextCursor::KeepAnchor);
                lines.append(cells.selection().toPlainText());
            }
            continue;
        }
        const auto block = element.paragraph;
        QString line;
        QVector<quint8> styles;
        QString words;
        if (const auto *list = block.textList()) {
            const auto kind = list->format().style();
            line = kind == QTextListFormat::ListDisc || kind == QTextListFormat::ListCircle ||
                   kind == QTextListFormat::ListSquare ? QStringLiteral("* ") : list->itemText(block) + u' ';
        }
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto part = it.fragment();
            if (!part.isValid()) continue;
            const auto format = part.charFormat();
            // Qt's Markdown reader gives the heading's structural weight
            // and size adjustment to ordinary runs; explicit strong spans carry
            // their own weight without that size adjustment.
            const bool headingWeight = markdown && block.blockFormat().headingLevel()
                && format.hasProperty(QTextFormat::FontSizeAdjustment);
            const int mask = (format.fontWeight() >= QFont::Bold && !headingWeight ? PrettyText::Bold : 0)
                | (format.fontItalic() ? PrettyText::Italic : 0);
            words += part.text();
            styles.append(QVector<quint8>(part.text().size(), mask));
        }
        const auto format = block.blockFormat();
        if (format.hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) {
            lines << PrettyText::rule();
            continue;
        }
        const int level = format.headingLevel();
        if (level)
            line.prepend(PrettyText::prefix(format.boolProperty(MainTitleProperty) ? -1 : qMin(level, 5)));
        line += PrettyText::marked(words, styles);
        lines << line;
    }
    return lines.join(u'\n');
}
namespace {
void writeHtmlRuns(QXmlStreamWriter &xml, const QTextBlock &block)
{
    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const auto run = it.fragment();
        const int emphasis = run.charFormat().intProperty(ExplicitEmphasisProperty);
        const int recordStyle = run.charFormat().intProperty(RecordEmphasisProperty);
        if (recordStyle) {
            xml.writeStartElement("span");
            xml.writeAttribute("style", recordStyle == PrettyText::Bold ? "font-weight:bold" : "font-style:italic");
        }
        if (emphasis & PrettyText::Bold)
            xml.writeStartElement("strong");
        if (emphasis & PrettyText::Italic)
            xml.writeStartElement("em");
        xml.writeCharacters(run.text());
        if (emphasis & PrettyText::Italic)
            xml.writeEndElement();
        if (emphasis & PrettyText::Bold)
            xml.writeEndElement();
        if (recordStyle)
            xml.writeEndElement();
    }
}

QString htmlText(const QDomElement &element)
{
    QString words;
    QVector<quint8> styles;
    const auto read = [&](const auto& self, QDomNode node, int mask) -> void {
        for (auto n = node.firstChild(); !n.isNull(); n = n.nextSibling()) {
            if (n.isText()) {
                const auto text = n.nodeValue();
                words += text;
                styles.append(QVector<quint8>(text.size(), mask));
            } else {
                const auto name = n.toElement().tagName();
                if (name == "br" && (!n.previousSibling().isNull() || !n.nextSibling().isNull())) {
                    words += u'\n';
                    styles.append(quint8(mask));
                }
                self(self, n,
                    mask
                        | (name == "strong"    ? PrettyText::Bold
                                : name == "em" ? PrettyText::Italic
                                               : 0));
            }
        }
    };
    read(read, element, 0);
    return PrettyText::marked(words, styles);
}

void writeHtmlTable(QXmlStreamWriter &xml, const QTextTable &table)
{
    const auto source = prettyTable(table);
    if (!source) return;
    const auto kind = source->border;
    QString borderName = QStringLiteral("fine");
    if (kind == PrettyTable::Border::Mixed) borderName = QStringLiteral("mixed");
    if (kind == PrettyTable::Border::Double) borderName = QStringLiteral("double");
    if (kind == PrettyTable::Border::Thick) borderName = QStringLiteral("thick");
    xml.writeStartElement("table");
    xml.writeAttribute("data-crumb-border", borderName);
    xml.writeAttribute("style", "border-collapse:collapse;table-layout:fixed;width:100%");
    xml.writeStartElement("colgroup");
    for (const int width : source->widths) {
        xml.writeEmptyElement("col");
        xml.writeAttribute("data-crumb-width", QString::number(width));
        xml.writeAttribute("style", QString("width:%1%").arg(100. * (width + 2) / (source->width() - table.columns() - 1)));
    }
    xml.writeEndElement();
    xml.writeStartElement("tbody");
    for (int r = 0; r < table.rows(); ++r) {
        xml.writeStartElement("tr");
        for (int c = 0; c < table.columns(); ++c) {
            xml.writeStartElement("td");
            const auto cell = table.cellAt(r, c);
            const auto fmt = cell.format().toTableCellFormat();
            xml.writeAttribute("style", QString("vertical-align:top;white-space:pre-wrap;overflow-wrap:anywhere;padding:0.15em 0.4em;"
                "border-color:currentColor;border-style:%1;border-width:%2px %3px %4px %5px")
                .arg(kind == PrettyTable::Border::Double ? "double" : "solid")
                .arg(fmt.topBorder()).arg(fmt.rightBorder()).arg(fmt.bottomBorder()).arg(fmt.leftBorder()));
            const auto last = cell.lastCursorPosition().block();
            for (auto b = cell.firstCursorPosition().block(); b.isValid(); b = b.next()) {
                xml.writeStartElement("p");
                xml.writeAttribute("style", "margin:0");
                writeHtmlRuns(xml, b);
                xml.writeEndElement();
                if (b == last) break;
            }
            xml.writeEndElement();
        }
        xml.writeEndElement();
    }
    xml.writeEndElement();
    xml.writeEndElement();
}

QString readHtmlTable(const QDomElement &table)
{
    const auto rows = table.elementsByTagName("tr");
    QList<QStringList> content;
    int count = 0;
    for (int r = 0; r < rows.size(); ++r) {
        QStringList cells;
        for (auto td = rows.at(r).firstChildElement(); !td.isNull(); td = td.nextSiblingElement()) {
            if (td.tagName() != "td" && td.tagName() != "th") continue;
            QStringList paragraphs;
            for (auto p = td.firstChildElement("p"); !p.isNull(); p = p.nextSiblingElement("p"))
                paragraphs.append(htmlText(p));
            cells.append(paragraphs.isEmpty() ? htmlText(td) : joinCellParagraphs(paragraphs));
        }
        count = qMax(count, int(cells.size()));
        content.append(cells);
    }
    const auto kind = table.attribute("data-crumb-border");
    const auto border = kind == "double" ? PrettyTable::Border::Double : kind == "thick" ? PrettyTable::Border::Thick
        : kind == "mixed" ? PrettyTable::Border::Mixed : PrettyTable::Border::Fine;
    auto model = PrettyTable::Table::create(content.size(), count, qMax(120, count * 4 + 1), border);
    if (!model) return table.text();
    QList<int> widths;
    qint64 total = 1;
    const auto columns = table.firstChildElement("colgroup").elementsByTagName("col");
    for (int c = 0; c < columns.size(); ++c) {
        const int width = columns.at(c).toElement().attribute("data-crumb-width").toInt();
        if (width < 1) break;
        total += qint64(width) + 3;
        widths.append(width);
    }
    if (widths.size() == count && total <= PrettyTable::Table::maxWidth) model->widths = widths;
    for (int r = 0; r < content.size(); ++r)
        for (int c = 0; c < content[r].size(); ++c)
            model->rows[r][c] = content[r][c];
    return model->fitImportedContents() ? model->render().lines.join(u'\n') : model->normalText();
}
}

QByteArray toHtml(const QTextDocument& document)
{
    QByteArray bytes;
    QXmlStreamWriter xml(&bytes);
    xml.writeDTD("<!DOCTYPE html>");
    xml.writeStartElement("html");
    xml.writeStartElement("head");
    xml.writeEmptyElement("meta");
    xml.writeAttribute("charset", "utf-8");
    xml.writeEmptyElement("meta");
    xml.writeAttribute("name", "generator");
    xml.writeAttribute("content", "Crumb Writer Pretty Text");
    xml.writeEndElement();
    xml.writeStartElement("body");
    QString family = document.defaultFont().family();
    family.replace(u'\\', QStringLiteral("\\\\")).replace(u'\'', QStringLiteral("\\'"));
    xml.writeAttribute(
        "style", QString("font-family:'%1';font-size:%2pt").arg(family).arg(document.defaultFont().pointSizeF()));
    for (const auto &element : documentElements(document)) {
        if (element.table) {
            writeHtmlTable(xml, *element.table);
            continue;
        }
        const auto b = element.paragraph;
        const auto format = b.blockFormat();
        if (format.hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) {
            xml.writeEmptyElement("hr");
            continue;
        }
        const int level = format.headingLevel();
        xml.writeStartElement(level ? "h" + QString::number(level) : QStringLiteral("p"));
        if (format.boolProperty(MainTitleProperty))
            xml.writeAttribute("class", "main-title");
        auto first = b.begin();
        const auto font = first.atEnd() ? b.charFormat().font() : first.fragment().charFormat().font();
        QString style = QStringLiteral("white-space:pre-wrap;margin:0");
        style += QString(";margin-top:%1pt;margin-bottom:%2pt")
                     .arg(format.topMargin() * 0.75)
                     .arg(format.bottomMargin() * 0.75);
        if (font.pointSizeF() > 0)
            style += QString(";font-size:%1pt").arg(font.pointSizeF());
        if (format.lineHeightType() == QTextBlockFormat::FixedHeight)
            style += QString(";line-height:%1pt").arg(format.lineHeight() * 0.75);
        xml.writeAttribute("style", style);
        if (first.atEnd())
            xml.writeEmptyElement("br");
        writeHtmlRuns(xml, b);
        xml.writeEndElement();
    }
    xml.writeEndElement();
    xml.writeEndElement();
    return bytes;
}

std::optional<QString> fromPrettyHtml(const QString& html)
{
    if (!html.contains("Crumb Writer Pretty Text"))
        return {};
    QDomDocument document;
    if (!readFormattedXml(html.toUtf8(), document))
        return {};
    const auto root = document.documentElement();
    const auto markers = root.firstChildElement("head").elementsByTagName("meta");
    bool ours = false;
    for (int i = 0; i < markers.size(); ++i) {
        const auto meta = markers.at(i).toElement();
        ours |= meta.attribute("name") == "generator" && meta.attribute("content") == "Crumb Writer Pretty Text";
    }
    if (!ours)
        return {};
    QStringList lines;
    const auto body = root.firstChildElement("body");
    for (auto p = body.firstChildElement(); !p.isNull(); p = p.nextSiblingElement()) {
        const auto tag = p.tagName();
        if (tag == "table") {
            lines << readHtmlTable(p);
            continue;
        }
        if (tag == "hr") {
            lines.append(PrettyText::rule());
            continue;
        }
        int heading = tag.startsWith(u'h') ? tag.mid(1).toInt() : 0;
        if (heading == 1 && p.attribute("class") == "main-title")
            heading = -1;
        lines << PrettyText::prefix(heading) + htmlText(p);
    }
    return lines.join(u'\n');
}
}
