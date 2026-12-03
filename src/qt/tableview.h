#pragma once

#include "prettytable.h"
#include "prettytext.h"
#include <QTextLayout>

class QPainter;

namespace TableView {
class Formatter {
public:
    QList<QTextLayout::FormatRange> formats(const PrettyTable::Parsed& table, int line, const QFont& font,
                                            qreal available, QPaintDevice* device);
private:
    QStringList row_;
    QList<PrettyText::Line> styles_;
};
void drawBorders(QPainter& painter, const PrettyTable::Parsed& table, int line, const QRectF& bounds,
                 qreal left, qreal available, const QFont& font);
}
