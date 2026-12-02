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
#include <QTextBlock>
#include "manuscripteditor.h"

#include <QCheckBox>
#include <QFileInfo>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace {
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

class SpacingGroup final : public QGroupBox {
public:
    SpacingGroup(SpacingSection section, const QString &label, bool manuscript, QWidget *parent)
        : QGroupBox(label, parent), section_(section)
    {
        setCheckable(manuscript);
        auto *grid = new QGridLayout(this);
        if (section_ == SpacingSection::Titles) {
            const QStringList labels{tr("Insert a blank line before"), tr("Insert a blank line after"),
                                     tr("Add a visual margin before"), tr("Add a visual margin after")};
            for (int i = 0; i < 4; ++i) {
                switches_[i] = new QCheckBox(labels[i], this);
                heights_[i] = new QSpinBox(this);
                heights_[i]->setRange(0, 1000);
                heights_[i]->setSuffix(tr(" pt"));
                heights_[i]->setAccessibleName(tr("%1 height (points)").arg(labels[i]));
                grid->addWidget(switches_[i], i, 0);
                grid->addWidget(heights_[i], i, 1);
            }
        } else {
            grid->addWidget(new QLabel(tr("Space after paragraph (% of font height)"), this), 0, 0, 1, 2);
            const QStringList modes{tr("Crumb mode"), tr("Generic mode")};
            for (int i = 0; i < 2; ++i) {
                auto *mode = new QLabel(modes[i], this);
                auto *percent = new QSpinBox(this);
                percent->setRange(0, ParagraphSpacing::maxPercent);
                percent->setSuffix(tr("%"));
                percent->setAccessibleName(tr("%1 space after paragraph (% of font height)").arg(modes[i]));
                mode->setBuddy(percent);
                grid->addWidget(mode, i + 1, 0);
                grid->addWidget(percent, i + 1, 1);
                percentages_[i] = percent;
            }
        }
        auto *reset = new QPushButton(tr("Restore defaults"), this);
        grid->addWidget(reset, grid->rowCount(), 0, 1, 2);
        connect(reset, &QPushButton::clicked, this, [this] { display({}); });
    }

    void readInto(WritingSpacing &value) const
    {
        if (section_ == SpacingSection::Paragraphs) {
            value.paragraphs = {percentages_[0]->value(), percentages_[1]->value()};
            return;
        }
        for (int i = 0; i < 4; ++i) {
            value.titles.enabled[i] = switches_[i]->isChecked();
            value.titles.height[i] = heights_[i]->value();
        }
    }

    bool matches(const WritingSpacing &value) const
    {
        auto updated = value;
        readInto(updated);
        return updated == value;
    }

    void display(const WritingSpacing &value)
    {
        if (section_ == SpacingSection::Paragraphs) {
            percentages_[0]->setValue(value.paragraphs.crumb);
            percentages_[1]->setValue(value.paragraphs.generic);
            return;
        }
        for (int i = 0; i < 4; ++i) {
            switches_[i]->setChecked(value.titles.enabled[i]);
            heights_[i]->setValue(value.titles.height[i]);
        }
    }

private:
    SpacingSection section_;
    std::array<QCheckBox *, 4> switches_{};
    std::array<QSpinBox *, 4> heights_{};
    std::array<QSpinBox *, 2> percentages_{};
};
}

class SpacingPage final : public QWidget {
public:
    SpacingPage(SpacingSection section, const WritingSpacing &general, const WritingSpacing &file, QWidget *parent)
        : QWidget(parent)
    {
        auto *layout = new QVBoxLayout(this);
        general_ = new SpacingGroup(section, tr("General"), false, this);
        current_ = new SpacingGroup(section, tr("Current manuscript"), true, this);
        reason_ = new QLabel(this);
        reason_->setWordWrap(true);
        layout->addWidget(general_);
        layout->addWidget(current_);
        layout->addWidget(reason_);
        layout->addStretch();
        general_->display(general);
        loadFile(file, general);
        connect(current_, &QGroupBox::toggled, this, [this](bool on) {
            if (!on) {
                copyGeneral_ = true;
                WritingSpacing defaults;
                general_->readInto(defaults);
                current_->display(defaults);
            }
        });
    }

    void loadFile(const WritingSpacing &file, const WritingSpacing &general)
    {
        current_->display(file);
        const QSignalBlocker guard(current_);
        current_->setChecked(!current_->matches(general));
        copyGeneral_ = false;
        showError({});
    }

    void updateGeneral(const WritingSpacing &previous, const WritingSpacing &general, const WritingSpacing &file)
    {
        // Preserve any fields the writer is editing in another open manuscript.
        if (general_->matches(previous)) general_->display(general);
        if (!copyGeneral_ && current_->matches(file) && current_->isChecked() == !current_->matches(previous))
            loadFile(file, general);
    }

    void collect(WritingSpacing &defaults, WritingSpacing &file) const
    {
        general_->readInto(defaults);
        if (current_->isChecked()) current_->readInto(file);
        else if (copyGeneral_) general_->readInto(file);
    }

