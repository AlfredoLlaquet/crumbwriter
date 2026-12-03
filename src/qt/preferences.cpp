#include <QLabel>
#include <QPushButton>
#include <climits>
#include "preferences.h"
#include "controltheme.h"
#include "promptlineedit.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFontComboBox>
#include <QFontDatabase>
#include <QSignalBlocker>
#include <QFormLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QScreen>
#include <QSpinBox>
#include <QStyle>
#include <QGroupBox>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace {
QString preferencesFile()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
        .filePath("crumbwriter/settings.ini");
}

struct HelpRow { const char *scope; const char *keys; const char *effect; };
constexpr HelpRow shortcuts[] = { { "Manuscript modes", "First line",
                                      "A // outside a URL selects Crumb mode. Other manuscripts use Generic mode. "
                                      "The status bar shows the current mode." },
    { "Pretty Text", "Ctrl+B / Ctrl+K", "Toggle explicit bold / italics in the writing view" },
    { "Pretty Text", "Ctrl+Shift+F9", "Switch between writing and literal, word-wrapped Pretty Text" },
    { "Pretty Text", "Ctrl+Shift+H", "Insert a divider at this paragraph" },
    { "Terms", "Ctrl+Shift+C / Ctrl+Shift+R", "Add the selection to Characters / Recurring. Show its entry at the top of the list and keep typing in the manuscript" },
    { "Spelling", "Ctrl+Shift+F8", "Confirm adding a flagged word to the manuscript dictionary" },
    { "Generic mode", "Titles",
        "Choose Main Title or Title 1–5 in prose. Selecting a title in the Titles panel puts it at the top of the editor." },
    { "Manuscript", "Ctrl+N", "Append the next crumb or a new prose paragraph" },
    { "Crumb mode", "Ctrl+1", "Select the header and copy its lowercase form without its colon" },
    { "Manuscript", "Ctrl+Q / Ctrl+Y",
        "Select and copy the current crumb or paragraph without its newline / delete it" },
    { "Manuscript", "Ctrl+W", "Delete the selected text or the word or space at the caret" },
    { "Manuscript", "Ctrl+Z / Ctrl+Shift+Z", "Undo / redo one run of typing, Backspaces, or Deletes" },
    { "Manuscript", "Ctrl+A / X / C / V", "Select all / cut / copy / paste" },
    { "Crumb mode", "Tab / Shift+Tab", "Next / previous crumb title or body" },
    { "Generic mode", "Tab / Shift+Tab", "Next / previous document or chapter title" },
    { "Generic mode", "Enter", "With Auto blank line after paragraph enabled, leave a blank line and begin the next paragraph" },
    { "Generic tables", "Table menu", "Insert a Pretty Text table. With the caret inside, add or delete rows or columns, change widths, convert to normal text, or delete the table" },
    { "Generic tables", "Tab / Shift+Tab", "Go to the next / previous cell in reading order" },
    { "Generic tables", "Left / Right", "Move through cell text and into the neighboring cell at either end" },
    { "Generic tables", "Up / Down", "Move through the lines of a cell, then into the cell above or below" },
    { "Manuscript", "Up / Down", "Move by one wrapped line, including virtual rows below the file" },
    { "Manuscript", "Home / End", "Beginning / end of the wrapped line" },
    { "Manuscript", "Ctrl+Up / Ctrl+Down", "Previous / next crumb or paragraph" },
    { "Manuscript", "Ctrl+Home / Ctrl+End", "Beginning / end of this crumb or paragraph" },
    { "Manuscript", "Ctrl+Page Up / Ctrl+Page Down", "Beginning / end of the manuscript (RePág / AvPág)" },
    { "Selection", "Ctrl+Shift+Home / End", "Select to the beginning / end of the current crumb or paragraph" },
    { "Selection", "Ctrl+Shift+Up / Down",
        "Extend or shrink the selection to the previous / next crumb or paragraph" },
    { "Selection", "Ctrl+Shift+Page Up / Page Down", "Select to the beginning / end of the manuscript" },
    { "Movement selection", "Ctrl+Space",
        "Type a movement, then its count. The bottom bar shows the command. Each keystroke previews the selection "
        "from the original caret." },
    { "Movement selection", "Enter / Escape / Backspace",
        "Accept and keep the selection / restore the original selection / edit the command and preview again" },
    { "Movement selection", "h / l · j / k · gj / gk",
        "Left / right one character · next / previous physical line · next / previous wrapped row. Examples: j2, "
        "gj2" },
    { "Movement selection", "w / b / e · W / B / E",
        "Next word / previous word / through word end. Uppercase treats punctuation as part of the word" },
    { "Movement selection", "0 / ^ / $", "Beginning / first nonblank / end of the physical line" },
    { "Movement selection", "gg / G · G42", "First / last physical line · go to line 42" },
    { "Movement selection", "f / t · F / T",
        "Type a character. Select through it / stop before it. Uppercase searches backward" },
    { "Movement selection", "t-2 · ; / ,",
        "Up to the second hyphen, excluding it · repeat the last character find / reverse it" },
    { "Movement selection", "q / Q · qth*2",
        "Through the forward / backward phrase, ignoring case. qth*2 reaches the second th. Type \\* for a literal "
        "asterisk." },
    { "Manuscript", "Ctrl+Enter / Alt+Enter",
        "Center the current visual line / move the start of this crumb or paragraph to the top" },
    { "Navigation", "F2 or Alt+Left / Shift+F2 or Alt+Right",
        "Go back / forward in the shared history of references, names, bookmarks, and search results" },
    { "Crumb mode", "F4 / Shift+F4", "Next / previous numbering warning" },
    { "Navigation", "Ctrl+Shift+J / Ctrl+click",
        "Open a URL, follow a numbered crumb reference, or find the preceding mention of a name or crumb genre. "
        "Back returns to the original writing position" },
    { "Terms", "F6 / Shift+F6",
        "Previous / next mention of a character, recurring name, or crumb genre at the caret. Ctrl+Shift+click "
        "follows a name forward" },
    { "Terms", "F5 in manuscript",
        "Accept a suggested ending or open name completions. Use arrows and Enter to choose. Escape dismisses" },
    { "Terms", "Ctrl+, → Terms",
        "Choose completion and underlining for Characters and Recurring, the prefix length, and the underline "
        "color" },
    { "Symbols", "Ctrl+U", "Open Insert Symbol. Search by description, theme, symbol, or Unicode code point" },
    { "Insert Symbol", "Alt+S or Ctrl+F / Alt+T or Ctrl+T",
        "Focus Search / open the theme selector. Down from Search enters the grid, where arrows browse" },
    { "Insert Symbol", "Enter / Ctrl+Enter / Ctrl+D",
        "Insert and close / insert and continue browsing / toggle Favorite. Escape closes" },
    { "Editing", "Ctrl+, → Writing",
        "Enable Copy deleted text to the clipboard to copy deliberate removals. Individual Backspaces and Deletes "
        "always preserve the clipboard. Cut always copies." },
    { "Navigation", "Ctrl+L", "Go to a crumb number in Crumb mode or a physical line in Generic mode" },
    { "Panels", "Ctrl+Shift+1 / Ctrl+Shift+2", "Search Characters / Recurring by any synonym" },
    { "Panels", "Ctrl+Shift+3 / Ctrl+Shift+4", "Search visit history / genres or manuscript titles" },
    { "Panels", "Type in Search · Up / Down",
        "Highlight the first matching entry. Move among matches while every entry stays visible" },
    { "History, Genres, Titles", "Enter / Ctrl+Enter",
        "Open the selected visit or title. In Genres, Enter starts the next crumb and Ctrl+Enter finds all "
        "mentions." },
    { "Navigation", "Shift+F7",
        "Switch between alphabetical and genre-number order, or alphabetical and document order for titles" },
    { "Panels", "F9 / Shift+F9", "Show or hide navigation / synonym lists" },
    { "Layout", "Ctrl+Shift+F10",
        "Arrange panels and columns in the current window. The View menu can restore all default layouts" },
    { "Synonym lists", "Insert / F2 / Delete",
        "Add from the manuscript selection / edit / remove a synonym group" },
    { "Synonym lists", "Enter / Ctrl+Enter",
        "Find all occurrences / insert a name at the caret. Choose among multiple synonyms" },
    { "Synonym lists", "F5 / Escape", "Reload the list from disk / return to the manuscript" },
    { "Generic mode", "Titles → End of document",
        "Go to the end of the final paragraph. This entry stays last in either sort order." },
    { "Terms", "Alt+E in Add or Edit",
        "Exclude this group from autocomplete. Searches, underlines, spelling, and explicit insertion still use "
        "its names." },
    { "Manuscript", "Ctrl+2", "Select the whole word under the caret, including internal apostrophes and hyphens" },
    { "Thesaurus", "F7", "Look up the selection or word at the caret in the offline English thesaurus" },
    { "Thesaurus", "Arrows / Enter / Ctrl+C",
        "Choose an alternative / replace the original passage / copy the chosen word. Ctrl+L edits the lookup and "
        "Escape closes." },
    { "Web reference", "Ctrl+Shift+L, then D / S / T",
        "Look up the selection or current word in the Merriam-Webster dictionary / entry synonyms / thesaurus. "
        "Escape cancels." },
    { "Web links", "Ctrl+click or Ctrl+Shift+J",
        "Open an HTTP, HTTPS, or www. address in your browser. Open Link is also in the context menu. Spelling "
        "skips the address." },
    { "Daily count", "Tools → Set Today’s Count",
        "Enter the new count or choose Reset to Zero, then press Enter. Generic word counts can be negative." },
    { "Website", "Help → Open TheCrumbs.org",
        "Open Alfredo Llaquet-Alsina’s Crumbs in the browser. The same link appears in the center of the status "
        "bar when space permits." },
    { "Spelling", "Ctrl+.", "Choose a correction for the word at the caret" },
    { "Generic mode", "Ctrl+Shift+K, M / 0 / 1–5",
        "Apply Main Title, Regular Text, or Title 1 through 5 to the current line" },
    { "Spelling", "F8 / Shift+F8", "Review next / previous spelling issue" },
    { "Spelling", "Ctrl+Shift+D", "Open the manuscript dictionary" },
    { "Spelling review", "Enter / Alt+A", "Apply the replacement / replace all occurrences of the misspelling" },
    { "Spelling review", "Alt+I / Alt+L / Alt+D",
        "Ignore once / ignore all / add the word to the manuscript dictionary" },
    { "Dictionary", "Enter / Delete / F5", "Add the typed word / remove the selected entry / reload from disk" },
    { "Bookmarks", "Ctrl+Shift+B / Alt+B",
        "Add a bookmark / open Bookmarks (Ctrl+Shift+F7 opens Bookmarks on macOS)" },
    { "Bookmarks", "Type in Filter, then Enter",
        "Open a matching bookmark. Bookmarks follow edits above them. Deleting a bookmarked line moves its "
        "bookmark to the next surviving line" },
    { "Bookmarks window", "Ctrl+F / Up / Down", "Focus the filter / move through matching bookmarks" },
    { "Bookmarks window", "Alt+M", "Move the selected bookmark to the paragraph or crumb at the manuscript caret" },
    { "Bookmarks window", "F2 / Delete", "Edit the selected bookmark or category / confirm removal" },
    { "Bookmarks window", "F5 / Escape", "Reload bookmarks from disk / close this window" },
    { "Find and Replace", "Ctrl+F / Ctrl+G", "Search forward / backward from the manuscript caret" },
    { "Find and Replace", "Ctrl+H", "Open Replace" },
    { "Find and Replace", "F3 / Shift+F3", "Repeat in the opening direction / opposite direction" },
    { "Find and Replace", "Ctrl+P / Ctrl+R / Ctrl+L",
        "Find plain text / regular expression / crumb or file line number" },
    { "Find controls", "Ctrl+M / Ctrl+W / Alt+W", "Toggle match case / whole words / wrap" },
    { "While Find is open", "Alt+Down", "Open recent searches" },
    { "While Find is open", "Enter / Shift+Enter", "Next result in the opening direction / opposite direction" },
    { "Window", "Escape", "Close Find and clear the selection, or leave virtual space" },
    { "Manuscripts", "Ctrl+O / Ctrl+T",
        "Open a manuscript in a tab / start a blank tab. An already-open file activates its existing tab." },
    { "Manuscripts", "Ctrl+Tab / Ctrl+Shift+Tab", "Next / previous manuscript in tab order" },
    { "Manuscripts", "Ctrl+F4 / Ctrl+Shift+T",
        "Close this tab / reopen the last closed manuscript at its previous position" },
    { "Manuscripts", "Ctrl+Shift+N / Window menu", "Open a new window / move the current tab to its own window" },
    { "Generic lists", "Ctrl+Shift+Enter",
        "Request one continuation. On an empty proposal, Enter ends the list and Backspace removes the proposal." },
    { "Startup backup", "Tools → Compare with startup backup",
        "Read changed paragraphs side by side. F3 / Shift+F3 moves forward / back. F5 updates the comparison." },
    { "Crumb title", "Tab to title, Enter", "Read or copy the full current crumb title in its own window" },
    { "About", "Alt+B", "Open the BSD first badge project. Its badge is bundled for offline display." },
    { "Window", "Ctrl+S / Ctrl+Shift+S", "Save / Save As" },
    { "Window", "Alt+W", "Close the manuscript window. In Find controls, toggle Wrap" },
    { "Window", "Ctrl+Shift+I", "Show manuscript statistics. Ctrl+C in the dialog copies the figures" },
    { "Window", "Help → About", "Open About Crumb Writer. Enter opens the focused repository link" },
    { "Menu buttons", "F10 / Space, Enter, or Down",
        "F10 opens the File menu. Space, Enter, or Down opens a focused three-line menu button, including "
        "Characters and Recurring. Escape closes the menu" },
    { "Appearance", "Ctrl+,",
        "In Settings, choose Follow desktop, Light, or Dark for the writing area, toolbar, search fields, menus, "
        "and dialogs" },
    { "Search fields", "Select all, then Backspace",
        "Clear the typed search and keep focus in the field. A filled sidebar, bookmark, or symbol search also has "
        "a Clear Search button" },
    { "About", "Alt+L", "View License offline. Scroll or copy the full terms. Escape returns to About" },
#ifdef Q_OS_MACOS
    { "Mac keyboard", "Control / Option",
        "Ctrl means the physical Control key. Option is Alt. On a media-key keyboard, hold Fn for F1 through F10" },
    { "Mac keyboard", "Control+Shift+Space",
        "Start a movement selection when Control+Space switches input sources" },
    { "Mac keyboard", "Command+A / X / C / V", "Select all / cut / copy / paste" },
    { "Mac keyboard", "Command+Z / Command+Shift+Z", "Undo / redo" },
    { "Mac keyboard", "Command+N / O / S / Shift+S / F", "New window / open / save / Save As / find" },
    { "Mac keyboard", "Command+,", "Open Settings" },
    { "Mac keyboard", "Command+W / Command+Q",
        "Close this window / quit Crumb Writer, with normal save confirmation" },
    { "Mac navigation", "Command+click / Command+Shift+click",
        "Open a URL, follow a crumb reference, or jump to the previous / next mention of a name" },
    { "Mac keyboard", "Control+Shift+F7 / Control+Shift+W",
        "Open Bookmarks / toggle Wrap in Find. Option combinations can still type special characters" },
    { "Mac synonym lists", "Control+I",
        "Add a group from the manuscript selection while Characters or Recurring has focus. Works in its search "
        "field or list" },
    { "Mac lists", "Backspace",
        "Remove the selected entry in a focused synonym, bookmark, or manuscript dictionary list. In search and "
        "edit fields, Backspace edits the text" },
#endif
    { "Window", "Ctrl+, / F10 / F1", "Settings / File menu / Keyboard Shortcuts" } };
}

