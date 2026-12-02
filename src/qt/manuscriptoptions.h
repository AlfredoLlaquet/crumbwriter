#pragma once

#include "textcompanion.h"
#include "titlespacing.h"
#include <QObject>
#include <QPointer>
#include <functional>

class QDialog;
class QWidget;
class TitleSpacingPage;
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
    std::function<void()> onChanged;
    bool pending() const { return config_.hasPending(); }
    void setLineStyle(int style);
    void preserveLiteralDialogue(QString* error);
    void showSettings();
    void setGeneral(const TitleSpacing& value);
    FormatCompanion::LegacyTitles legacyTitleRules(bool knownOlderEdition) const;
    bool setSpacing(const TitleSpacing& value, QString* error);
    bool fmtDamaged = false, pendingLegacy = false;
    TitleSpacing general;
    QByteArray formatBytes() const;
    std::function<void(const TitleSpacing&)> saveGeneral;
    QWidget *spacingPage(QWidget *parent);
    bool applySpacingPage();

    void showBackupComparison();

private:
    void apply();
    std::optional<QByteArray> formatBaseline_;
    ManuscriptEditor *editor_;
    DocumentStore *store_;
    TextCompanion config_{QStringLiteral(".config")};
    TextCompanion recoveryConfig_{QStringLiteral(".config")};
    QPointer<QDialog> settings_, comparison_;
    QPointer<TitleSpacingPage> spacingPage_;
};
