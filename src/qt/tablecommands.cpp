#include "mainwindow.h"
#include "manuscripteditor.h"
#include "prettytable.h"

#include <QActionGroup>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QSpinBox>

namespace {
struct NewTable {
    int rows, columns, width;
    PrettyTable::Border border;
};

std::optional<NewTable> chooseTable(QWidget *owner)
{
    using PrettyTable::Border;
    using PrettyTable::Table;
    QDialog dialog(owner);
    dialog.setObjectName("insertTableDialog");
    dialog.setWindowTitle(QObject::tr("Insert Table"));
    QFormLayout form(&dialog);
    auto addNumber = [&](const QString &label, const char *name, int maximum, int value) {
        auto *field = new QSpinBox(&dialog);
        field->setObjectName(name);
        field->setRange(1, maximum);
        field->setValue(value);
        form.addRow(label, field);
        return field;
    };
    auto *rows = addNumber(QObject::tr("&Rows"), "tableRows", Table::maxRows, 2);
    auto *columns = addNumber(QObject::tr("&Columns"), "tableColumns", (Table::maxWidth - 1) / 4, 2);
    auto *borders = new QComboBox(&dialog);
    borders->setObjectName("tableBorders");
    borders->addItem(QObject::tr("Fine"), int(Border::Fine));
    borders->addItem(QObject::tr("Thick"), int(Border::Thick));
    borders->addItem(QObject::tr("Mixed"), int(Border::Mixed));
    borders->addItem(QObject::tr("Double"), int(Border::Double));
    form.addRow(QObject::tr("&Borders"), borders);
    auto *width = addNumber(QObject::tr("Table &width in Pretty Text (characters)"),
                            "tableWidth", Table::maxWidth, 120);
    auto *error = new QLabel(&dialog);
    error->setObjectName("tableSizeMessage");
    error->setWordWrap(true);
    form.addRow(error);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    auto *insert = buttons->button(QDialogButtonBox::Ok);
    insert->setText(QObject::tr("Insert"));
    form.addRow(buttons);
    const auto validate = [&] {
        const QString message = Table::sizeError(rows->value(), columns->value(), width->value());
        error->setText(message);
        error->setVisible(!message.isEmpty());
        insert->setEnabled(message.isEmpty());
    };
    for (auto *field : {rows, columns, width})
        QObject::connect(field, &QSpinBox::valueChanged, &dialog, validate);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    validate();
    if (dialog.exec() != QDialog::Accepted || !insert->isEnabled()) return {};
    return NewTable{rows->value(), columns->value(), width->value(), Border(borders->currentData().toInt())};
}
}

enum class MainWindow::TableCommand {
    Insert, AddRow, DeleteRow, AddColumn, DeleteColumn, Width, ColumnWidth, Convert, Delete
};

void MainWindow::buildTableMenu()
{
    tableMenu_ = menuBar_->addMenu(tr("T&able"));
    tableMenu_->setObjectName("tableMenu");
    tableCommands_ = new QActionGroup(tableMenu_);
    tableCommands_->setExclusive(false);
    auto add = [this](const QString &label, TableCommand command) {
        auto *action = tableMenu_->addAction(label);
        if (command != TableCommand::Insert) tableCommands_->addAction(action);
        connect(action, &QAction::triggered, this, [this, command] { runTableCommand(command); });
    };
    add(tr("Insert Table…"), TableCommand::Insert);
    tableMenu_->addSeparator();
    add(tr("Add Row"), TableCommand::AddRow);
    add(tr("Delete Row"), TableCommand::DeleteRow);
    add(tr("Add Column"), TableCommand::AddColumn);
    add(tr("Delete Column"), TableCommand::DeleteColumn);
    tableMenu_->addSeparator();
    add(tr("Change Table Width…"), TableCommand::Width);
    add(tr("Change Column Width…"), TableCommand::ColumnWidth);
    tableMenu_->addSeparator();
    add(tr("Convert Table to Normal Text"), TableCommand::Convert);
    add(tr("Delete Table"), TableCommand::Delete);
    connect(tableMenu_, &QMenu::aboutToShow, this, [this] {
        if (auto *target = editor())
            updateTableMenu(target->model().isGeneric(), target->tableAtCaret());
    });
}

void MainWindow::updateTableMenu(bool generic, bool insideTable)
{
    const bool writable = generic && !editor()->isReadOnly();
    tableMenu_->setEnabled(writable);
    tableCommands_->setEnabled(writable && insideTable);
}

