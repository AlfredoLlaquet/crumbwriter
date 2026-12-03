#include "manuscriptoptions.h"
#include "backupcomparison.h"
#include "documentstore.h"
#include "manuscripteditor.h"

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
}

ManuscriptOptions::ManuscriptOptions(ManuscriptEditor *editor, DocumentStore *store, QObject *parent)
    : QObject(parent), editor_(editor), store_(store) {}

bool ManuscriptOptions::legacyLiteralDialogue() const
{
    return enabled(config_.bytes(), "literal-guillemets");
}

bool ManuscriptOptions::resetForPath(const QString &path, QString *error)
{
    if (comparison_) comparison_->close();
    pendingLegacy = false;
    return config_.openManuscript(path, error);
}

bool ManuscriptOptions::carryToPath(const QString &path, QString *error)
{
    return config_.saveAs(path, error);
}

bool ManuscriptOptions::flush(QString *error) { return config_.flush(error); }

bool ManuscriptOptions::copyToDraft(const QString &draft, QString *error)
{
    if (draft.isEmpty()) return false;
    if (recoveryConfig_.manuscriptPath() != draft && !recoveryConfig_.openManuscript(draft, error))
        return false;
    return recoveryConfig_.bytes() == config_.bytes() || recoveryConfig_.write(config_.bytes(), error);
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
