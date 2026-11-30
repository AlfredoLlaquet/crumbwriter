#include <QFile>
#include <QGroupBox>
#include <QLockFile>
#include <QSignalBlocker>
#include <QGridLayout>
#include <QSpinBox>
#include "formatcompanion.h"
#include "manuscriptoptions.h"
#include "backupcomparison.h"
#include "documentstore.h"
#include "guillemetmarkup.h"
#include "genericparagraph.h"
#include <QTextBlock>
#include "manuscripteditor.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace {
const QByteArray literalQuotesKey("literal-guillemets");

QString documentLabel(const DocumentStore *store)
{
    return QObject::tr("Generic mode settings for %1").arg(store->path().isEmpty()
             ? QObject::tr("this untitled manuscript") : QFileInfo(store->path()).fileName());
}

QByteArray keyOf(const QByteArray &line)
{
    const auto equals = line.indexOf('=');
    return equals < 0 ? QByteArray() : line.left(equals).trimmed();
}

bool enabled(const QByteArray &bytes, const QByteArray &key)
{
    bool result = false;
    for (const QByteArray &line : bytes.split('\n'))
        if (keyOf(line) == key)
            result = line.mid(line.indexOf('=') + 1).trimmed() == "true";
    return result;
}

QByteArray setFlag(const QByteArray &original, const QByteArray &key, bool value)
{
    if (enabled(original, key) == value) return original;
    auto lines = original.split('\n');
    if (original.isEmpty()) lines.clear();
    const QByteArray entry = key + '=' + (value ? "true" : "false");
    bool found = false;
    for (auto &line : lines) {
        if (keyOf(line) != key) continue;
        line = entry;
        found = true;
    }
    if (!found) {
        qsizetype pos = lines.size();
        while (pos && lines[pos - 1].isEmpty()) --pos;
        lines.insert(pos, entry);
    }
    auto bytes = lines.join('\n');
    if (!bytes.endsWith('\n')) bytes += '\n';
    return bytes;
}
}

ManuscriptOptions::ManuscriptOptions(ManuscriptEditor *editor, DocumentStore *store, QObject *parent)
    : QObject(parent), editor_(editor), store_(store) {}

void ManuscriptOptions::apply()
{
    editor_->setLiteralGuillemets(enabled(config_.bytes(), literalQuotesKey));
}

bool ManuscriptOptions::resetForPath(const QString &path, QString *error)
{
    if (settings_) settings_->close();
    if (comparison_) comparison_->close();
    bool success = config_.openManuscript(path, error);
    fmtDamaged = false;
    formatBaseline_.reset();
    pendingLegacy = false;
    editor_->setTitleSpacing(general);
    if (!path.isEmpty() && (QFileInfo::exists(path + ".fmt") || QFileInfo(path + ".fmt").isSymLink())) {
        QFile file(path + ".fmt");
        if (file.open(QIODevice::ReadOnly)) {
            const auto bytes = file.readAll();
            if (file.error() == QFileDevice::NoError) formatBaseline_ = bytes;
        }
        auto spacing = formatBaseline_ ? TitleSpacing::decode(*formatBaseline_) : std::nullopt;
        if (spacing)
            editor_->setTitleSpacing(*spacing);
        else {
            fmtDamaged = true;
            success = false;
            if (error)
                *error
                    = tr("Cannot read title spacing in %1. Using General for this session.").arg(file.fileName());
        }
    }
    apply();
    return success;
}

bool ManuscriptOptions::carryToPath(const QString &path, QString *error)
{
    const bool success = config_.saveAs(path, error);
    if (success) apply();
    if (success && !path.isEmpty()) {
        QFile fmt(path + ".fmt");
        if (!QFileInfo::exists(fmt.fileName()) && !QFileInfo(fmt.fileName()).isSymLink()
            && !FormatCompanion::write(fmt.fileName(), formatBytes(), error)) return false;
        if (fmt.open(QIODevice::ReadOnly)) {
            const auto bytes = fmt.readAll();
            if (fmt.error() == QFileDevice::NoError && TitleSpacing::decode(bytes)) {
                formatBaseline_ = bytes;
                fmtDamaged = false;
            }
        }
    }
    if (settings_) {
        auto *label = settings_->findChild<QLabel *>("settingsManuscriptName");
        if (label) label->setText(documentLabel(store_));
    }
    return success;
}

