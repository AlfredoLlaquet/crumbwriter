#include "documentformats.h"
#include "formattables.h"
#include <QTextBoundaryFinder>
#include "manuscripteditor.h"

#include <QAbstractTextDocumentLayout>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QPdfWriter>
#include <QProcess>
#include <QRawFont>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include <QTextDocument>
#include <QtEndian>
#include <glib.h>

namespace DocumentFormats {
namespace {
QByteArray convert(const QByteArray &input, const QByteArray &from, const QByteArray &to, QString *error)
{
    GError *failure = nullptr;
    gsize size = 0;
    char *result = g_convert(input.constData(), input.size(), to.constData(), from.constData(), nullptr, &size, &failure);
    if (!result) {
        *error = QObject::tr("Cannot convert %1 to %2. %3").arg(QString::fromLatin1(from), QString::fromLatin1(to),
                                                                QString::fromUtf8(failure->message));
        g_error_free(failure);
        return {};
    }
    QByteArray bytes(result, size);
    g_free(result);
    return bytes;
}

QString fixedWidth(const QString &text, int width, bool generic)
{
    static const QRegularExpression afterPeriod(QStringLiteral(R"(\. (?! ))"));
    QStringList output;
    const auto lines = text.split(u'\n');
    for (int i = 0; i < lines.size(); ++i) {
        QString paragraph = lines[i];
        if (generic && PrettyTable::isOpening(paragraph)) {
            if (const auto grid = PrettyTable::parse(lines, i)) {
                output.append(grid->layout.lines);
                i += int(grid->layout.lines.size()) - 1;
                continue;
            }
        }
        paragraph.replace(afterPeriod, QStringLiteral(".  "));
        int start = 0, column = 0, lastSpace = -1;
        QTextBoundaryFinder glyphs(QTextBoundaryFinder::Grapheme, paragraph);
        int pos = 0;
        while (pos < paragraph.size()) {
            const int next = int(glyphs.toNextBoundary());
            const QStringView glyph = QStringView(paragraph).mid(pos, next - pos);
            const int cells = displayColumns(glyph, column);
            if (column > 0 && column + cells > width) {
                const bool atSpace = glyph == u" ";
                const int split = atSpace ? pos : lastSpace > start ? lastSpace : pos;
                output << paragraph.mid(start, split - start).trimmed();
                start = split;
                while (start < paragraph.size() && paragraph[start] == u' ')
                    ++start;
                pos = start;
                glyphs.setPosition(pos);
                column = 0;
                lastSpace = -1;
                continue;
            }
            if (glyph == u" ")
                lastSpace = pos;
            pos = next;
            column += cells;
        }
        if (start < paragraph.size() || paragraph.isEmpty())
            output << paragraph.mid(start);
    }
    return output.join(u'\n');
}

QString signatureEncoding(const QByteArray& bytes)
{
    for (const auto& pair : {std::pair{"fffe0000", "UTF-32LE"}, {"0000feff", "UTF-32BE"},
             {"fffe", "UTF-16LE"}, {"feff", "UTF-16BE"}, {"efbbbf", "UTF-8"}})
        if (bytes.startsWith(QByteArray::fromHex(pair.first)))
            return QString::fromLatin1(pair.second);
    return {};
}

QString decodeHtml(const QByteArray& bytes, QString* error)
{
    auto encoding = signatureEncoding(bytes);
    if (encoding.isEmpty()) {
        // Both <meta charset> and the older Content-Type declaration name
        // actual iconv encodings, including code pages outside Qt's codecs.
        static const QRegularExpression meta(
            QStringLiteral(R"(<meta\b[^>]*?\bcharset\s*=\s*['"]?\s*([a-z0-9._:-]+))"),
            QRegularExpression::CaseInsensitiveOption);
        encoding = meta.match(QString::fromLatin1(bytes.left(16384))).captured(1);
    }
    if (!encoding.isEmpty())
        return decode(bytes, encoding, error);
    const auto utf8 = decode(bytes, "UTF-8", error);
    return error->isEmpty() ? utf8 : decode(bytes, "Windows-1252", error);
}

bool canEmbed(const QFont &font)
{
    const auto table = QRawFont::fromFont(font).fontTable("OS/2");
    if (table.size() < 10) return true;
    // The PDF writer embeds subsets. Honor restricted, no-subset and bitmap-only flags.
    return !(qFromBigEndian<quint16>(table.constData() + 8) & (0x0002 | 0x0100 | 0x0200));
}
}

