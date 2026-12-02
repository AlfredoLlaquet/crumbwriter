#include <QCheckBox>
#include <QMessageBox>
#include "mainwindow.h"
#include "documentformats.h"
#include "documentstore.h"
#include "manuscripteditor.h"
#include "manuscriptpath.h"
#include "manuscriptsession.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>

namespace {
using DocumentFormats::Format;
struct Choice { Format format; const char *label; const char *suffix; bool output; };
const Choice choices[] = {
    {Format::Docx, "Word document (*.docx)", "docx", true},
    {Format::Odt, "OpenDocument text (*.odt)", "odt", true},
    {Format::Pdf, "PDF document (*.pdf)", "pdf", true},
    {Format::Html, "HTML document (*.html *.htm)", "html", true},
    {Format::Markdown, "Markdown (*.md *.markdown)", "md", false},
    {Format::Rtf, "Rich Text Format (*.rtf)", "rtf", false},
    {Format::Text, "Plain text (*.txt)", "txt", true},
    {Format::FixedText, "Fixed-width text (*.txt)", "txt", true}
};

const Choice *chooseFile(QWidget *owner, bool saving, QString *path, bool* inferFormat = nullptr)
{
    QFileDialog picker(owner, saving ? QObject::tr("Export a copy") : QObject::tr("Import a document"));
    picker.setAcceptMode(saving ? QFileDialog::AcceptSave : QFileDialog::AcceptOpen);
    picker.setFileMode(saving ? QFileDialog::AnyFile : QFileDialog::ExistingFile);
    QStringList filters;
    if (!saving) filters << QObject::tr("Supported documents (*.docx *.odt *.pdf *.html *.htm *.md *.markdown *.rtf *.txt)");
    for (const auto &choice : choices) if (!saving || choice.output) filters << choice.label;
    if (!saving) filters << QObject::tr("All files (*)");
    picker.setNameFilters(filters);
    if (saving) {
        picker.setDefaultSuffix(choices[0].suffix);
        QObject::connect(&picker, &QFileDialog::filterSelected, &picker, [&picker](const QString &filter) {
            for (const auto &entry : choices) if (filter == entry.label) picker.setDefaultSuffix(entry.suffix);
        });
    }
    if (picker.exec() != QDialog::Accepted || picker.selectedFiles().isEmpty()) return nullptr;
    *path = picker.selectedFiles().first();
    for (const auto &choice : choices) if (picker.selectedNameFilter() == choice.label) return &choice;
    if (inferFormat) *inferFormat = true;
    const auto suffix = QFileInfo(*path).suffix().toLower();
    if (!suffix.isEmpty()) for (const auto &choice : choices) {
        if (QString::fromLatin1(choice.label).contains("*." + suffix + ")") ||
            QString::fromLatin1(choice.label).contains("*." + suffix + " ")) return &choice;
    }
    return &choices[6];
}

enum class Conversion { Import, Open, Export };

bool textOptions(QWidget* parent, const QByteArray& bytes, Conversion mode,
    DocumentFormats::TextOptions& options, const DocumentFormats::TextInspection& inspection = {})
{
    const bool reading = mode != Conversion::Export;
    QDialog dialog(parent);
    dialog.setWindowTitle(mode == Conversion::Open ? QObject::tr("Open as text") : QObject::tr("Text conversion"));
    auto* form = new QFormLayout(&dialog);
    auto* encoding = new QComboBox(&dialog);
    encoding->setObjectName("textEncoding");
    encoding->setEditable(true);
    encoding->addItems({"UTF-8", "UTF-16", "UTF-16LE", "UTF-16BE", "UTF-32", "UTF-32LE", "UTF-32BE",
        "Windows-1252", "ISO-8859-1", "ISO-8859-15", "Windows-1250", "Windows-1251", "MacRoman",
        "CP437", "CP850", "Shift_JIS"});
    encoding->setCurrentText(inspection.encoding.isEmpty() ? options.encoding : inspection.encoding);
    form->addRow(QObject::tr("Encoding"), encoding);
    if (!inspection.encodingReason.isEmpty() || mode == Conversion::Open) {
        auto explanation = inspection.encodingReason;
        if (mode == Conversion::Open)
            explanation += QObject::tr(" Opening preserves the physical lines. Subsequent saves, including live saves after edits, write UTF-8.");
        auto* label = new QLabel(explanation.trimmed(), &dialog);
        label->setWordWrap(true);
        form->addRow(label);
    }
    auto* join = new QCheckBox(QObject::tr("Fixed cols."), &dialog);
    join->setChecked(options.fixed);
    if (mode == Conversion::Import) form->addRow(join);
    else join->hide();
    auto* columns = new QSpinBox(&dialog);
    columns->setRange(1, 10000);
    columns->setValue(options.columns);
    if (mode == Conversion::Export && options.fixed) form->addRow(QObject::tr("Columns"), columns);
    else columns->hide();
    auto* preview = new QPlainTextEdit(&dialog);
    preview->setObjectName("textPreview");
    preview->setReadOnly(true);
    if (reading) form->addRow(QObject::tr("Preview"), preview);
    else preview->hide();
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    QString decoded, error;
    auto updatePreview = [&] {
        if (reading) {
            const QString sample = decoded.left(32768);
            preview->setPlainText(error.isEmpty()
                ? (mode == Conversion::Open ? sample : DocumentFormats::importText(sample, join->isChecked())).left(16384)
                : error);
        }
        buttons->button(QDialogButtonBox::Ok)->setEnabled(error.isEmpty() && !encoding->currentText().isEmpty());
    };
    auto updateEncoding = [&] {
        if (reading)
            decoded = DocumentFormats::decode(bytes, encoding->currentText(), &error);
        updatePreview();
    };
    QObject::connect(join, &QCheckBox::toggled, &dialog, updatePreview);
    QObject::connect(encoding, &QComboBox::currentTextChanged, &dialog, updateEncoding);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    updateEncoding();
    if (dialog.exec() != QDialog::Accepted)
        return false;
    options.encoding = encoding->currentText();
    options.columns = columns->value();
    options.fixed = join->isChecked();
    return true;
}
}