bool ManuscriptOptions::flush(QString *error) { return config_.flush(error); }

bool ManuscriptOptions::copyToDraft(const QString &draft, QString *error)
{
    if (draft.isEmpty()) return false;
    if (recoveryConfig_.manuscriptPath() != draft && !recoveryConfig_.openManuscript(draft, error))
        return false;
    if (recoveryConfig_.bytes() != config_.bytes() && !recoveryConfig_.write(config_.bytes(), error)) return false;
    return FormatCompanion::write(draft + ".fmt", formatBytes(), error);
}

void ManuscriptOptions::preserveLiteralDialogue(QString* error)
{
    config_.write(setFlag(config_.bytes(), literalQuotesKey, true), error);
    editor_->setLiteralGuillemets(true);
}

void ManuscriptOptions::setLineStyle(int style)
{
    editor_->applyHeading(style);
}

void ManuscriptOptions::showSettings()
{
    if (!settings_) {
        auto *dialog = new QDialog(editor_);
        settings_ = dialog;
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setObjectName("manuscriptSettingsDialog");
        dialog->setWindowTitle(tr("Manuscript Settings"));
        auto *layout = new QVBoxLayout(dialog);
        auto *context = new QLabel(documentLabel(store_), dialog);
        context->setObjectName("settingsManuscriptName");
        context->setTextFormat(Qt::PlainText);
        context->setWordWrap(true);
        layout->addWidget(context);
        auto *literal = new QCheckBox(tr("Display &guillemets literally"), dialog);
        literal->setObjectName("literalGuillemets");
        literal->setChecked(editor_->literalGuillemets());
        layout->addWidget(literal);
        auto *error = new QLabel(dialog);
        error->setTextFormat(Qt::PlainText);
        error->setWordWrap(true);
        error->setVisible(false);
        layout->addWidget(error);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, dialog);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
        connect(buttons, &QDialogButtonBox::accepted, dialog, [this, dialog, literal, error] {
            const auto bytes = setFlag(config_.bytes(), literalQuotesKey, literal->isChecked());
            QString message;
            const bool changed = bytes != config_.bytes();
            if (changed && !config_.write(bytes, &message)) {
                error->setText(message);
                error->show();
                return;
            }
            apply();
            if (changed && onChanged) onChanged();
            dialog->accept();
        });
        literal->setFocus();
    }
    settings_->show();
    settings_->raise();
    settings_->activateWindow();
}

void ManuscriptOptions::showBackupComparison()
{
    if (!comparison_) comparison_ = new BackupComparison(editor_, store_);
    static_cast<BackupComparison *>(comparison_.data())->refresh();
    comparison_->show();
    comparison_->raise();
    comparison_->activateWindow();
}

FormatCompanion::LegacyTitles ManuscriptOptions::legacyTitleRules(bool knownOlderEdition) const
{
    if (!knownOlderEdition) return FormatCompanion::LegacyTitles::Explicit;
    return enabled(config_.bytes(), "disable-general-title")
        ? FormatCompanion::LegacyTitles::Disabled : FormatCompanion::LegacyTitles::Inferred;
}