QString decode(const QByteArray &input, const QString &encoding, QString *error)
{
    error->clear();
    const auto utf8 = convert(input, encoding.toLatin1(), "UTF-8", error);
    if (!error->isEmpty())
        return {};
    if (utf8.contains('\0')) {
        *error = QObject::tr("The decoded text contains a NUL character. Choose a different encoding.");
        return {};
    }
    auto text = QString::fromUtf8(utf8);
    if (text.startsWith(QChar::ByteOrderMark))
        text.remove(0, 1);
    return text.replace("\r\n", "\n").replace(u'\r', u'\n');
}

TextInspection inspectText(const QByteArray& bytes)
{
    TextInspection result;
    result.format = Format::Text;
    result.encoding = QStringLiteral("UTF-8");
    if (bytes.startsWith("%PDF-"))
        result.format = Format::Pdf;
    else if (bytes.startsWith("{\\rtf"))
        result.format = Format::Rtf;
    else if (bytes.startsWith("PK") && bytes.contains("word/document.xml"))
        result.format = Format::Docx;
    else if (bytes.startsWith("PK") && bytes.contains("content.xml")
        && bytes.contains("application/vnd.oasis.opendocument.text"))
        result.format = Format::Odt;
    if (result.format != Format::Text)
        return result;

    const auto signature = signatureEncoding(bytes);
    if (!signature.isEmpty() && signature != "UTF-8") {
        result.encoding = signature;
        result.encodingReason = QObject::tr("The byte-order mark identifies %1.").arg(signature);
    }
    QString error;
    QString text = decode(bytes, result.encoding, &error);
    if (!error.isEmpty() && result.encodingReason.isEmpty()) {
        result.encodingReason = QObject::tr("The bytes are not valid UTF-8 manuscript text. Several encodings may fit; check the preview.");
        for (const auto* candidate : {"Windows-1252", "ISO-8859-1"}) {
            text = decode(bytes, QString::fromLatin1(candidate), &error);
            if (error.isEmpty()) {
                result.encoding = QString::fromLatin1(candidate);
                break;
            }
        }
    }
    if (error.isEmpty()) {
        static const QRegularExpression htmlStart(QStringLiteral(R"(^\s*(?:<!doctype\s+html\b|<html\b))"),
            QRegularExpression::CaseInsensitiveOption);
        if (htmlStart.match(text).hasMatch())
            result.format = Format::Html;
        else
            result.wrapColumns = wrapWidth(text);
    }
    return result;
}

#ifndef Q_OS_MACOS
QString fromPdf(const QString &path, QString *error)
{
    QProcess process;
#ifdef Q_OS_WIN
    const QString program = QCoreApplication::applicationDirPath() + "/crumbwriter-pdftext.exe";
    process.setWorkingDirectory(QCoreApplication::applicationDirPath());
    const QStringList arguments;
#else
    const QString program = QStandardPaths::findExecutable("pdftotext");
    const QStringList arguments{"-enc", "UTF-8", "-nopgbrk", "-", "-"};
#endif
    if (!QFileInfo::exists(program)) { *error = QObject::tr("The PDF text converter is unavailable."); return {}; }
    process.setStandardInputFile(QFileInfo(path).absoluteFilePath());
    process.start(program, arguments);
    if (!process.waitForStarted() || !process.waitForFinished(120000)) {
        *error = QObject::tr("Could not run the PDF converter. %1").arg(process.errorString());
        if (process.state() != QProcess::NotRunning) { process.kill(); process.waitForFinished(); }
        return {};
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode()) {
        const auto diagnostic = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
        *error = QObject::tr("PDF conversion failed (exit code %1). %2").arg(process.exitCode()).arg(diagnostic).trimmed();
        return {};
    }
    return QString::fromUtf8(process.readAllStandardOutput());
}
#endif