Preferences::Preferences(const QString &file)
    : settings_(file.isEmpty() ? preferencesFile() : file, QSettings::IniFormat)
{
}

bool Preferences::enabled(const QString &key) const
{
    return settings_.value("editor/" + key, key != "copy-deleted").toBool();
}

int Preferences::saveDelay() const
{
    bool valid = false;
    const int seconds = settings_.value("editor/save-delay", 300).toInt(&valid);
    return valid && seconds > 0 ? seconds : 300;
}

QFont Preferences::manuscriptFont() const
{
    static const QString preferred = [] {
#if defined(Q_OS_WIN)
        const QString face = QStringLiteral("Georgia");
#elif defined(Q_OS_MACOS)
        const QString face = QStringLiteral("Charter");
#else
        const QString face = QStringLiteral("Noto Serif");
#endif
        return QFontDatabase::families().contains(face, Qt::CaseInsensitive) ? face : QStringLiteral("Serif");
    }();
    const QString family = settings_.value("editor/font-family", preferred).toString();
    QFont font(family, qBound(6, settings_.value("editor/font-size", 14).toInt(), 96));
    if (family.compare("Serif", Qt::CaseInsensitive) == 0) font.setStyleHint(QFont::Serif);
    return font;
}

QFont Preferences::rawFont() const
{
#ifdef Q_OS_MACOS
    QString preferred = QStringLiteral("Menlo");
#elif defined(Q_OS_WIN)
    QString preferred = QStringLiteral("Consolas");
#else
    QString preferred = QStringLiteral("DejaVu Sans Mono");
#endif
    const auto family = settings_.value("editor/raw-family", preferred).toString();
    QFont result = QFontDatabase::families().contains(family, Qt::CaseInsensitive) && QFontDatabase::isFixedPitch(family)
        ? QFont(family) : QFontDatabase::systemFont(QFontDatabase::FixedFont);
    result.setPointSize(qBound(6, settings_.value("editor/raw-size", 12).toInt(), 96));
    return result;
}

