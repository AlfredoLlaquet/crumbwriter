#pragma once

#include "manuscripttext.h"
#include "prettytable.h"
#include "prettytext.h"

class ManuscriptEditor;

// Search prose and logical cells in reading order. Frame strokes, padding and
// soft wraps have no position in the writing view. Raw view uses exact bytes
// decoded into Qt's UTF-16 document positions.
class WritingSearchText {
public:
    QString reset(ManuscriptEditor *editor);
    int visiblePosition(int source) const;
    int sourcePosition(int visible, bool afterHidden = false) const;
    bool hasHiddenCharacters() const { return prose_.hasHiddenCharacters() || !tables_.isEmpty(); }
    QPair<int, int> visibleBounds(int first, int last) const;
    bool crossesTableBoundary(int start, int end) const;
    int liveSourcePosition(ManuscriptEditor *editor, int visible, bool afterHidden) const;
    QVector<QPair<int, int>> highlights(int start, int end) const;

private:
    int tableIndex(int visible) const;
    struct Cell { int start; PrettyText::Line text; };
    struct Grid {
        int start, end, plainEnd, sourceStart, sourceEnd, columns;
        QList<Cell> cells;
        QList<int> lineStarts;
        PrettyTable::Layout layout;
        int cellAt(int visible) const;
        int position(int visible, bool afterHidden) const;
    };
    ManuscriptText::VisibleText prose_;
    QList<Grid> tables_;
};