QString importFile(const QString &path, Format format, const TextOptions &options, QString *error)
{
    error->clear();
    if (format == Format::Docx || format == Format::Odt) return fromOffice(path, format == Format::Odt, error);
    if (format == Format::Pdf) {
        const auto text = fromPdf(path, error);
        if (text.trimmed().isEmpty() && error->isEmpty())
            *error = QObject::tr("This PDF has no extractable text. Image-only pages require OCR.");
        return text;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { *error = file.errorString(); return {}; }
    const auto bytes = file.readAll();
    if (format == Format::Rtf) return fromRtf(bytes, error);
    QTextDocument document;
    if (format == Format::Html) {
        const QString html = decodeHtml(bytes, error);
        if (!error->isEmpty()) return {};
        if (auto own = fromPrettyHtml(html))
            return *own;
        document.setDefaultStyleSheet(QStringLiteral("h1,h2,h3,h4,h5,h6 { font-weight:normal }"));
        document.setHtml(html);
    } else if (format == Format::Markdown) {
        const auto markdown = decode(bytes, options.encoding, error);
        if (!error->isEmpty()) return {};
        return fromMarkdown(markdown);
    } else {
        const auto text = decode(bytes, options.encoding, error);
        return importText(text, options.fixed || format == Format::FixedText);
    }
    return fromRichText(document, format == Format::Markdown);
}

bool exportFile(const QString &path, Format format, const TextOptions &options, ManuscriptEditor *editor, QString *error)
{
    error->clear();
    QSaveFile target(path);
    if (!target.open(QIODevice::WriteOnly)) { *error = target.errorString(); return false; }
    bool ok = true;
    if (format == Format::Text || format == Format::FixedText) {
        QString text = editor->manuscriptText();
        if (format == Format::FixedText) text = fixedWidth(text, qMax(1, options.columns), editor->model().isGeneric());
        const auto bytes = convert(text.toUtf8(), "UTF-8", options.encoding.toLatin1(), error);
        ok = error->isEmpty() && target.write(bytes) == bytes.size();
    } else {
        auto doc = formattedDocument(editor);
        switch (format) {
        case Format::Html: {
            const auto html = toHtml(*doc);
            ok = target.write(html) == html.size();
            break;
        }
        case Format::Markdown: {
            const auto bytes = tableMarkdown(*doc).toUtf8();
            ok = target.write(bytes) == bytes.size();
            break;
        }
        case Format::Docx: ok = writeDocx(&target, *doc, error); break;
        case Format::Odt: ok = writeOdt(&target, *doc, error); break;
        case Format::Pdf: {
            if (!canEmbed(doc->defaultFont())) {
                *error = QObject::tr("This font restricts embedding or subsetting. Select another font to export a PDF.");
                return false;
            }
            QPdfWriter pdf(&target);
            pdf.setCreator("Crumb Writer");
            pdf.setPageSize(QPageSize(QPageSize::A4));
            pdf.setPageMargins(QMarginsF(20, 20, 20, 20), QPageLayout::Millimeter);
            doc->documentLayout()->setPaintDevice(&pdf);
            doc->setPageSize(QSizeF(pdf.width(), pdf.height()));
            doc->print(&pdf);
            doc->documentLayout()->setPaintDevice(nullptr);
            break;
        }
        default: ok = false;
        }
    }
    if (ok && target.commit()) return true;
    if (error->isEmpty()) *error = QObject::tr("Could not export %1. %2").arg(path, target.errorString());
    return false;
}
}
