#ifndef CRUMBWRITER_MANUSCRIPTEDITOR_H
#define CRUMBWRITER_MANUSCRIPTEDITOR_H

#include "crumbmodel.h"
#include "genericlist.h"
#include "tableview.h"
#include <QTimer>
#include "writingspacing.h"
#include <QMap>
#include <QtGui/QTextBlock>
#include <QtGui/QTextDocument>
#include <QtWidgets/QPlainTextEdit>
#include <functional>
#include <memory>

class CommittedPunctuation;
class CrumbHighlighter;
class QMenu;
class ViSelection;

// All document positions are UTF-16 offsets. A virtual row is never a block in
// the document and never appears in a clipboard, save, search or word count.
class ManuscriptEditor final : public QPlainTextEdit {
public:
    static constexpr int ruleSelectionPadding = 4;
    explicit ManuscriptEditor(QWidget *parent = nullptr);
    ~ManuscriptEditor() override;

    CrumbModel &model() const { return *model_; }
    QString manuscriptText() const;
    bool isLoadingText() const { return loadingText_; }
    QColor paperAtCaret() const;
    void loadText(const QString &text, QVector<int>* oldDividers = nullptr);
    void openAtEnd();
    void setShowManuscriptMarkup(bool show);
    std::function<void()> onMarkupVisibilityChanged;
    bool showManuscriptMarkup() const { return showManuscriptMarkup_; }
    void setPaperPalette(const QPalette &palette);
    void setPaperActive(bool active);
    void setSmartPunctuation(bool enabled);
    void toggleGuillemets();
    void toggleEmphasis(int bit);
    struct EmphasisState {
        int present = 0, absent = 0;
        Qt::CheckState checkState(int bit) const
        {
            if (!(present & bit)) return Qt::Unchecked;
            return (absent & bit) ? Qt::PartiallyChecked : Qt::Checked;
        }
    };
    EmphasisState emphasisState(int bits) const;
    void applyHeading(int style);
    void changeRule(bool insert);
    bool onRule() const;
    struct LocatedTable { int firstBlock; PrettyTable::Parsed parsed; };
    std::optional<LocatedTable> tableAt(const QTextBlock& block) const;
    bool isTableBlock(const QTextBlock& block) const;
    bool tableAtCaret() const;
    void replaceTableSource(int start, int end, const QString& source, int caretOffset);
    void writeTable(int start, int end, const PrettyTable::Table& table, PrettyTable::Position caret,
                    const QString& before = {}, const QString& after = {}, PrettyTable::Position anchor = {});
    QRect cursorRect(const QTextCursor& cursor) const;
    QRect cursorRect() const { return cursorRect(textCursor()); }
    QTextCursor cursorForPosition(const QPoint& point) const;
    void setTextCursor(const QTextCursor& cursor);
    void ensureCursorVisible();
    void setViewFonts(const QFont& writing, const QFont& raw);
    QFont writingFont() const
    {
        return writingFont_;
    }
    void setWritingSpacing(const WritingSpacing& spacing);
    const WritingSpacing& writingSpacing() const { return spacing_; }
    void setTitleSpacing(const TitleSpacing& titles)
    {
        auto updated = spacing_;
        updated.titles = titles;
        setWritingSpacing(updated);
    }
    int blankLinePercent(const QTextBlock& block) const;
    int displayBlankLinePercent(const QTextBlock& block) const;
    int titleSpacingSide(const QTextBlock& block) const;
    const TitleSpacing& titleSpacing() const
    {
        return spacing_.titles;
    }
    void setSmartLists(bool body, bool headings);
    bool smartListsEnabled() const { return smartLists_; }
    bool hasListProposal() const { return proposalBlock_.isValid(); }
    void recalculateLists(bool wholeDocument);
    QString selectionText(const QTextCursor &cursor) const;
    QString selectionText() const { return selectionText(textCursor()); }
    QString suggestion() const
    {
        return proposal_;
    }

    void setCopyDeletedText(bool enabled);
    bool copiesDeletedText() const { return copyDeleted_; }
    void copyRemovedText(const QString &text);
    std::function<void()> onTypedText;
    std::function<void(const QString&)> onPasteRefused;
    void finishTyping();
    void prepareSearch();
    void clearEditorSelection();
    void startViSelection();
    bool viSelectionActive() const;
    std::function<void(const QString &)> onViPrompt;
    std::function<void()> onViAccepted;