void Preferences::setWritingFont(const QFont &font)
{
    settings_.setValue("editor/font-family", font.family());
    settings_.setValue("editor/font-size", font.pointSize());
    if (dialog_) {
        auto *family = dialog_->findChild<QFontComboBox *>("settingsFontFamily");
        auto *size = dialog_->findChild<QSpinBox *>("settingsFontSize");
        if (family && size) {
            const QSignalBlocker guardFamily(family), guardSize(size);
            family->setCurrentFont(font);
            size->setValue(font.pointSize());
        }
    }
    if (changed) changed();
}

QPalette Preferences::applyControlTheme() const
{
    return configureControlTheme(settings_.value("editor/theme").toString());
}

QString Preferences::lastDocument() const
{
    return QUrl(settings_.value("session/last-document").toString()).toLocalFile();
}

void Preferences::remember(const QString &path)
{
    if (path.isEmpty() || path == lastDocument()) return;
    settings_.setValue("session/last-document", QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded));
    settings_.sync();
}

void Preferences::set(const QString &key, const QVariant &value)
{
    settings_.setValue("editor/" + key, value);
    settings_.sync();
    if (changed) changed();
}

WritingSpacing Preferences::writingSpacing() const
{
    WritingSpacing value;
    auto percent = [this](const QString& key, int fallback) {
        bool valid;
        const int n = settings_.value("editor/" + key, fallback).toInt(&valid);
        return valid && n >= 0 && n <= WritingSpacing::maxPercent ? n : fallback;
    };
    value.titles.enabled = {enabled("blank-before-title"), enabled("blank-after-title")};
    value.titles.height = {percent("before-title-percent", value.titles.height[0]),
                           percent("after-title-percent", value.titles.height[1])};
    value.blankHeight = percent("blank-line-percent", value.blankHeight);
    value.crumbGap = percent("crumb-gap-percent", value.crumbGap);
    value.autoBlank = enabled("auto-blank-after-paragraph");
    return value;
}

