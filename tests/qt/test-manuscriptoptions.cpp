#include "backupcomparison.h"
#include "documentstore.h"
#include "manuscripteditor.h"
#include "manuscriptoptions.h"
#include "mainwindow.h"
#include "preferences.h"
#include "prettytext.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QGroupBox>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <cstdlib>

namespace {
void check(bool value, const char *message)
{
    if (!value) qFatal("%s", message);
}

QByteArray read(const QString &path)
{
    QFile file(path);
    check(file.open(QIODevice::ReadOnly), "open test file for reading");
    return file.readAll();
}

void write(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    check(file.open(QIODevice::WriteOnly | QIODevice::Truncate), "open test file for editing");
    check(file.write(bytes) == bytes.size(), "write complete fixture");
}

void testDiff()
{
    using BackupDiff::compare;
    QStringList old{"a", "same", "same", "keep", "end"};
    QStringList now{"new", "same", "keep", "end", "added"};
    auto ranges = compare(old, now);
    for (auto it = ranges.crbegin(); it != ranges.crend(); ++it) {
        for (int i = 0; i < it->oldCount; ++i) old.removeAt(it->oldStart);
        for (int i = 0; i < it->newCount; ++i) old.insert(it->oldStart + i, now[it->newStart + i]);
    }
    check(old == now, "change ranges reconstruct the complete edited document");
    check(compare({}, {}).isEmpty(), "empty backups compare equal");
    QStringList large;
    for (int i = 0; i < 25092; ++i) large.append(QStringLiteral("Paragraph %1").arg(i));
    auto changed = large;
    changed[3] = "New introduction";
    changed[12546] = "Rewritten middle";
    changed.append("Coda");
    check(compare(large, changed).size() == 3, "distant edits in a full-length manuscript are separate passages");
}

QAction *command(MainWindow &window, const QString &caption)
{
    for (auto *action : window.findChildren<QAction *>()) {
        if (action->text().section(u'\t', 0, 0).remove(u'&') == caption) return action;
    }
    qFatal("Missing action: %s", qPrintable(caption));
}

void key(QWidget *widget, int key, Qt::KeyboardModifiers modifiers = {}, const QString &text = {})
{
    QKeyEvent press(QEvent::KeyPress, key, modifiers, text);
    QApplication::sendEvent(widget, &press);
    QKeyEvent release(QEvent::KeyRelease, key, modifiers, text);
    QApplication::sendEvent(widget, &release);
}

void testSettingsTabs(const QTemporaryDir &directory)
{
    const auto first = directory.filePath("First.txt"), second = directory.filePath("Second.txt");
    const TitleSpacing factory;
    auto other = factory;
    other.height[TitleSpacing::MarginBefore] = 38;
    write(first, "First manuscript.");
    write(first + ".fmt", factory.encode());
    write(second, "Second manuscript.");
    write(second + ".fmt", other.encode());
    Preferences prefs(directory.filePath("tabs.ini"));
    MainWindow window(prefs);
    prefs.changed = [&window] { window.applyPreferences(); };
    check(window.openDocumentInTab(first), "open first spacing manuscript");
    window.show();
    key(window.editor(), Qt::Key_Comma, Qt::ControlModifier);
    auto *dialog = window.findChild<QDialog *>("preferencesDialog");
    check(dialog && dialog->isVisible(), "the Settings shortcut opens the settings window");
    auto *tabs = dialog->findChild<QTabWidget *>();
    check(tabs->count() == 3 && tabs->tabText(0).remove('&') == "Writing" &&
          tabs->tabText(1).remove('&') == "Terms" && tabs->tabText(2).remove('&') == "Title spacing",
          "Writing, Terms and Title spacing are the three tabs in order");
    for (auto *button : tabs->widget(0)->findChildren<QPushButton *>())
        check(!button->text().contains("Title spacing"), "Writing has no additional title-spacing window");
    auto *buttons = dialog->findChild<QDialogButtonBox *>();
    check(buttons->button(QDialogButtonBox::Close)->isVisible() &&
          !buttons->button(QDialogButtonBox::Apply)->isVisible(), "Writing keeps its immediate settings");
    tabs->setCurrentIndex(2);
    auto *pages = qobject_cast<QStackedWidget *>(tabs->currentWidget());
    auto fields = [&] { return pages->currentWidget()->findChildren<QGroupBox *>(); };
    auto *general = fields().first(), *local = fields().last();
    check(general->title() == "General" && local->title() == "Current manuscript" && !local->isChecked(),
          "the global and file-specific controls are embedded on the third tab");
    auto heights = [](QGroupBox *group) { return group->findChildren<QSpinBox *>(); };
    const auto checks = general->findChildren<QCheckBox *>();
    for (int i = 0; i < 4; ++i) {
        check(checks[i]->isChecked() == factory.enabled[i] && heights(general)[i]->value() == factory.height[i],
              "all eight factory values are unchanged");
        check(!heights(local)[i]->isEnabled() && !heights(general)[i]->accessibleName().isEmpty(),
              "local heights start disabled and each general height has an accessible name");
    }
    auto *apply = buttons->button(QDialogButtonBox::Apply);
    check(apply->isVisible() && buttons->button(QDialogButtonBox::Cancel)->isVisible() &&
          !buttons->button(QDialogButtonBox::Close)->isVisible(), "spacing offers Apply, OK and Cancel");
    local->setChecked(true);
    heights(local)[TitleSpacing::BlankAfter]->setValue(4);
    check(window.openDocumentInTab(second), "switch manuscripts with a pending spacing edit");
    local = fields().last();
    check(local->isChecked() && heights(local)[TitleSpacing::MarginBefore]->value() == 38,
          "the page follows the second manuscript and shows its saved settings");
    heights(local)[TitleSpacing::BlankBefore]->setValue(27);
    apply->click();
    other.height[TitleSpacing::BlankBefore] = 27;
    check(read(second + ".fmt") == other.encode() && read(first + ".fmt") == factory.encode(),
          "Apply changes only the active manuscript companion");
    check(window.openDocumentInTab(first) && heights(fields().last())[TitleSpacing::BlankAfter]->value() == 4,
          "returning to the first manuscript retains its unapplied edit");
    buttons->button(QDialogButtonBox::Cancel)->click();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    command(window, "Settings…")->trigger();
    dialog = window.findChild<QDialog *>("preferencesDialog");
    tabs = dialog->findChild<QTabWidget *>();
    tabs->setCurrentIndex(2);
    pages = qobject_cast<QStackedWidget *>(tabs->currentWidget());
    general = fields().first();
    local = fields().last();
    buttons = dialog->findChild<QDialogButtonBox *>();
    apply = buttons->button(QDialogButtonBox::Apply);
    check(!local->isChecked() && heights(local)[TitleSpacing::BlankAfter]->value() == factory.height[TitleSpacing::BlankAfter],
          "Cancel discards the unapplied draft when Settings reopens");
    heights(general)[TitleSpacing::BlankBefore]->setValue(22);
    apply->click();
    check(local->isChecked() && read(first + ".fmt") == factory.encode() &&
          TitleSpacing::decode(prefs.settings().value("editor/title-spacing").toByteArray())->height[TitleSpacing::BlankBefore] == 22,
          "changing General preserves the file values and distinguishes the manuscript");
    general->findChild<QPushButton *>()->click();
    apply->click();
    check(!local->isChecked(), "restoring General to the matching values clears Current manuscript");
    check(window.openDocumentInTab(second), "revisit second manuscript for restoring its factory values");
    fields().last()->findChild<QPushButton *>()->click();
    apply->click();
    check(!fields().last()->isChecked() && read(second + ".fmt") == factory.encode(),
          "the manuscript Restore defaults applies all eight factory values to its own file");
    write(second + ".fmt", "external edit");
    fields().last()->setChecked(true);
    heights(fields().last())[TitleSpacing::BlankBefore]->setValue(19);
    heights(fields().first())[TitleSpacing::BlankBefore]->setValue(18);
    buttons->button(QDialogButtonBox::Ok)->click();
    check(dialog->isVisible() && read(second + ".fmt") == "external edit" &&
          !pages->currentWidget()->findChild<QLabel *>()->text().isEmpty() &&
          TitleSpacing::decode(prefs.settings().value("editor/title-spacing").toByteArray()) == factory,
          "a conflicting file leaves Settings open, shows the error and preserves General and the external edit");
    dialog->reject();
}

void testEmphasisControls(const QTemporaryDir &directory)
{
    Preferences prefs(directory.filePath("emphasis.ini"));
    MainWindow window(prefs);
    window.resize(1600, 640);
    window.show();
    window.activateWindow();
    auto *editor = window.editor();
    editor->setFocus();
    QApplication::processEvents();
    auto *bold = window.findChild<QCheckBox *>("explicitBold");
    auto *italic = window.findChild<QCheckBox *>("explicitItalic");
    auto *styles = window.findChild<QComboBox *>("lineStyle");
    check(bold && italic && italic->isVisible() && italic->text() == "I" && italic->font().italic() &&
          bold->font().bold() && italic->accessibleName() == "Italics", "both emphasis controls are visible and labeled");
    check(bold->mapTo(&window, bold->rect().topRight()).x() < italic->mapTo(&window, QPoint()).x() &&
          italic->mapTo(&window, italic->rect().topRight()).x() < styles->mapTo(&window, QPoint()).x(),
          "the italic checkbox follows bold with space before Style");
    auto *boldAction = command(window, "Bold"), *italicAction = command(window, "Italics");
    italic->setFocus(Qt::MouseFocusReason);
    check(italic->hasFocus(), "the italic control is keyboard-focusable");
    const QPoint click(8, italic->rect().center().y());
    const QPoint global = italic->mapToGlobal(click);
    QMouseEvent press(QEvent::MouseButtonPress, click, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(italic, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, click, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(italic, &release);
    check(italic->isChecked() && italicAction->isChecked() && !bold->isChecked() && editor->hasFocus(),
          "the italic checkbox toggles the next character and returns focus to the manuscript");
    key(editor, Qt::Key_B, Qt::ControlModifier);
    check(bold->isChecked() && boldAction->isChecked() && italic->isChecked(), "bold and italics can be enabled together");
    key(editor, Qt::Key_X, {}, "x");
    key(editor, Qt::Key_K, Qt::ControlModifier);
    check(!italic->isChecked() && !italicAction->isChecked() && bold->isChecked(),
          "Ctrl+K immediately updates the checkbox without clearing bold");
    key(editor, Qt::Key_Y, {}, "y");
    auto parsed = PrettyText::analyze(editor->manuscriptText(), true);
    check(parsed.words == "xy" && parsed.styles[0] == (PrettyText::Bold | PrettyText::Italic) &&
          parsed.styles[1] == PrettyText::Bold, "typed letters receive the independently selected styles");
    const QString mixed = QStringLiteral("«Bold ‹both›» and ‹italic›\nPlain");
    editor->loadText(mixed);
    editor->selectAll();
    check(bold->checkState() == Qt::PartiallyChecked && italic->checkState() == Qt::PartiallyChecked,
          "a multiline selection reports each mixed style independently");
    italic->click();
    check(italic->checkState() == Qt::Checked && italicAction->isChecked() && bold->checkState() == Qt::PartiallyChecked,
          "one click makes the mixed selection italic and keeps the existing bold range");
    editor->undo();
    check(editor->manuscriptText() == mixed, "one Undo restores the whole multi-paragraph emphasis edit");
    editor->loadText("selection");
    editor->selectAll();
    italicAction->trigger();
    check(editor->manuscriptText() == QStringLiteral("‹selection›") && italic->isChecked(), "the Format menu updates the checkbox");
    key(editor, Qt::Key_K, Qt::ControlModifier);
    check(editor->manuscriptText() == "selection" && !italic->isChecked(), "the shortcut removes italics from a selection");
    auto *raw = command(window, "Show pretty text");
    raw->trigger();
    check(!italic->isEnabled() && !bold->isEnabled() && !italicAction->isEnabled(), "raw mode disables both controls and the menu");
    key(editor, Qt::Key_K, Qt::ControlModifier);
    check(editor->manuscriptText() == "selection", "the raw-mode shortcut does not modify the source");
    raw->trigger();
    editor->loadText(PrettyText::rule() + "\nBody");
    editor->jumpTo(editor->document()->lastBlock().position(), false);
    editor->jumpTo(0, false);
    check(!italic->isEnabled() && !bold->isEnabled(), "a rule without a text selection disables emphasis");
    editor->jumpTo(editor->document()->lastBlock().position(), false);
    command(window, "Manuscript settings…")->trigger();
    auto *settings = editor->findChild<QDialog *>("manuscriptSettingsDialog");
    settings->findChild<QCheckBox *>("literalGuillemets")->setChecked(true);
    settings->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
    check(!italic->isEnabled() && !bold->isEnabled() && !boldAction->isEnabled(),
          "saving literal-guillemet interpretation immediately disables presentation commands");
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    testDiff();
    QTemporaryDir directory;
    check(directory.isValid(), "create manuscript directory");
    testSettingsTabs(directory);
    testEmphasisControls(directory);
    const QString path = directory.filePath("Novel.txt");
    const QByteArray initial = "Opening\nA paragraph.\n";
    write(path, initial);
    DocumentStore store;
    ManuscriptEditor editor;
    ManuscriptOptions options(&editor, &store, &editor);
    QString text, error;
    check(store.open(path, true, &text, &error), "open manuscript with a startup backup");
    editor.loadText(text);
    check(options.resetForPath(path, &error), "open missing optional settings");
    check(!QFile::exists(path + ".config"), "opening defaults leaves the directory uncluttered");
    write(path + ".config", "# author note\nfuture-setting=keep\ndisable-general-title=true\n");
    check(options.resetForPath(path, &error), "load future settings and author comment");
    editor.loadText("\n====\nBody.");
    options.setLineStyle(0);
    check(editor.manuscriptText() == "\n====\nBody.", "Regular Text preserves a literal marker after a blank line");
    editor.loadText("━ Explicit.\nBody.");
    check(editor.model().paragraphRole(0) == ParagraphRole::DocumentTitle, "legacy sidecar cannot suppress an explicit heading");
    options.showSettings();
    auto *dialog = editor.findChild<QDialog *>("manuscriptSettingsDialog");
    auto *literal = dialog->findChild<QCheckBox *>("literalGuillemets");
    literal->setChecked(true);
    dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    check(editor.literalGuillemets(), "saving immediately applies literal interpretation");
    check(read(path + ".config").contains("future-setting=keep\n"), "unknown settings survive");
    const QString draft = directory.filePath("recovery.txt");
    check(options.copyToDraft(draft, &error) && read(draft + ".config") == read(path + ".config"),
          "a failed named save checkpoints interpretation alongside its recovery text");
    const QString copy = directory.filePath("Novel copy.txt");
    check(options.carryToPath(copy, &error), "save settings beside a new manuscript name");
    check(read(copy + ".config") == read(path + ".config"), "Save As preserves source settings and copies bytes");
    write(copy + ".config", "An external editor wrote this\n");
    options.showSettings();
    dialog = editor.findChild<QDialog *>("manuscriptSettingsDialog");
    dialog->findChild<QCheckBox *>("literalGuillemets")->setChecked(false);
    dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
    check(dialog->isVisible() && read(copy + ".config") == "An external editor wrote this\n", "conflicting settings survive a failed save");
    dialog->reject();
    editor.loadText("Opening\nA revised paragraph.\n");
    options.showBackupComparison();
    auto *comparison = editor.findChild<QDialog *>("backupComparisonDialog");
    check(comparison && comparison->findChild<QListWidget *>("backupChanges")->count() == 1, "dialog shows the changed passage");
    const auto panes = comparison->findChildren<QPlainTextEdit *>();
    check(panes.size() == 2 && panes[0]->isReadOnly() && panes[1]->isReadOnly(), "comparison panes are read-only");
    check(read(store.backupPath()) == initial && read(path) == initial, "comparison preserves both files");
    return EXIT_SUCCESS;
}
