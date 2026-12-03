#pragma once

#include "prettytable.h"
#include "prettytext.h"
#include <QTextLayout>
#include <memory>
#include <vector>

class QPainter;

namespace TableView {

// A row in the writing window. All coordinates and soft breaks in this class
// belong to the screen. The manuscript's character grid supplies cell contents
// and relative column widths, never a list of screen lines.
struct Draft {
    int column = -1, offset = 0, cursor = 0;
    QString text;
    QList<QTextLayout::FormatRange> formats;
};

struct Highlight {
    int column, first, last; // logical cell offsets
    QTextCharFormat format;
};

class Row {
public:
    Row(const PrettyTable::Table& table, int row, qreal width, const QFont& font, QPaintDevice* device,
        int blankPercent, PrettyTable::Position fresh, const Draft& draft);
    qreal height() const { return height_; }
    int steps() const { return steps_; }
    QRectF caret(int column, int offset, bool trailing = false) const;
    PrettyTable::Position hit(QPointF point, bool onCharacter = false, bool* trailing = nullptr) const;
    int move(int column, int offset, int delta, qreal x, bool trailing, bool& newTrailing) const;
    int enter(int column, bool bottom, qreal x, bool& trailing) const;
    int edge(int column, int offset, bool end, bool trailing) const;
    void draw(QPainter& painter, QPointF origin, const QList<Highlight>& highlights) const;
    void drawHorizontal(QPainter& painter, QPointF origin, bool first, bool last) const;
    qreal width() const { return edges_.last(); }
    int number() const { return row_; }

private:
    struct Paragraph {
        int start;
        std::unique_ptr<QTextLayout> layout;
    };
    struct Line {
        QTextLine text;
        int paragraphStart;
        int start() const { return paragraphStart + text.textStart(); }
    };
    struct Cell {
        PrettyText::Line content;
        std::vector<Paragraph> paragraphs;
        QList<Line> lines;
        int draftAt = -1, draftSize = 0, draftCursor = 0;
        int visible(int source, bool composition = false) const;
        int source(int visible) const;
        int lineAt(int visible, bool trailing = false) const;
        int offsetAt(int line, qreal x, bool& trailing) const;
    };
    void stroke(QPainter& painter, QLineF line, bool outer) const;
    int row_;
    PrettyTable::Border border_;
    QList<qreal> edges_;
    std::vector<Cell> cells_;
    qreal height_ = 0;
    int steps_ = 1;
};
}
