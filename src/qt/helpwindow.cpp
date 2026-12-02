#include "mainwindow.h"
#include "preferences.h"

#include <QApplication>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QRegularExpression>
#include <QShortcut>
#include <QTextBrowser>
#include <QVBoxLayout>

namespace {
QString contents(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(file.readAll()) : QString();
}
void addTopic(QListWidget *list, const QString &name, const QString &text, bool markdown)
{
    auto *item = new QListWidgetItem(name, list);
    item->setData(Qt::UserRole, text);
    item->setData(Qt::UserRole + 1, markdown);
}
QStringList documentationFolders()
{
    const auto bin = QApplication::applicationDirPath();
    return {bin, bin + "/../Resources", bin + "/../share/doc/crumbwriter"};
}
void addLicenses(QListWidget *list)
{
    addTopic(list, QObject::tr("Credits and components"), contents(":/license/NOTICE.md"), true);
    addTopic(list, "Crumb Writer — The Unlicense", contents(":/license/LICENSE"), false);
    addTopic(list, "MyThes", contents(":/license/MyThes.txt"), false);
    addTopic(list, "Unicode", contents(":/license/Unicode.txt"), false);
    addTopic(list, "BSD first — CC0", contents(":/bsd-first/CC0"), false);
    for (const auto &folder : documentationFolders()) {
        const auto root = folder + "/third-party";
        QDirIterator files(root, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
        QStringList paths;
        while (files.hasNext()) paths.append(files.next());
        paths.sort(Qt::CaseInsensitive);
        for (const auto &path : paths) {
            auto *item = new QListWidgetItem(QDir(root).relativeFilePath(path), list);
            item->setData(Qt::UserRole + 2, path);
        }
    }
}
void addHelp(QListWidget *list)
{
    const auto readme = contents(":/help/README.md");
    const QRegularExpression heading("^#{1,6} (.+)$");
    bool fenced = false;
    QString title, body;
    for (const auto &line : readme.split(u'\n')) {
        if (line.startsWith("~~~") || line.startsWith("\x60\x60\x60")) fenced = !fenced;
        if (!fenced) {
            const auto match = heading.match(line);
            if (match.hasMatch()) {
                if (!title.isEmpty()) addTopic(list, title, body, true);
                title = match.captured(1);
                body.clear();
            }
        }
        body += line + u'\n';
    }
    if (!title.isEmpty()) addTopic(list, title, body, true);
}
void openSourceTopic(QListWidget *list, QLineEdit *search, const QString &link)
{
    const bool catalog = link == "data/symbols.tsv";
    const auto name = catalog ? QObject::tr("Unicode symbol catalog") : QObject::tr("Maintenance guide");
    search->clear();
    const auto matches = list->findItems(name, Qt::MatchExactly);
    if (!matches.isEmpty()) {
        list->setCurrentItem(matches.first());
        return;
    }
    QString path;
    if (catalog) {
        path = ":/symbols/catalog.tsv";
    } else {
        for (const auto &root : documentationFolders()) {
            const auto candidate = QDir(root).filePath(link);
            if (QFileInfo(candidate).isFile()) { path = candidate; break; }
        }
    }
    if (path.isEmpty()) {
        // A source-tree executable may be running before the manual is installed.
        QDesktopServices::openUrl(QUrl("https://github.com/AlfredoLlaquet/crumbwriter/blob/development/BETTER_AGENTS.md"));
        return;
    }
    addTopic(list, name, contents(path), !catalog);
    list->setCurrentRow(list->count() - 1);
}
}

void MainWindow::showHelp(bool licenses)
{
    const QString id = licenses ? "licenseBrowser" : "helpBrowser";
    if (auto *open = findChild<QDialog *>(id)) { open->show(); open->raise(); open->activateWindow(); return; }
    auto *dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName(id);
    dialog->setWindowTitle(licenses ? tr("Licenses and credits") : tr("Crumb Writer Help"));
    auto *layout = new QVBoxLayout(dialog);
    auto *search = new QLineEdit(dialog);
    search->setPlaceholderText(tr("Filter topics"));
    search->setAccessibleName(tr("Filter topics"));
    layout->addWidget(search);
    auto *row = new QHBoxLayout;
    auto *list = new QListWidget(dialog);
    list->setAccessibleName(tr("Contents"));
    row->addWidget(list, 1);
    auto *reader = new QTextBrowser(dialog);
    reader->setOpenLinks(false);
    reader->setAccessibleName(tr("Selected topic"));
    row->addWidget(reader, 3);
    layout->addLayout(row);
    connect(list, &QListWidget::currentItemChanged, reader, [reader](QListWidgetItem *item) {
        if (!item) { reader->clear(); return; }
        const auto path = item->data(Qt::UserRole + 2).toString();
        auto text = path.isEmpty() ? item->data(Qt::UserRole).toString() : contents(path);
        if (item->data(Qt::UserRole + 1).toBool()) reader->setMarkdown(text);
        else reader->setPlainText(text);
    });
    connect(search, &QLineEdit::textChanged, list, [list](const QString &query) {
        QListWidgetItem *first = nullptr;
        for (int i = 0; i < list->count(); ++i) {
            auto *item = list->item(i);
            item->setHidden(!item->text().contains(query, Qt::CaseInsensitive));
            if (!first && !item->isHidden()) first = item;
        }
        list->setCurrentItem(first);
    });
    connect(reader, &QTextBrowser::anchorClicked, this, [this, list, search](const QUrl &url) {
        if (url.isRelative() && url.path().isEmpty() && url.hasFragment()) {
            search->clear();
            for (int i = 0; i < list->count(); ++i) {
                auto slug = list->item(i)->text().toLower().remove(QRegularExpression("[^\\p{L}\\d -]")).replace(u' ', u'-');
                if (slug == url.fragment()) { list->setCurrentRow(i); return; }
            }
        } else if (url.isRelative() && url.path() == "docs/Pretty-Text-Format.txt") {
            showFormatReference();
        } else if (url.isRelative() && (url.path() == "data/symbols.tsv" || url.path() == "BETTER_AGENTS.md")) {
            openSourceTopic(list, search, url.path());
        } else if (url.isRelative() && (url.path() == "LICENSE" || url.path() == "NOTICE.md")) {
            showHelp(true);
            if (auto *licenses = findChild<QDialog *>("licenseBrowser")) {
                licenses->findChild<QLineEdit *>()->clear();
                licenses->findChild<QListWidget *>()->setCurrentRow(url.path() == "LICENSE" ? 1 : 0);
            }
        } else if (url.scheme() == "https" || url.scheme() == "http") QDesktopServices::openUrl(url);
    });
    if (licenses) addLicenses(list); else addHelp(list);
    list->setCurrentRow(0);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    layout->addWidget(buttons);
    dialog->resize(840, 580);
    dialog->show();
}

void MainWindow::showFormatReference()
{
    if (auto *existing = findChild<QDialog *>("prettyTextReference")) {
        existing->show();
        existing->raise();
        existing->activateWindow();
        return;
    }
    auto *dialog = new QDialog(this);
    dialog->setObjectName("prettyTextReference");
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Pretty Text Format Specification"));
    auto *layout = new QVBoxLayout(dialog);
    auto *find = new QLineEdit(dialog);
    find->setAccessibleName(tr("Find in the specification"));
    find->setPlaceholderText(tr("Find in the specification"));
    layout->addWidget(find);
    auto *reader = new QTextBrowser(dialog);
    reader->setAccessibleName(tr("Pretty Text format reference"));
    reader->setReadOnly(true);
    reader->setFont(prefs_.rawFont());
    reader->setLineWrapMode(QTextEdit::WidgetWidth);
    reader->setPlainText(contents(":/help/Pretty-Text-Format.txt"));
    layout->addWidget(reader);
    const auto search = [find, reader](bool previous) {
        if (find->text().isEmpty()) return;
        const auto flags = previous ? QTextDocument::FindBackward : QTextDocument::FindFlags();
        if (!reader->find(find->text(), flags)) {
            const auto saved = reader->textCursor();
            reader->moveCursor(previous ? QTextCursor::End : QTextCursor::Start);
            if (!reader->find(find->text(), flags)) reader->setTextCursor(saved);
        }
    };
    connect(find, &QLineEdit::returnPressed, reader, [search] { search(false); });
    auto *next = new QShortcut(QKeySequence(Qt::Key_F3), dialog);
    auto *previous = new QShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F3), dialog);
    connect(next, &QShortcut::activated, reader, [search] { search(false); });
    connect(previous, &QShortcut::activated, reader, [search] { search(true); });
    auto *shortcut = new QShortcut(QKeySequence::Find, dialog);
    connect(shortcut, &QShortcut::activated, find, [find] {
        find->setFocus();
        find->selectAll();
    });
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    buttons->button(QDialogButtonBox::Close)->setAutoDefault(false);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    layout->addWidget(buttons);
    dialog->resize(720, 600);
    reader->setFocus();
    dialog->show();
}