    void jumpTo(int position, bool center = true);
    void selectRange(int anchor, int position, bool center = true);
    void selectMatch(int start, int end);
    void setSearchHighlights(const QList<QTextEdit::ExtraSelection> &ranges);
    void setSpellingHighlights(const QList<QTextEdit::ExtraSelection> &ranges);
    void setSynonymHighlights(const QList<QTextEdit::ExtraSelection> &ranges);
    std::function<void(QMenu *, int)> spellingMenu;
    void centerCurrentLine();
    void topCurrentCrumb();
    void appendCrumb(const QString &genre = {});
    void continueList();
    void copyCrumb();
    void copyHeader();
    void deleteCrumb();
    void deleteWord();
    void insertLiteral(const QString &text);

    int virtualRows() const { return rows_; }
    int characterUnderPointer(const QPoint &point) const;
    void clearVirtual();
    std::function<void()> onVirtualChanged;

    static QString normalizeInsertion(QString text, bool keepFinalSpace = false);
    int replaceRangeLiteral(int start, int end, const QString &text, bool copyRemoval = true);
    void undo();
    void redo();
    void cut();
    QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;

protected:
    bool event(QEvent *event) override;
    void changeEvent(QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void inputMethodEvent(QInputMethodEvent *event) override;
    void insertFromMimeData(const QMimeData *source) override;
    QMimeData *createMimeDataFromSelection() const override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    friend class ViSelection;
    friend class CrumbLayout;
    struct ScreenPart {
        std::shared_ptr<TableView::Row> row;
        int first = 0, end = 0, steps = 0;
        qreal offset = 0, height = 0;
        bool rail = false;
    };
    ScreenPart screenPart(const QTextBlock& block) const;
    qreal screenRowTop(const QTextBlock& block, const ScreenPart& part) const;
    std::optional<QTextCursor> tableCursorAt(QPoint point, bool onCharacter = false, bool* trailing = nullptr) const;
    void paintTables(QPainter& painter, const QRect& clip, QRegion& prose);
    void updateTableCaret();
    void queueTableScrollUpdate() const;
    mutable bool tableScrollQueued_ = false;
    mutable int tableMinimumWidth_ = 0;
    bool tableTrailing_ = false;
    void clearTableDraft();
    void setTablePreedit(QInputMethodEvent* event);
    QRectF tableBlockBounds(const QTextBlock& block, const ScreenPart& part) const;
    mutable QHash<int, std::shared_ptr<TableView::Row>> screenRows_;
    QTextCursor freshCell_;
    TableView::Draft tableDraft_;
    int draftRowStart_ = -1;
    qreal tableGoalX_ = -1;
    bool draggingAcrossTable_ = false, tableCaretOn_ = true;
    QTimer tableBlink_;
    enum class Alignment { Visible, Center, Top };
    enum class Input { Typed, Paste, Erase, WholeWord, Replacement };
    enum class EditRun { None, Typing, Backspace, Delete };
    struct TableState { int firstBlock; PrettyTable::Table table; };
    class EditViewUndoItem final : public QAbstractUndoItem {
    public:
        explicit EditViewUndoItem(ManuscriptEditor &editor);
        void undo() override { editor_.replayedView_ = this; }
        void redo() override { editor_.replayedView_ = this; }
        void restore(bool forward) const;
        void saveSelection(const QTextCursor &cursor);
        int appendedLine = -1;
        std::optional<TableState> oldTable, newTable;
    private:
        ManuscriptEditor &editor_;
        int anchor_, position_, topBlock_, topRow_, inset_, virtualRows_, virtualTop_;
        int redoAnchor_ = 0, redoPosition_ = 0;
        Alignment alignment_;
        QSize size_;
    };
    QString removedSelection(const QTextCursor &cursor) const;
    int clampPosition(int value) const;
    QTextCursor at(int position) const;
    QTextCursor writingEnd() const;
    QTextCursor visibleEnd() const;
    void syncMarkerVisibility(int first, int last);
    void settleVisibleCursor();
    QTextBlock crumbEdgeBlock() const;
    void navigate(bool backward, bool fields, bool extend = false);
    void moveTo(int position, bool extend);
    bool moveByControlKey(int key, bool extend);
    void copyField(bool header);
    void onCursorMoved();
    bool insidePendingSpaces(int position) const;
    void settleSpacesAt(const QTextCursor& cursor, bool moved);
    void trimPending(bool joinPrevious = true);
    void replayEdit(bool forward);
    void trackSeparator(const QTextCursor &cursor);
    void typeText(const QString &text, int replaceStart = 0, int replaceLength = 0);
    QString paragraphBreak() const;
    bool typeListItem(QTextCursor &cursor, const QString &text);
    void insertListPrefix(QTextCursor &cursor, const QString &prefix);
    void commitRawText(const QString& text, int replaceStart = 0, int replaceLength = 0);
    void showPreedit(QInputMethodEvent *event);
    void removeByKey(bool backward, bool byWord);
    void beginInputBlock(QTextCursor &cursor, EditRun run);
    void eraseSelection(QTextCursor cursor, EditRun run = EditRun::None, bool wholeWord = false);
    void insertSelection(const QString &text, Input kind, QString *pasteReason = nullptr);
    bool allowsWritingInput(const QTextCursor& selection, const QString& text, bool freshLine = false, QString *pasteReason = nullptr) const;
    bool editTableSelection(const QTextCursor& cursor, const QString& text, Input kind, QString* pasteReason = nullptr,
                            bool explicitList = false, bool copyRemoval = true);
    bool moveTableCaret(int key, Qt::KeyboardModifiers modifiers);
    bool eraseTableCharacter(bool backward, bool word);
    QString tableSelectionText(const QTextCursor& cursor, bool* inside) const;
    bool pasteTable(const QString& text);
    bool toggleTableEmphasis(int bit);
    std::optional<EmphasisState> tableEmphasisState(int bits) const;
    void repairTables(bool opening);
    void replaceTableRange(int start, int end, const QString& source, int caretOffset, int anchorOffset,
                           const TableState* newTable = nullptr);
    bool replaceAt(QTextCursor &cursor, const QString &text, Input kind);
    int emphasisStart(const QTextBlock& block) const;
    bool insertWithEmphasis(QTextCursor& cursor, const QString& text);
    bool moveVisibleCharacter(QTextCursor& cursor, bool backward, bool word, QTextCursor::MoveMode mode) const;
    void recordEditForHash(QTextCursor &cursor, const QString &text);
    void applyPaper();
    void refreshBand();
    void setVirtualRows(int rows);
    bool onLastVisualRow() const;
    int rowPitch() const;
    void align(Alignment mode);
    void finishOpeningViewport();
    void clearAlignment();
    void setTopInset(int value);
    QRect virtualCaretRect() const;
    void paintCrumbBackground(QPainter &painter);
    QFont paragraphFont(const QTextBlock& block) const;
    QRect proposalCaretRect() const;

    std::unique_ptr<CrumbModel> model_;
    mutable QMap<int, LocatedTable> tableCache_;
    PrettyTable::Position tableProposalAt_, declinedTableAt_;
    std::unique_ptr<CommittedPunctuation> tablePunctuation_;
    void refreshTableWidths();
    std::unique_ptr<CommittedPunctuation> punctuation_;
    std::unique_ptr<ViSelection> vi_;
    EditRun editRun_ = EditRun::None;
    CrumbHighlighter *highlighter_ = nullptr;
    QList<QTextEdit::ExtraSelection> searchHighlights_, spellingHighlights_;
    QList<QTextEdit::ExtraSelection> synonymHighlights_;
    EditViewUndoItem *replayedView_ = nullptr;
    QPalette paper_;
    bool activePaper_ = true;
    bool loadingText_ = false;
    bool smart_ = true;
    bool smartLists_ = true, numberHeadings_ = true;
    int typingMask_ = -1;
    QTextBlock freshParagraph_;
    QTextBlock proposalBlock_;
    bool proposalInsertedBlock_ = false;
    QString proposal_;
    GenericList::Membership priorList_, suspendedLists_;
    void rememberListContext();
    QFont writingFont_, rawFont_;
    QTextCursor rawCaret_;
    int projectedAnchor_ = -1, projectedCaret_ = -1;
    int projectionRevision_ = -1;
    void refreshExtraSelections();
    WritingSpacing spacing_;
    void clearProposal();
    void setProposal(const QTextBlock& block, const QString& value);
    void surroundNewTitle(QTextBlock block);

    bool showManuscriptMarkup_ = false;
    bool copyDeleted_ = false;
    bool editing_ = false;
    bool aligning_ = false;
    bool replaying_ = false;
    int activeLine_ = -1;
    QTextCursor pendingSpace_;
    QList<QTextCursor> deferredSpaces_;
    QTextBlock declinedListParagraph_;
    int rows_ = 0;
    int virtualTop_ = 0;
    int topInset_ = 0;
    QSize outerSize_;
    bool tableWidthRefreshQueued_ = false;
    bool alignQueued_ = false;
    Alignment alignment_ = Alignment::Visible;
};
#endif