void Preferences::show(QWidget *parent)
{
    if (dialog_ && dialog_->parentWidget() == parent && dialog_->isVisible()) {
        dialog_->raise();
        dialog_->activateWindow();
        return;
    }
    if (dialog_) dialog_->close();
    auto *dialog = new QDialog(parent);
    dialog_ = dialog;
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName("preferencesDialog");
    dialog->setWindowTitle("Crumb Writer Settings");
    auto *outer = new QVBoxLayout(dialog);
    auto *tabs = new QTabWidget(dialog);
    auto *writing = new QWidget(tabs);
    auto *form = new QFormLayout(writing);
    tabs->addTab(writing, "&Writing");
    tabs->addTab(synonymPage(tabs), "&Terms");
    auto *generic = new QWidget(tabs);
    auto *crumb = new QWidget(tabs);
    tabs->addTab(generic, "&Generic mode");
    tabs->addTab(crumb, "&Crumb mode");
    auto *genericLayout = new QFormLayout(generic);
    auto *crumbLayout = new QFormLayout(crumb);
    auto percentField = [dialog](const QString& id, const QString& name, int value) {
        auto *field = new QSpinBox(dialog);
        field->setObjectName(id);
        field->setAccessibleName(name);
        field->setRange(0, WritingSpacing::maxPercent);
        field->setSuffix("%");
        field->setValue(value);
        return field;
    };
    const auto spacing = writingSpacing();
    auto *smart = new QCheckBox(QObject::tr("Smart lists"), generic);
    auto *numberTitles = new QCheckBox(QObject::tr("Number titles in smart lists"), generic);
    smart->setChecked(enabled("smart-lists"));
    numberTitles->setChecked(enabled("number-headings"));
    numberTitles->setEnabled(smart->isChecked());
    QObject::connect(smart, &QCheckBox::toggled, numberTitles, &QWidget::setEnabled);
    genericLayout->addRow(smart);
    genericLayout->addRow(numberTitles);
    auto *automatic = new QCheckBox(QObject::tr("Auto blank line after paragraph"), generic);
    automatic->setObjectName("autoBlankAfterParagraph");
    automatic->setChecked(spacing.autoBlank);
    genericLayout->addRow(automatic);
    genericLayout->addRow(new QLabel(QObject::tr("Blank line heights (% of regular text height)"), generic));
    auto *before = new QCheckBox(QObject::tr("Insert a blank line before a title"), generic);
    auto *after = new QCheckBox(QObject::tr("Insert a blank line after a title"), generic);
    before->setChecked(spacing.titles.enabled[0]);
    after->setChecked(spacing.titles.enabled[1]);
    auto *beforeHeight = percentField("beforeTitlePercent", QObject::tr("Blank line height before a title"), spacing.titles.height[0]);
    auto *afterHeight = percentField("afterTitlePercent", QObject::tr("Blank line height after a title"), spacing.titles.height[1]);
    auto *blankHeight = percentField("blankLinePercent", QObject::tr("Blank line height"), spacing.blankHeight);
    genericLayout->addRow(before, beforeHeight);
    genericLayout->addRow(after, afterHeight);
    genericLayout->addRow(QObject::tr("Blank line height"), blankHeight);
    auto *restoreGeneric = new QPushButton(QObject::tr("Restore defaults"), generic);
    genericLayout->addRow(restoreGeneric);
    QObject::connect(restoreGeneric, &QPushButton::clicked, generic, [=] {
        const WritingSpacing defaults;
        smart->setChecked(true);
        numberTitles->setChecked(true);
        automatic->setChecked(defaults.autoBlank);
        before->setChecked(defaults.titles.enabled[0]);
        after->setChecked(defaults.titles.enabled[1]);
        beforeHeight->setValue(defaults.titles.height[0]);
        afterHeight->setValue(defaults.titles.height[1]);
        blankHeight->setValue(defaults.blankHeight);
    });
    const auto crumbLabel = QObject::tr("Space after paragraph (% of regular text height)");
    auto *crumbGap = percentField("crumbGapPercent", crumbLabel, spacing.crumbGap);
    crumbLayout->addRow(crumbLabel, crumbGap);
    auto *restoreCrumb = new QPushButton(QObject::tr("Restore defaults"), crumb);
    crumbLayout->addRow(restoreCrumb);
    QObject::connect(restoreCrumb, &QPushButton::clicked, crumb, [crumbGap] { crumbGap->setValue(WritingSpacing().crumbGap); });
    auto applyModeSettings = [=] {
        settings_.setValue("editor/smart-lists", smart->isChecked());
        settings_.setValue("editor/number-headings", numberTitles->isChecked());
        settings_.setValue("editor/auto-blank-after-paragraph", automatic->isChecked());
        settings_.setValue("editor/blank-before-title", before->isChecked());
        settings_.setValue("editor/blank-after-title", after->isChecked());
        settings_.setValue("editor/before-title-percent", beforeHeight->value());
        settings_.setValue("editor/after-title-percent", afterHeight->value());
        settings_.setValue("editor/blank-line-percent", blankHeight->value());
        settings_.setValue("editor/crumb-gap-percent", crumbGap->value());
        settings_.sync();
        if (changed) changed();
    };
    outer->addWidget(tabs);
    auto *family = new QFontComboBox(dialog);
    family->setObjectName("settingsFontFamily");
    family->setCurrentFont(manuscriptFont());
    form->addRow("Font &family", family);
    QObject::connect(family, &QFontComboBox::currentFontChanged, dialog, [this](const QFont &font) {
        set("font-family", font.family());
    });
    auto spin = [&](const QString &caption, const QString &key, int value, int low, int high) {
        auto *field = new QSpinBox(dialog);
        if (key == "font-size") field->setObjectName("settingsFontSize");
        field->setRange(low, high);
        field->setValue(value);
        form->addRow(caption, field);
        QObject::connect(field, &QSpinBox::valueChanged, dialog, [this, key](int n) { set(key, n); });
        return field;
    };
    spin("Font &size (points)", "font-size", manuscriptFont().pointSize(), 6, 96);
    auto* mono = new QFontComboBox(dialog);
    mono->setFontFilters(QFontComboBox::MonospacedFonts);
    mono->setCurrentFont(rawFont());
    form->addRow("Pretty Text font", mono);
    QObject::connect(mono, &QFontComboBox::currentFontChanged, dialog, [this](const QFont& font) {
        set("raw-family", font.family());
    });
    spin("Pretty Text size (points)", "raw-size", rawFont().pointSize(), 6, 96);
    auto *theme = new QComboBox(dialog);
    theme->addItem("Follow desktop", "desktop");
    theme->addItem("Light", "light");
    theme->addItem("Dark", "dark");
    theme->setCurrentIndex(qMax(0, theme->findData(settings_.value("editor/theme", "desktop"))));
    form->addRow("&Appearance", theme);
    QObject::connect(theme, &QComboBox::currentIndexChanged, dialog, [this, theme](int i) {
        set("theme", theme->itemData(i));
    });
    auto *columns = new QHBoxLayout;
    form->addRow(columns);
    auto group = [&](const QString &title) {
        auto *box = new QGroupBox(title, writing);
        auto *layout = new QVBoxLayout(box);
        layout->setAlignment(Qt::AlignTop);
        columns->addWidget(box, 1);
        return layout;
    };
    auto toggle = [&](QVBoxLayout *layout, const QString &caption, const QString &key) {
        auto *check = new QCheckBox(caption, writing);
        check->setChecked(enabled(key));
        layout->addWidget(check);
        QObject::connect(check, &QCheckBox::toggled, dialog, [this, key](bool on) { set(key, on); });
        return check;
    };
    auto *editing = group(QObject::tr("Editing"));
    toggle(editing, QObject::tr("Use smart &punctuation"), "smart-punctuation");
    toggle(editing, QObject::tr("Check American English &spelling"), "spell-check");
    toggle(editing, QObject::tr("&Copy deleted text to the clipboard"), "copy-deleted");
    auto *saving = group(QObject::tr("Saving and startup"));
    toggle(saving, QObject::tr("Make a &backup before editing"), "backup");
    auto *live = toggle(saving, QObject::tr("Save &live while typing"), "live-save");
    auto *intervalRow = new QWidget(writing);
    auto *intervalLayout = new QHBoxLayout(intervalRow);
    intervalLayout->setContentsMargins(live->style()->pixelMetric(QStyle::PM_IndicatorWidth) + 4, 0, 0, 0);
    auto *intervalLabel = new QLabel(QObject::tr("Save &interval (seconds)"));
    auto *interval = new QSpinBox;
    interval->setRange(1, INT_MAX);
    interval->setValue(saveDelay());
    interval->setObjectName("liveSaveInterval");
    intervalLabel->setBuddy(interval);
    intervalLayout->addWidget(intervalLabel);
    intervalLayout->addWidget(interval);
    intervalLayout->addStretch();
    saving->addWidget(intervalRow);
    intervalRow->setEnabled(live->isChecked());
    QObject::connect(live, &QCheckBox::toggled, intervalRow, &QWidget::setEnabled);
    QObject::connect(interval, &QSpinBox::valueChanged, dialog, [this](int n) { set("save-delay", n); });
    auto *intervalError = new QLabel(QObject::tr("Enter a whole number from 1 to 2,147,483,647 seconds."), writing);
    intervalError->setWordWrap(true);
    saving->addWidget(intervalError);
    intervalError->hide();
    toggle(saving, QObject::tr("&Restore open windows and tabs at startup"), "reopen-last");
    auto *secondsField = interval->findChild<QLineEdit *>();
    QObject::connect(secondsField, &QLineEdit::inputRejected, intervalError, &QWidget::show);
    QObject::connect(secondsField, &QLineEdit::textEdited, intervalError, [secondsField, intervalError] {
        intervalError->setVisible(!secondsField->hasAcceptableInput());
    });
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close | QDialogButtonBox::Ok |
                                         QDialogButtonBox::Apply | QDialogButtonBox::Cancel, dialog);
    outer->addWidget(buttons);
    auto switchButtons = [tabs, buttons, generic, crumb](int) {
        const bool spacing = tabs->currentWidget() == generic || tabs->currentWidget() == crumb;
        buttons->button(QDialogButtonBox::Close)->setVisible(!spacing);
        for (auto action : {QDialogButtonBox::Ok, QDialogButtonBox::Apply, QDialogButtonBox::Cancel})
            buttons->button(action)->setVisible(spacing);
        buttons->button(spacing ? QDialogButtonBox::Ok : QDialogButtonBox::Close)->setDefault(true);
    };
    QObject::connect(tabs, &QTabWidget::currentChanged, dialog, switchButtons);
    switchButtons(tabs->currentIndex());
    QObject::connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, dialog, applyModeSettings);
    QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, [applyModeSettings, dialog] {
        applyModeSettings();
        dialog->accept();
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    dialog->show();
}

