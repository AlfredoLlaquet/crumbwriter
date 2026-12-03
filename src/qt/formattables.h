#pragma once

#include "prettytable.h"
#include <QTextBlock>
#include <QTextFormat>

class QTextCursor;
class QTextDocument;
class QTextTable;

namespace DocumentFormats {
constexpr int TableSourceProperty = QTextFormat::UserProperty + 11;
constexpr int TableSpacerProperty = QTextFormat::UserProperty + 12;

struct ExportElement {
    QTextBlock paragraph;
    const QTextTable *table = nullptr;
};

QList<ExportElement> documentElements(const QTextDocument &document);
std::optional<PrettyTable::Table> prettyTable(const QTextTable &table);
void insertFormattedTable(QTextCursor &cursor, const PrettyTable::Parsed &table, bool unusedParagraph);
QString joinCellParagraphs(const QStringList &paragraphs);
QString tableMarkdown(const QTextDocument &document);
QString fromMarkdown(const QString &text);
}