bool DocumentFormats::chooseDecoder(QWidget* parent, const QByteArray& bytes,
    const TextInspection& inspection, QString* encoding)
{
    TextOptions options;
    if (!textOptions(parent, bytes, Conversion::Open, options, inspection))
        return false;
    *encoding = options.encoding;
    return true;
}

void MainWindow::importDocument()
{
    QString source, error;
    bool inferFormat = false;
    const auto* choice = chooseFile(this, false, &source, &inferFormat);
    if (!choice) return;
    const auto activity = showActivity(tr("Importing %1…").arg(QFileInfo(source).fileName()));
    DocumentFormats::TextOptions options;
    QString text;
    auto format = choice->format;
    if (format == Format::Text || format == Format::FixedText) {
        QFile file(source);
        if (!file.open(QIODevice::ReadOnly)) { showNotice(file.errorString()); return; }
        const auto bytes = file.readAll();
        const auto inspection = DocumentFormats::inspectText(bytes);
        if (inferFormat && inspection.format != Format::Text) {
            text = DocumentFormats::importFile(source, inspection.format, options, &error);
        } else {
            options.fixed = format == Format::FixedText || inspection.wrapColumns > 0;
            if (!textOptions(this, bytes, Conversion::Import, options, inspection))
                return;
            text = DocumentFormats::importText(DocumentFormats::decode(bytes, options.encoding, &error), options.fixed);
        }
    } else {
        text = DocumentFormats::importFile(source, format, options, &error);
    }
    if (!error.isEmpty()) { showNotice(error); return; }
    newTab();
    editor()->loadText(text);
    active_->store_->markEdited();
    editor()->jumpTo(0);
    showNotice(tr("Imported %1 into a new manuscript.").arg(QFileInfo(source).fileName()));
}

void MainWindow::exportDocument()
{
    QString destination, error;
    const auto *choice = chooseFile(this, true, &destination);
    if (!choice) return;
    if (findOpen(destination)) { showNotice(tr("Choose a destination separate from your open manuscripts.")); return; }
    DocumentFormats::TextOptions options;
    options.fixed = choice->format == Format::FixedText;
    if ((choice->format == Format::Text || options.fixed) && !textOptions(this, {}, Conversion::Export, options))
        return;
    const auto activity = showActivity(tr("Exporting %1…").arg(QFileInfo(destination).fileName()));
    editor()->finishTyping();
    if (!DocumentFormats::exportFile(destination, choice->format, options, editor(), &error)) showNotice(error);
    else showNotice(tr("Exported %1.").arg(destination));
}

bool MainWindow::offerTextImport(const QString& path, bool& handled)
{
    handled = false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const auto bytes = file.readAll();
    const auto inspection = DocumentFormats::inspectText(bytes);
    if (inspection.format == Format::Text && inspection.encodingReason.isEmpty() && !inspection.wrapColumns)
        return true;
    QStringList why;
    if (inspection.format != Format::Text) {
        for (const auto& entry : choices)
            if (entry.format == inspection.format) {
                why << tr("The file contains a %1 document. Import can read its formatted contents.")
                    .arg(QString::fromLatin1(entry.suffix).toUpper());
                break;
            }
    }
    if (!inspection.encodingReason.isEmpty())
        why << inspection.encodingReason;
    if (inspection.wrapColumns)
        why << tr("Most prose lines wrap near %1 columns. Import can join them into paragraphs.").arg(inspection.wrapColumns);
    QMessageBox box(QMessageBox::Question, tr("Open or import?"), why.join(u' '), QMessageBox::Cancel, this);
    auto* import = box.addButton(tr("Import…"), QMessageBox::AcceptRole);
    auto* open = box.addButton(tr("Open as text"), QMessageBox::ActionRole);
    box.setDefaultButton(import);
    box.exec();
    if (box.clickedButton() == open) {
        if (inspection.encodingReason.isEmpty() && inspection.format == Format::Text)
            return true;
        handled = true;
        QString encoding;
        if (!DocumentFormats::chooseDecoder(this, bytes, inspection, &encoding))
            return false;
        return openDocumentInTab(path, false, 1, encoding);
    }
    handled = true;
    if (box.clickedButton() != import)
        return false;
    const auto activity = showActivity(tr("Importing %1…").arg(QFileInfo(path).fileName()));
    DocumentFormats::TextOptions options;
    QString prose, error;
    if (inspection.format == Format::Text) {
        options.fixed = inspection.wrapColumns > 0;
        if (!textOptions(this, bytes, Conversion::Import, options, inspection))
            return false;
        prose = DocumentFormats::importText(DocumentFormats::decode(bytes, options.encoding, &error), options.fixed);
    } else {
        prose = DocumentFormats::importFile(path, inspection.format, options, &error);
    }
    if (!error.isEmpty()) { showNotice(error); return false; }
    newTab();
    editor()->loadText(prose);
    active_->store_->markEdited();
    editor()->jumpTo(0);
    showNotice(tr("Imported %1 into a new manuscript.").arg(QFileInfo(path).fileName()));
    return true;
}
