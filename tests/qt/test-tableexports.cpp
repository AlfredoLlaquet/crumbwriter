#include "documentformats.h"
#include "formattables.h"
#include "manuscripteditor.h"

#include <QApplication>
#include <QDomDocument>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextTable>
#include <cstdio>
#include <cstdlib>

namespace {
void require(bool ok, const QString &message)
{
    if (!ok) {
        std::fprintf(stderr, "%s\n", qPrintable(message));
        std::exit(1);
    }
}
QByteArray read(const QString &path)
{
    QFile file(path);
    require(file.open(QIODevice::ReadOnly), path);
    return file.readAll();
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    using namespace DocumentFormats;
    QTemporaryDir tmp;
    require(tmp.isValid(), "temporary export directory");
    const auto file = tmp.filePath("export");
    ManuscriptEditor editor;
    QString error;
    for (const auto border : {PrettyTable::Border::Fine, PrettyTable::Border::Thick,
                              PrettyTable::Border::Mixed, PrettyTable::Border::Double}) {
        auto table = PrettyTable::Table::create(2, 2, 32, border).value();
        table.setColumnWidth(0, 10);
        table.rows = {{"«Amber»", "A. Blue  "}, {"— «Label\nsecond»", "Mercury  "}};
        const auto grid = table.render().lines.join(u'\n');
        const auto text = QStringLiteral("Title\n") + grid + QStringLiteral("\nAfter");
        editor.loadText(text);
        QByteArray writingHtml;
        for (const bool raw : {false, true}) {
            editor.setShowManuscriptMarkup(raw);
            auto doc = formattedDocument(&editor);
            const auto body = documentElements(*doc);
            require(body.size() == 3 && body[1].table && body[0].paragraph.text() == "Title"
                    && body[2].paragraph.text() == "After", "native table in correct document order");
            const auto recreated = prettyTable(*body[1].table);
            require(recreated && recreated->widths == table.widths && recreated->rows == table.rows,
                    "real cells retain widths, emphasis, hard breaks and literal title markers");
            for (const auto format : {Format::Html, Format::Text, Format::FixedText, Format::Markdown, Format::Pdf}) {
                require(exportFile(file, format, {"UTF-8", 8}, &editor, &error), error);
                const auto bytes = read(file);
                if (format == Format::Text || format == Format::FixedText) {
                    require(bytes == text.toUtf8(), "plain/fixed-width export preserves exact grid despite 8-column prose wrap");
                } else if (format == Format::Html) {
                    QDomDocument html;
                    require(readFormattedXml(bytes, html), "parse exported HTML");
                    require(html.elementsByTagName("td").size() == 4 && html.elementsByTagName("strong").size() == 3
                            && html.elementsByTagName("h1").isEmpty(), "HTML has real cells and content emphasis");
                    require(importFile(file, format, {}, &error) == text, "import HTML geometry and visible text");
                    if (raw) require(bytes == writingHtml, "raw and formatted views produce identical HTML");
                    else writingHtml = bytes;
                    QByteArray changed = bytes;
                    changed.replace("Mercury", "Venus");
                    const auto external = fromPrettyHtml(QString::fromUtf8(changed));
                    require(external && external->contains("Venus") && !external->contains("Mercury"),
                            "external HTML changes come from live cells");
                } else if (format == Format::Markdown) {
                    require(bytes.contains(("```text\n" + grid + "\n```").toUtf8()), "Markdown contains fenced literal grid");
                    auto imported = importFile(file, format, {}, &error);
                    require(imported == text, "Markdown grid round trip: [" + imported + "]");
                } else {
                    require(bytes.startsWith("%PDF-") && bytes.contains("%%EOF"), "complete PDF");
                    const auto pdfText = QStandardPaths::findExecutable("pdftotext");
                    if (!pdfText.isEmpty()) {
                        QProcess extract;
                        extract.start(pdfText, {"-layout", file, "-"});
                        require(extract.waitForFinished(30000) && extract.exitCode() == 0, "extract the drawn PDF grid");
                        const auto printed = extract.readAllStandardOutput();
                        require(printed.contains("Amber") && printed.contains("Mercury") && printed.contains("second"),
                                "PDF contains text in each column and on successive lines");
                    }
                }
            }
        }
        // Adjacent tables and genuine leading/trailing empty paragraphs are
        // distinguishable from the empty root blocks required by QTextDocument.
        editor.setShowManuscriptMarkup(false);
        for (const auto &source : {grid, grid + "\n" + grid, "\n" + grid + "\n", grid + "\n\n" + grid}) {
            editor.loadText(source);
            const auto roundtrip = fromPrettyHtml(QString::fromUtf8(toHtml(*formattedDocument(&editor))));
            require(roundtrip && *roundtrip == source, "preserve real empty paragraphs around HTML tables");
        }
    }
    auto withEmoji = PrettyTable::Table::create(1, 1, 5, PrettyTable::Border::Fine).value();
    withEmoji.rows[0][0] = "A";
    editor.loadText(withEmoji.render().lines.join(u'\n'));
    auto html = toHtml(*formattedDocument(&editor));
    html.replace(">A</p>", QByteArray(">") + QStringLiteral("🔴").toUtf8() + "</p>");
    const auto wider = fromPrettyHtml(QString::fromUtf8(html));
    const auto emojiTable = wider ? PrettyTable::parse(wider->split(u'\n')) : std::nullopt;
    require(emojiTable && emojiTable->table.widths[0] == 2 && emojiTable->table.rows[0][0] == QStringLiteral("🔴"),
            "reimport widens a formerly one-character cell when an external editor inserts an emoji");
    editor.loadText(QStringLiteral("│ ordinary prose with a stroke"));
    require(exportFile(file, Format::FixedText, {"UTF-8", 10}, &editor, &error), error);
    require(read(file).contains('\n'), "a lone grid character leaves fixed-width prose wrapping in effect");
    require(importText(QStringLiteral("│ ordinary prose\ncontinues here"), true)
            == QStringLiteral("│ ordinary prose continues here"), "an unrecognized grid is imported as prose");
    std::puts("Table exports retain editable HTML cells, printable PDF borders, and literal text and Markdown grids.");
}
