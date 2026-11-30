#include "documentformats.h"
#include "mainwindow.h"
#include "manuscripteditor.h"
#include "preferences.h"
#include "prettytext.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTimer>
#include <archive.h>
#include <archive_entry.h>
#include <cstdio>
#include <cstdlib>

namespace {
void require(bool ok, const QString& why)
{
    if (!ok) {
        std::fprintf(stderr, "%s\n", qPrintable(why));
        std::exit(1);
    }
}
void same(const QString& actual, const QString& expected, const QString& why)
{
    require(actual == expected, QStringLiteral("%1\nExpected: [%2]\nActual: [%3]").arg(why, expected, actual));
}
void put(const QString& path, const QByteArray& data)
{
    QFile f(path);
    require(f.open(QIODevice::WriteOnly) && f.write(data) == data.size(), path);
}
QByteArray read(const QString& path)
{
    QFile f(path);
    require(f.open(QIODevice::ReadOnly), path);
    return f.readAll();
}
QByteArray utf16(const QString& text)
{
    QByteArray bytes = QByteArray::fromHex("fffe");
    for (QChar ch : text) {
        bytes.append(char(ch.unicode()));
        bytes.append(char(ch.unicode() >> 8));
    }
    return bytes;
}
void detection()
{
    using namespace DocumentFormats;
    const QString wrapped = QString("one ").repeated(17) + "wind"; // 72 display columns.
    QStringList lines;
    for (int i = 0; i < 8; ++i) lines << QString("Short %1.").arg(i);
    for (int i = 0; i < 18; ++i) lines << wrapped;
    const auto full = lines.join(u'\n');
    require(wrapWidth(full) == 72, "18 of 26 lines trigger the 72-column offer");
    lines.clear();
    for (int i = 0; i < 13; ++i) lines << QString("a").repeated(130 + i * 12);
    lines << QString();
    for (int i = 0; i < 13; ++i) lines << wrapped;
    require(!wrapWidth(lines.join(u'\n')), "a tie does not trigger an offer");
    require(!wrapWidth("Apples\nOrange\nCherry\nGrapes\nMelons"), "short label list opens normally");
    const auto bom = inspectText(utf16(full));
    require(bom.encoding == "UTF-16LE" && !bom.encodingReason.isEmpty() && bom.wrapColumns == 72,
        "encoding is identified before counting fixed columns");
    const auto codepage = inspectText(QByteArray("Caf\xe9", 4));
    require(codepage.encoding == "Windows-1252" && !codepage.encodingReason.isEmpty(), "non-UTF8 has a working candidate");
    require(inspectText("Plain ASCII.").encodingReason.isEmpty(), "ASCII is directly readable");
    require(inspectText(QByteArray::fromHex("efbbbf") + "One\r\nTwo\r").encodingReason.isEmpty(), "ordinary UTF-8 BOM and line endings");
    require(inspectText(QByteArray::fromHex("0000feff00000041")).encoding == "UTF-32BE", "big-endian UTF-32 signature");
    require(displayColumns(QStringLiteral("a\t界e\u0301")) == 11, "tab stops, wide characters and combining marks");
    QString error;
    decode(QByteArray::fromHex("c3"), "UTF-8", &error);
    require(!error.isEmpty(), "a truncated UTF-8 sequence fails cleanly");
    same(decode("readable", "UTF-8", &error), "readable", "valid decode after trying an incompatible codec");
    require(error.isEmpty(), "successful decoding clears the previous failure");
    const QString source = QStringLiteral("  First   \n  printed-\nwrap.  \n\nNight Ferry\n----------\nThe boat\nwas empty.\n\n"
        "Uncertain\n=~-__\nTail\n") + PrettyText::rule() + "\nCrumb 2: Tide: Test.";
    same(importText(source, true), QStringLiteral("  First printed- wrap.  \n\n— Night Ferry\nThe boat was empty.\n\n"
        "Uncertain\n=~-__\nTail\n") + PrettyText::rule() + "\nCrumb 2: Tide: Test.",
        "fixed-column import preserves ambiguous separators, real rules, records and padding outside joins");
}

void archiveWith(const QString& path, const QByteArray& part, const QByteArray& xml)
{
    archive* zip = archive_write_new();
    archive_write_set_format_zip(zip);
    require(archive_write_open_filename(zip, QFile::encodeName(path).constData()) == ARCHIVE_OK, "create Office input");
    archive_entry* entry = archive_entry_new();
    archive_entry_set_pathname(entry, part.constData());
    archive_entry_set_filetype(entry, AE_IFREG);
    archive_entry_set_size(entry, xml.size());
    require(archive_write_header(zip, entry) == ARCHIVE_OK && archive_write_data(zip, xml.constData(), xml.size()) == xml.size(),
        "write Office input");
    archive_entry_free(entry);
    require(archive_write_close(zip) == ARCHIVE_OK, "finish Office input");
    archive_write_free(zip);
}

void formats(const QTemporaryDir& tmp)
{
    using namespace DocumentFormats;
    ManuscriptEditor editor;
    QString error;
    const auto raw = QStringLiteral("━ Book\n— A «bold» heading\n\t«one» ‹two›.  \n") +
        PrettyText::rule() + "\n" + PrettyText::rule() + "\n\n";
    editor.loadText(raw);
    editor.setShowManuscriptMarkup(true);
    const auto dest = tmp.filePath("export");
    require(exportFile(dest, Format::Text, {}, &editor, &error), error);
    require(read(dest) == raw.toUtf8(), "plain export retains literal tabs, spacing, rules and final paragraphs");
    editor.loadText("No final LF");
    require(exportFile(dest, Format::Text, {}, &editor, &error), error);
    require(read(dest) == "No final LF", "plain export preserves an unterminated final paragraph");
    editor.loadText(QStringLiteral("甲乙丙丁戊"));
    require(exportFile(dest, Format::FixedText, {"UTF-8",4}, &editor, &error), error);
    same(QString::fromUtf8(read(dest)), QStringLiteral("甲乙\n丙丁\n戊"), "fixed export counts display columns");
    for (auto kind : {Format::Docx, Format::Odt, Format::Html}) {
        for (const QString& text : {raw, QStringLiteral("Crumbs // Crumb 1: Genre #1: A «bold» and ‹italic›.\nCrumb 2: Night: ‹Again›.")}) {
            editor.loadText(text);
            require(exportFile(dest, kind, {}, &editor, &error), error);
            same(importFile(dest, kind, {}, &error), text, "export from raw view, then reimport words, whitespace and explicit emphasis");
            require(error.isEmpty(), error);
        }
    }
    put(dest, "<h1>One <b>two</b> <i>three</i></h1><p>Body</p>");
    same(importFile(dest, Format::Html, {}, &error), QStringLiteral("— One «two» ‹three›\nBody"), "external HTML heading and explicit bold");
    put(dest, QByteArray("<html><head><meta charset='Windows-1252'></head><body><p>Caf") +
        char(0xe9) + "</p></body></html>");
    same(importFile(dest, Format::Html, {}, &error), QStringLiteral("Café"), "HTML honors its declared legacy encoding");
    put(dest, "# One **two** *three*\n\nBody");
    same(importFile(dest, Format::Markdown, {}, &error), QStringLiteral("— One «two» ‹three›\nBody"), "Markdown heading and explicit bold");
    put(dest, R"({\rtf1 Plain {\b bold {\i both}}.})");
    same(importFile(dest, Format::Rtf, {}, &error), QStringLiteral("Plain «bold ‹both›»."), "RTF nested formatting");
    archiveWith(dest, "word/document.xml", R"(<w:document xmlns:w="urn:test"><w:body><w:p><w:pPr><w:pBdr>
        <w:bottom w:val="single"/></w:pBdr></w:pPr><w:r><w:t>Bordered prose</w:t></w:r></w:p>
        <w:p><w:pPr><w:pBdr><w:bottom w:val="single"/></w:pBdr></w:pPr></w:p></w:body></w:document>)");
    same(importFile(dest, Format::Docx, {}, &error), "Bordered prose\n"+PrettyText::rule(), "paragraph border never consumes prose");
}

void openDialog(const QTemporaryDir& tmp)
{
    Preferences prefs(tmp.filePath("settings.ini"));
    MainWindow window(prefs);
    const QString path = tmp.filePath("encoded.txt");
    const QString source = QStringLiteral("Café\n====\n  Left  \nright\n");
    const auto original = utf16(source);
    put(path, original);
    const auto choose = [](const QString& action, std::function<void(QDialog*)> preview = {}) {
        QTimer::singleShot(0, [=]{
            auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            require(box, "open should explain alternatives");
            if (preview)
                QTimer::singleShot(0, [=]{
                    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                    require(dialog, "open should show a decoder preview");
                    preview(dialog);
                });
            for (auto* button : box->buttons())
                if (button->text().remove(u'&') == action) { button->click(); return; }
            require(false, "missing open choice: "+action);
        });
    };
    const int initialTabs = window.tabCount();
    choose("Cancel");
    require(!window.openDocumentInTab(path) && window.tabCount() == initialTabs, "cancel leaves workspace untouched");
    choose(QStringLiteral("Import…"), [&](QDialog* preview) {
        auto* display = preview->findChild<QPlainTextEdit*>("textPreview");
        auto* join = preview->findChild<QCheckBox*>();
        require(display && join && !join->isHidden(), "import offers fixed columns beside its preview");
        join->setChecked(true);
        same(display->toPlainText(), QStringLiteral("━ Café\n  Left right\n"), "preview shows joined paragraphs and converted heading");
        preview->accept();
    });
    require(window.openDocumentInTab(path) && window.path().isEmpty(), "import creates an untitled manuscript");
    same(window.editor()->manuscriptText(), QStringLiteral("━ Café\n  Left right\n"), "import matches its preview");
    choose("Open as text", [&](QDialog* preview) {
        auto* display = preview->findChild<QPlainTextEdit*>("textPreview");
        require(display, "literal preview is visible");
        same(display->toPlainText(), source, "Open as text shows exact lines including underline");
        preview->accept();
    });
    require(window.openDocumentInTab(path) && window.path() == path, "open keeps the original manuscript path");
    same(window.editor()->manuscriptText(), source, "open preserves source lines");
    require(read(path) == original, "all open/import decisions preserve the original bytes until an edit is saved");

    const auto legacy = tmp.filePath("legacy-encoded.txt");
    const auto oldBytes = utf16(QStringLiteral("Café\r\n=\r\nAt «night»."));
    put(legacy, oldBytes);
    put(legacy + ".bookmarks", R"({"version":1,"bookmarks":[]})");
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        require(dialog && !qobject_cast<QMessageBox*>(dialog), "legacy files request a decoder, not a fresh import");
        auto* display = dialog->findChild<QPlainTextEdit*>("textPreview");
        require(display && display->toPlainText().startsWith(QStringLiteral("Café\n=")), "preview decodes before legacy translation");
        dialog->accept();
    });
    require(window.openDocumentInTab(legacy), "open encoded legacy file");
    same(window.editor()->manuscriptText(), QStringLiteral("━ Café\nAt ‹night›."), "legacy matching runs on decoded source");
    require(read(legacy) == oldBytes && !QFile::exists(legacy + ".fmt"), "inspection does not commit a legacy conversion");
}
}

int main(int argc, char** argv)
{
    QTemporaryDir tmp;
    qputenv("XDG_DATA_HOME", QFile::encodeName(tmp.filePath("data")));
    QApplication app(argc, argv);
    require(tmp.isValid(), "temporary directory");
    detection();
    formats(tmp);
    openDialog(tmp);
    return 0;
}