    void showError(const QString &error)
    {
        reason_->setText(error);
        reason_->setVisible(!error.isEmpty());
    }

private:
    SpacingGroup *general_, *current_;
    QLabel *reason_;
    bool copyGeneral_ = false;
};

ManuscriptOptions::ManuscriptOptions(ManuscriptEditor *editor, DocumentStore *store, QObject *parent)
    : QObject(parent), editor_(editor), store_(store) {}

bool ManuscriptOptions::legacyLiteralDialogue() const
{
    return enabled(config_.bytes(), "literal-guillemets");
}

bool ManuscriptOptions::resetForPath(const QString &path, QString *error)
{
    if (comparison_) comparison_->close();
    bool success = config_.openManuscript(path, error);
    fmtDamaged = false;
    formatBaseline_.reset();
    pendingLegacy = false;
    editor_->setWritingSpacing(general);
    if (!path.isEmpty() && (QFileInfo::exists(path + ".fmt") || QFileInfo(path + ".fmt").isSymLink())) {
        QFile file(path + ".fmt");
        if (file.open(QIODevice::ReadOnly)) {
            const auto bytes = file.readAll();
            if (file.error() == QFileDevice::NoError) formatBaseline_ = bytes;
        }
        auto spacing = formatBaseline_ ? WritingSpacing::decode(*formatBaseline_) : std::nullopt;
        if (spacing)
            editor_->setWritingSpacing(*spacing);
        else {
            fmtDamaged = true;
            success = false;
            if (error)
                *error
                    = tr("Cannot read the spacing settings in %1. Using General for this session.").arg(file.fileName());
        }
    }
    for (auto page : spacingPages_)
        if (page) page->loadFile(editor_->writingSpacing(), general);
    return success;
}

bool ManuscriptOptions::carryToPath(const QString &path, QString *error)
{
    const bool success = config_.saveAs(path, error);
    if (success && !path.isEmpty()) {
        QFile fmt(path + ".fmt");
        if (!QFileInfo::exists(fmt.fileName()) && !QFileInfo(fmt.fileName()).isSymLink()
            && !FormatCompanion::write(fmt.fileName(), formatBytes(), error)) return false;
        if (fmt.open(QIODevice::ReadOnly)) {
            const auto bytes = fmt.readAll();
            if (fmt.error() == QFileDevice::NoError && WritingSpacing::decode(bytes)) {
                formatBaseline_ = bytes;
                fmtDamaged = false;
            }
        }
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

void ManuscriptOptions::setLineStyle(int style)
{
    editor_->applyHeading(style);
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

void ManuscriptOptions::setGeneral(const WritingSpacing& value)
{
    if (value == general) return;
    const auto previous = general;
    general = value;
    for (auto page : spacingPages_)
        if (page) page->updateGeneral(previous, general, editor_->writingSpacing());
}
QByteArray ManuscriptOptions::formatBytes() const
{
    return editor_->writingSpacing().encode();
}
bool ManuscriptOptions::setSpacing(const WritingSpacing& value, QString* error)
{
    const auto name = store_->path();
    if (fmtDamaged) {
        if (error)
            *error = tr("Correct the damaged .fmt file before replacing its settings.");
        return false;
    }
    if (value == editor_->writingSpacing()) return true;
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
                || (current != formatBaseline_ && current != editor_->writingSpacing().encode())) {
                if (error) *error = tr("%1 changed on disk. Reload its settings before editing them.").arg(fmt.fileName());
                return false;
            }
            fmt.close();
        } else if (formatBaseline_) {
            if (error) *error = tr("%1 was removed. Reload the manuscript before changing its spacing.").arg(fmt.fileName());
            return false;
        }
        const auto bytes = value.encode();
        if (!FormatCompanion::write(fmt.fileName(), bytes, error)) return false;
        formatBaseline_ = bytes;
    } else {
        // This change travels with the next named save or recoverable draft.
        store_->markEdited();
    }
    editor_->setWritingSpacing(value);
    if (onChanged) onChanged();
    return true;
}
QWidget *ManuscriptOptions::spacingPage(SpacingSection section, QWidget *parent)
{
    auto &page = spacingPages_[static_cast<size_t>(section)];
    if (page && page->parentWidget() != parent) delete page.data();
    if (!page) {
        auto *created = new SpacingPage(section, general, editor_->writingSpacing(), parent);
        page = created;
        connect(this, &QObject::destroyed, created, [created] { delete created; });
    }
    return page;
}

bool ManuscriptOptions::applySpacingPage()
{
    auto defaults = general;
    auto file = editor_->writingSpacing();
    for (auto page : spacingPages_)
        if (page) page->collect(defaults, file);

    // Both tabs edit the same companion. Publish the entire change under one lock.
    QString error;
    if (!(file == editor_->writingSpacing()) && !setSpacing(file, &error)) {
        for (auto page : spacingPages_)
            if (page) page->showError(error);
        return false;
    }
    if (!(defaults == general)) {
        setGeneral(defaults);
        if (saveGeneral) saveGeneral(defaults);
    }
    for (auto page : spacingPages_)
        if (page) page->loadFile(file, general);
    return true;
}