void showShortcutHelp(QWidget *parent)
{
    if (auto *existing = parent->findChild<QDialog *>("shortcutHelp", Qt::FindDirectChildrenOnly)) {
        existing->raise();
        existing->activateWindow();
        return;
    }
    auto *dialog = new QDialog(parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName("shortcutHelp");
    dialog->setWindowTitle("Keyboard Shortcuts — Crumb Writer");
    auto *layout = new QVBoxLayout(dialog);
    auto *filter = new PromptLineEdit(dialog);
    filter->setPlaceholderText("Filter shortcuts");
    filter->setAccessibleName("Filter shortcuts");
    auto *list = new QTreeWidget(dialog);
    list->setObjectName("shortcutTable");
    list->setRootIsDecorated(false);
    list->setWordWrap(true);
    list->setHeaderLabels({"Context", "Keys", "Action"});
    list->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    for (const auto &row : shortcuts) {
        auto *item = new QTreeWidgetItem(list, {row.scope, row.keys, row.effect});
        item->setToolTip(2, item->text(2));
    }
    layout->addWidget(filter);
    layout->addWidget(list);
    QObject::connect(filter, &QLineEdit::textChanged, list, [list](const QString &query) {
        for (int i = 0; i < list->topLevelItemCount(); ++i) {
            auto *row = list->topLevelItem(i);
            row->setHidden(!(row->text(0) + " " + row->text(1) + " " + row->text(2))
                           .contains(query, Qt::CaseInsensitive));
        }
    });
    QObject::connect(filter, &QLineEdit::returnPressed, list, [list] {
        for (int i = 0; i < list->topLevelItemCount(); ++i) {
            if (!list->topLevelItem(i)->isHidden()) {
                list->setCurrentItem(list->topLevelItem(i));
                list->setFocus();
                return;
            }
        }
    });
    const QSize available = parent->screen()->availableGeometry().size();
    dialog->resize(QSize(780, 460).boundedTo(available * 0.85));
    dialog->show();
    filter->setFocus();
}
