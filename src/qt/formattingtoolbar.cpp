#include "mainwindow.h"
#include "manuscripteditor.h"
#include "manuscriptoptions.h"
#include "manuscriptsession.h"
#include "preferences.h"

#include <QAction>
#include "prettytext.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFontComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QToolBar>

void MainWindow::buildFormattingTools(QToolBar *bar)
{
    auto group = [bar](int rightMargin, QAction **groupAction = nullptr) {
        auto *widget = new QWidget(bar);
        auto *layout = new QHBoxLayout(widget);
        layout->setContentsMargins(6, 0, rightMargin, 0);
        layout->setSpacing(6);
        auto *action = bar->addWidget(widget);
        if (groupAction) *groupAction = action;
        return layout;
    };
    auto *fonts = group(6, &writingFontControls_);
    auto *label = new QLabel(tr("Font"));
    fonts->addWidget(label);
    fontFamily_ = new QFontComboBox;
    fontFamily_->setObjectName("writingFont");
    fontFamily_->setAccessibleName(tr("Font"));
    fontFamily_->setMaximumWidth(170);
    label->setBuddy(fontFamily_);
    fonts->addWidget(fontFamily_);
    fontSize_ = new QSpinBox;
    fontSize_->setObjectName("writingFontSize");
    fontSize_->setAccessibleName(tr("Font size"));
    fontSize_->setRange(6, 96);
    fonts->addWidget(fontSize_);
    auto* bold = group(6);
    boldCheck_ = new QCheckBox("B");
    boldCheck_->setAccessibleName(tr("Bold"));
    boldCheck_->setObjectName("explicitBold");
    auto boldFont = boldCheck_->font();
    boldFont.setBold(true);
    boldCheck_->setFont(boldFont);
    bold->addWidget(boldCheck_);
    connect(boldCheck_, &QCheckBox::clicked, this, [this] {
        editor()->toggleEmphasis(PrettyText::Bold);
        syncFormattingTools();
        editor()->setFocus();
    });
    auto* styles = group(6);
    auto *styleLabel = new QLabel(tr("Style"));
    styles->addWidget(styleLabel);
    lineStyle_ = new QComboBox;
    lineStyle_->setObjectName("lineStyle");
    lineStyle_->setAccessibleName(tr("Style"));
    styleLabel->setBuddy(lineStyle_);
    styles->addWidget(lineStyle_);
    ruleCheck_ = new QCheckBox(tr("Horizontal line"));
    ruleCheck_->setObjectName("horizontalRule");
    group(0)->addWidget(ruleCheck_);
    connect(ruleCheck_, &QCheckBox::clicked, this, [this](bool on) {
        editor()->changeRule(on);
        syncFormattingTools();
        editor()->setFocus();
    });
    auto changeFont = [this] {
        QFont font = fontFamily_->currentFont();
        font.setPointSize(fontSize_->value());
        prefs_.setWritingFont(font);
    };
    connect(fontFamily_, &QFontComboBox::currentFontChanged, this, changeFont);
    connect(fontSize_, &QSpinBox::valueChanged, this, changeFont);
    connect(lineStyle_, &QComboBox::activated, this, [this](int index) {
        applyLineStyle(lineStyle_->itemData(index).toInt());
    });
}

void MainWindow::syncFormattingTools()
{
    if (!active_ || styleActions_.isEmpty()) return;
    const auto font = prefs_.manuscriptFont();
    const QSignalBlocker familyGuard(fontFamily_), sizeGuard(fontSize_), styleGuard(lineStyle_);
    if (fontFamily_->currentFont().family() != font.family()) fontFamily_->setCurrentFont(font);
    fontSize_->setValue(font.pointSize());
    const auto &model = editor()->model();
    int line = editor()->textCursor().blockNumber();
    const bool raw = editor()->showManuscriptMarkup();
    const bool generic = model.isGeneric() && !raw;
    writingFontControls_->setVisible(!raw);
    const QSignalBlocker bg(boldCheck_), rg(ruleCheck_);
    const bool emphasize = !raw && !editor()->literalGuillemets() &&
        (editor()->textCursor().hasSelection() || !editor()->onRule());
    boldCheck_->setEnabled(emphasize);
    boldCheck_->setCheckState(emphasize ? editor()->emphasisState(PrettyText::Bold) : Qt::Unchecked);
    if (boldAction_)
        boldAction_->setEnabled(emphasize);
    if (italicAction_)
        italicAction_->setEnabled(emphasize);
    ruleCheck_->setEnabled(generic);
    ruleCheck_->setChecked(generic && editor()->onRule());
    if (insertRule_)
        insertRule_->setEnabled(generic);
    if (deleteRule_)
        deleteRule_->setEnabled(generic && editor()->onRule());
    if (continueAction_)
        continueAction_->setEnabled(generic);
    recalculateBranch_->setEnabled(generic && editor()->smartListsEnabled());
    recalculateDocument_->setEnabled(generic && editor()->smartListsEnabled());
    if (addCharacter_) {
        const auto c = editor()->textCursor();
        addCharacter_->setEnabled(c.hasSelection()
            && c.document()->findBlock(c.selectionStart()) == c.document()->findBlock(c.selectionEnd())
            && !editor()->selectionText().trimmed().isEmpty());
    }
    if (lineStyle_->count() != 7) {
        lineStyle_->clear();
        for (int style = -1; style <= 5; ++style)
            lineStyle_->addItem(styleActions_[style + 1]->text().section(u'\t', 0, 0), style);
    }
    for (auto* action : styleActions_)
        action->setEnabled(generic && !editor()->onRule());
    lineStyle_->setEnabled(generic && !editor()->onRule());
    const int style
        = editor()->pendingHeading() ? editor()->pendingHeading() : PrettyText::heading(model.record(line).text);
    lineStyle_->setCurrentIndex(lineStyle_->findData(style));
}

void MainWindow::applyLineStyle(int style)
{
    active_->options_->setLineStyle(style);
    syncFormattingTools();
    editor()->setFocus();
}
