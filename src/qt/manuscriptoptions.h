#pragma once

#include "textcompanion.h"
#include <QObject>
#include <QPointer>

class QDialog;
class QWidget;
class DocumentStore;
class ManuscriptEditor;

// One controller travels with each manuscript, including an unnamed draft.
class ManuscriptOptions final : public QObject {
public:
    ManuscriptOptions(ManuscriptEditor *editor, DocumentStore *store, QObject *parent);
    bool resetForPath(const QString &path, QString *error = nullptr);
    void appendSnapshot(QVector<FormatCompanion::Sidecar>& out) const { config_.appendSnapshot(out); }
    void adoptSnapshot(const QString& path, const QVector<FormatCompanion::Sidecar>& written)
    { config_.adoptSnapshot(path, written); }
    bool carryToPath(const QString &path, QString *error = nullptr);
    bool flush(QString *error = nullptr);
    bool copyToDraft(const QString &draft, QString *error = nullptr);
    bool pending() const { return config_.hasPending(); }
    void setLineStyle(int style);
    bool legacyLiteralDialogue() const;
    FormatCompanion::LegacyTitles legacyTitleRules(bool knownOlderEdition) const;
    bool pendingLegacy = false;
    void showBackupComparison();

private:
    ManuscriptEditor *editor_;
    DocumentStore *store_;
    TextCompanion config_{QStringLiteral(".config")};
    TextCompanion recoveryConfig_{QStringLiteral(".config")};
    QPointer<QDialog> comparison_;
};
