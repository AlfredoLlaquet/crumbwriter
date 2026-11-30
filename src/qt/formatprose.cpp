#include "documentformats.h"
#include "genericparagraph.h"
#include "prettytext.h"
#include "manuscripteditor.h"
#include "manuscripttext.h"
#include <QFontInfo>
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
    bool first = true;
    for (auto block = editor->document()->begin(); block.isValid(); block = block.next()) {
        const auto &rec = editor->model().record(block.blockNumber());
        const bool generic = editor->model().isGeneric();
        if (generic && rec.role == ParagraphRole::TitleMarker) continue;
        if (!first) cursor.insertBlock();
        first = false;
        QTextBlockFormat paragraph;
        QTextCharFormat style;
        style.setFont(font);
        const int level = generic ? rec.headingLevel : 0;
        const int spacer = generic ? editor->titleSpacingSide(block) : -1;
        if (spacer >= 0) {
            const int height = editor->titleSpacing().height[spacer];
            if (block.length() == 1)
                paragraph.setLineHeight(qMax(1.0, height * 96.0 / 72.0), QTextBlockFormat::FixedHeight);
            style.setFontPointSize(qMax(1, height));
        }
        if (level) {
            const qreal scale = rec.role == ParagraphRole::DocumentTitle
                ? GenericParagraph::mainTitleScale : GenericParagraph::titleScales[level - 1];
            style.setFontPointSize(font.pointSizeF() * scale);
            style.setFontWeight(QFont::Bold);
            paragraph.setHeadingLevel(level);
            const auto& sp = editor->titleSpacing();
            if (sp.enabled[TitleSpacing::MarginBefore])
                paragraph.setTopMargin(sp.height[TitleSpacing::MarginBefore] * 96. / 72.);
            if (sp.enabled[TitleSpacing::MarginAfter])
                paragraph.setBottomMargin(sp.height[TitleSpacing::MarginAfter] * 96. / 72.);
            paragraph.setProperty(MainTitleProperty, rec.role == ParagraphRole::DocumentTitle);
        }
        cursor.setBlockFormat(paragraph);
        cursor.setBlockCharFormat(style);
        const auto text = ManuscriptText::blockText(block);
        const auto parsed = PrettyText::analyze(text, generic, editor->literalGuillemets());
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
    for (auto block = document.begin(); block.isValid(); block = block.next()) {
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
    for (auto b = document.begin(); b.isValid(); b = b.next()) {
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
        for (auto it = first; !it.atEnd(); ++it) {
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
        if (tag == "hr") {
            lines.append(PrettyText::rule());
            continue;
        }
        int heading = tag.startsWith(u'h') ? tag.mid(1).toInt() : 0;
        if (heading == 1 && p.attribute("class") == "main-title")
            heading = -1;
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
                    self(self, n,
                        mask
                            | (name == "strong"    ? PrettyText::Bold
                                    : name == "em" ? PrettyText::Italic
                                                   : 0));
                }
            }
        };
        read(read, p, 0);
        lines << PrettyText::prefix(heading) + PrettyText::marked(words, styles);
    }
    return lines.join(u'\n');
}
}