void MainWindow::runTableCommand(TableCommand command)
{
    using PrettyTable::Position;
    using PrettyTable::Table;
    QPointer<ManuscriptEditor> target = editor();
    if (!target || target->isReadOnly() || !target->model().isGeneric()) return;
    const auto cursor = target->textCursor();
    const bool hasDialog = command == TableCommand::Insert || command == TableCommand::Width || command == TableCommand::ColumnWidth;
    // The highlighter may advance Qt's document revision while the dialog is
    // open. Only a change to the actual manuscript invalidates these offsets.
    const auto openingText = hasDialog ? target->model().snapshotParagraphs() : QStringList();
    const auto stillCurrent = [&] {
        if (target && editor() == target && !target->isReadOnly() && target->model().snapshotParagraphs() == openingText)
            return true;
        showNotice(tr("The manuscript changed while the dialog was open. Choose the table command again."));
        return false;
    };
    auto located = target->tableAt(cursor.block());
    QString error;
    if (command == TableCommand::Insert) {
        const auto dimensions = chooseTable(this);
        if (!dimensions || !stillCurrent()) return;
        const auto activity = showActivity(tr("Inserting table…"));
        auto table = Table::create(dimensions->rows, dimensions->columns, dimensions->width, dimensions->border, &error);
        if (!table) { showNotice(error); return; }
        // Tables always occupy whole physical lines. Inserting from a cell puts the
        // new grid after this one and preserves both the cell and surrounding prose.
        QTextCursor insertion = cursor;
        if (located) {
            const auto bottom = target->document()->findBlockByNumber(
                located->firstBlock + located->parsed.layout.lines.size() - 1);
            insertion.setPosition(bottom.position() + bottom.length() - 1);
        }
        const QString before = insertion.atBlockStart() ? QString() : QStringLiteral("\n");
        const QString after = insertion.atBlockEnd() ? QString() : QStringLiteral("\n");
        const int pos = insertion.position();
        target->writeTable(pos, pos, *table, {0, 0, 0}, before, after);
        target->setFocus();
        return;
    }
    if (!located) {
        showNotice(tr("Place the caret in the table you want to change."));
        return;
    }
    auto &table = located->parsed.table;
    const auto &layout = located->parsed.layout;
    const int top = located->firstBlock;
    const auto first = target->document()->findBlockByNumber(top);
    const auto last = target->document()->findBlockByNumber(top + layout.lines.size() - 1);
    int start = first.position(), end = last.position() + last.length() - 1;
    auto cell = layout.position(cursor.blockNumber() - top, cursor.positionInBlock());
    Position anchor;
    if (command == TableCommand::Width || command == TableCommand::ColumnWidth) {
        const bool whole = command == TableCommand::Width;
        const int current = whole ? table.width() : table.widths.at(cell.column);
        bool ok = false;
        const int width = QInputDialog::getInt(this, whole ? tr("Change Table Width") : tr("Change Column Width"),
            whole ? tr("Total width in Pretty Text, including borders and padding (characters)")
                  : tr("Width available for text in this column, excluding padding (characters)"),
            current, 1, Table::maxWidth, 1, &ok);
        if (!ok || !stillCurrent() || current == width) return;
        if (whole ? !table.setWidth(width, &error) : !table.setColumnWidth(cell.column, width, &error)) {
            showNotice(error);
            return;
        }
        if (cursor.hasSelection() && cursor.anchor() >= start && cursor.anchor() <= end) {
            const auto block = target->document()->findBlock(cursor.anchor());
            anchor = layout.position(block.blockNumber() - top, cursor.anchor() - block.position());
        }
    }
    const auto activity = showActivity(tr("Updating table…"));
    switch (command) {
    case TableCommand::Delete:
        // Remove the grid's own paragraph break, preserving every neighboring blank line.
        if (last.next().isValid()) ++end;
        else if (first.previous().isValid()) --start;
        target->replaceTableSource(start, end, {}, 0);
        break;
    case TableCommand::Convert:
        target->replaceTableSource(start, end, table.normalText(), 0);
        break;
    case TableCommand::AddRow:
        if (table.addRow(cell.row, &error)) { ++cell.row; cell.offset = 0; }
        break;
    case TableCommand::DeleteRow:
        if (table.deleteRow(cell.row, &error)) cell.row = qMin(cell.row, int(table.rows.size()) - 1);
        break;
    case TableCommand::AddColumn:
        if (table.addColumn(cell.column, &error)) { ++cell.column; cell.offset = 0; }
        break;
    case TableCommand::DeleteColumn:
        if (table.deleteColumn(cell.column, &error)) cell.column = qMin(cell.column, int(table.widths.size()) - 1);
        break;
    case TableCommand::Width:
    case TableCommand::ColumnWidth:
    case TableCommand::Insert:
        break;
    }
    if (!error.isEmpty()) { showNotice(error); return; }
    if (command != TableCommand::Delete && command != TableCommand::Convert)
        target->writeTable(start, end, table, cell, {}, {}, anchor);
    target->setFocus();
}