void ManuscriptOptions::setGeneral(const TitleSpacing& value)
{
    general = value;
}
QByteArray ManuscriptOptions::formatBytes() const
{
    return editor_->titleSpacing().encode();
}
bool ManuscriptOptions::setSpacing(const TitleSpacing& value, QString* error)
{
    const auto name = store_->path();
    if (fmtDamaged) {
        if (error)
            *error = tr("Correct the damaged .fmt file before replacing its settings.");
        return false;
    }
    if (value == editor_->titleSpacing()) return true;
    if (!name.isEmpty() && !pendingLegacy) {
        QLockFile lock(name + ".fmt-write.lock");
        QFile fmt(name + ".fmt");
        if (!lock.tryLock(0)) {
            if (error) *error = tr("Another save is completing %1. Retry the spacing change.").arg(name);
            return false;
        }
        if (QFileInfo::exists(fmt.fileName()) || QFileInfo(fmt.fileName()).isSymLink()) {
            if (!fmt.open(QIODevice::ReadOnly)) {
                if (error) *error = fmt.errorString();
                return false;
            }
            const auto current = fmt.readAll();
            if (fmt.error() != QFileDevice::NoError
                || (current != formatBaseline_ && current != editor_->titleSpacing().encode())) {
                if (error) *error = tr("%1 changed on disk. Reload its settings before editing them.").arg(fmt.fileName());
                return false;
            }
            fmt.close();
        }
        if (!FormatCompanion::write(fmt.fileName(), value.encode(), error)) return false;
        formatBaseline_ = value.encode();
    } else {
        // This change travels with the next named save or recoverable draft.
        store_->markEdited();
    }
    editor_->setTitleSpacing(value);
    return true;
}
void ManuscriptOptions::spacingDialog(QWidget* parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(tr("Title spacing"));
    auto* layout = new QVBoxLayout(&dialog);
    std::array<std::array<QCheckBox*, 4>, 2> switches;
    std::array<std::array<QSpinBox*, 4>, 2> heights;
    std::array<QGroupBox*, 2> groups;
    const QStringList names = { tr("Insert a blank line before"), tr("Insert a blank line after"),
        tr("Add a visual margin before"), tr("Add a visual margin after") };
    auto display = [&](int column, const TitleSpacing& v) {
        for (int i = 0; i < 4; ++i) {
            switches[column][i]->setChecked(v.enabled[i]);
            heights[column][i]->setValue(v.height[i]);
        }
    };
    auto values = [&](int column) {
        TitleSpacing result;
        for (int i = 0; i < 4; ++i) {
            result.enabled[i] = switches[column][i]->isChecked();
            result.height[i] = heights[column][i]->value();
        }
        return result;
    };
    auto applied = editor_->titleSpacing();
    for (int c = 0; c < 2; ++c) {
        groups[c] = new QGroupBox(c ? tr("Current manuscript") : tr("General"), &dialog);
        groups[c]->setCheckable(c == 1);
        auto* grid = new QGridLayout(groups[c]);
        for (int i = 0; i < 4; ++i) {
            switches[c][i] = new QCheckBox(names[i]);
            heights[c][i] = new QSpinBox;
            heights[c][i]->setRange(0, 1000);
            heights[c][i]->setSuffix(" pt");
            grid->addWidget(switches[c][i], i, 0);
            grid->addWidget(heights[c][i], i, 1);
        }
        display(c, c ? applied : general);
        auto* reset = new QPushButton(tr("Restore defaults"));
        grid->addWidget(reset, 4, 0, 1, 2);
        connect(reset, &QPushButton::clicked, &dialog, [&, c] { display(c, TitleSpacing()); });
        layout->addWidget(groups[c]);
    }
    groups[1]->setChecked(!(applied == general));
    bool copyGeneral = false;
    connect(groups[1], &QGroupBox::toggled, &dialog, [&](bool on) {
        if (!on) {
            copyGeneral = true;
            display(1, values(0));
        }
    });
    auto* reason = new QLabel;
    layout->addWidget(reason);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Apply | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    auto applyDraft = [&] {
        const auto next = groups[1]->isChecked() ? values(1) : copyGeneral ? values(0) : applied;
        QString error;
        if (!(next == applied) && !setSpacing(next, &error)) {
            reason->setText(error);
            return false;
        }
        general = values(0);
        if (saveGeneral) saveGeneral(general);
        applied = next;
        copyGeneral = false;
        display(1, applied);
        const QSignalBlocker block(groups[1]);
        groups[1]->setChecked(!(applied == general));
        reason->clear();
        return true;
    };
    connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, &dialog, applyDraft);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] { if (applyDraft()) dialog.accept(); });
    dialog.exec();
}
