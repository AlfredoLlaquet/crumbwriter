#pragma once

#include <QStringList>
#include <QTextBlock>

class QTextCursor;
class QTextDocument;

namespace GenericList {
QString nextPrefix(const QTextBlock &item, bool explicitRequest = false);
QString prefixBefore(const QTextBlock &item);
int prefixLength(const QTextBlock &item);
int joinedPrefixSize(const QTextBlock &left, const QTextBlock &right);
QString decimalLabel(QStringView text);
QString headingNumber(const QTextBlock &block, int style);
bool cutContinuesList(const QTextCursor &selection, bool headings);
QString placeCut(QString text, const QTextCursor &destination, const QString &proposal, bool headings);
void insertPrefix(QTextCursor &cursor, const QString &prefix);
void resolveTypedPrefix(QTextCursor &cursor);
bool suppliedPrefix(const QString &text, const QString &proposal);
bool selectEmptyGeneratedPrefix(QTextCursor &cursor);

// Blocks just outside the affected range survive the edit. The snapshot
// identifies continuations and intentional starts before a gap is created.
struct Membership {
    QStringList lines;
    QTextBlock before, after, edited;
    int firstEdited = 0;
};
Membership beforeEdit(const QTextCursor &cursor, const QString &replacement, bool enabled, int headingStyle = 0);
Membership wholeDocument(QTextDocument *document);
void recalculate(QTextDocument *document, const Membership &before, bool headings, const QTextBlock &branch = {});
}
