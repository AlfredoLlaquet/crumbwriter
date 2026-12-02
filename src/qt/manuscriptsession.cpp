#include "formatcompanion.h"
#include "manuscriptsession.h"
#include "mainwindow.h"
#include "bookmarks.h"
#include "commandicons.h"
#include "documentstore.h"
#include "documentformats.h"
#include "manuscripteditor.h"
#include "manuscriptlinks.h"
#include "manuscriptoptions.h"
#include "manuscriptpath.h"
#include "manuscripttext.h"
#include "preferences.h"
#include "searchpanel.h"
#include "spellcheck.h"
#include "synonympanel.h"
#include "synonymwriting.h"
#include "wordtools.h"

#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTimer>

namespace {
QWidget *makePanelContainer(ManuscriptEditor *editor, MainWindow *window)
{
    auto *container = new QWidget(editor);
    // Keep document ownership for modeless tools. The parked controls must
    // inherit the window's complete interface font instead of the writing font.
    auto font = window->font();
    font.setResolveMask(QFont::AllPropertiesResolved);
    container->setFont(font);
    return container;
}
}

ManuscriptSession::ManuscriptSession(MainWindow *host, Preferences &preferences, int untitledNumber)
    : QObject(host), host_(host), prefs_(preferences), untitledNumber_(untitledNumber),
      editor_(new ManuscriptEditor), parkedPanels_(makePanelContainer(editor_, host)),
      search_(new SearchPanel(editor_, &prefs_.settings(), parkedPanels_)),
      synonyms_(new SynonymPanel(editor_->document(), parkedPanels_)),
      side_(new NavigationPanel(editor_, &prefs_.settings(), parkedPanels_)),
      store_(new DocumentStore(this))
{
    editor_->setObjectName("manuscript");
    editor_->setAccessibleName(tr("Manuscript"));
    parkedPanels_->setObjectName("inactiveTabPanels");
    parkedPanels_->hide();
    options_ = new ManuscriptOptions(editor_, store_, this);
    auto general = TitleSpacing::decode(prefs_.settings().value("editor/title-spacing").toByteArray())
                       .value_or(TitleSpacing());
    options_->setGeneral(general);
    editor_->setTitleSpacing(general);
    options_->saveGeneral = [this](const TitleSpacing& space) {
        prefs_.settings().setValue("editor/title-spacing", space.encode());
        if (prefs_.changed)
            prefs_.changed();
    };
    TextCompanion::preparePublication = [](const QString& path, QString* error) {
        auto* tab = MainWindow::findOpen(path);
        if (!tab || !ManuscriptPath::same(path, tab->path()))
            return TextCompanion::Publication::Ready;
        if (tab->options_->pendingLegacy)
            return TextCompanion::Publication::Deferred;
        return FormatCompanion::ensure(path, tab->options_->formatBytes(), error)
            ? TextCompanion::Publication::Ready
            : TextCompanion::Publication::Failed;
    };
    store_->captureFormat = [this] {
        DocumentStore::FormatState format { options_->formatBytes(), {}, options_->pendingLegacy };
        options_->appendSnapshot(format.companions);
        bookmarks_->appendSnapshot(format.companions);
        synonyms_->appendSnapshot(format.companions);
        spelling_->appendSnapshot(format.companions);
        return format;
    };
    store_->onFormatPublished = [this](const QString& name, const DocumentStore::FormatState& format) {
        // Acknowledge only the revision transferred by the worker. New edits
        // made in a dialog during the write remain pending at the new path.
        options_->adoptSnapshot(name, format.companions);
        bookmarks_->adoptSnapshot(name, format.companions);
        synonyms_->adoptSnapshot(name, format.companions);
        spelling_->adoptSnapshot(name, format.companions);
    };
    options_->onChanged = [this] {
        companionChanged();
        if (host_->active_ == this) host_->syncFormattingTools();
    };
    editor_->onViPrompt = [this](const QString &prompt) {
        setStatusMessage(prompt.isEmpty() ? store_->status() : prompt);
    };
    store_->setParagraphSnapshotProvider([this] { return editor_->model().snapshotParagraphs(); });
    store_->captureMetadata = [this] {
        bookmarks_->captureForSave();
        return editor_->model().dailySnapshot();
    };
    store_->onPublished = [this](const QString &path, const QByteArray &metadata) {
        const QString error = editor_->model().publishDailySnapshot(path, metadata);
        if (!error.isEmpty()) showNotice(error);
        if (path == store_->draftPath()) {
            configDraft_ = path;
            QString configError;
            const bool saved = store_->path().isEmpty() ? options_->carryToPath(path, &configError)
                                                        : options_->copyToDraft(path, &configError);
            if (!saved) showNotice(configError);
            if (store_->path().isEmpty()) updateCompanions(CompanionAction::Draft, path);
        }
        if (path == store_->path()) {
            const bool converted = options_->pendingLegacy;
            options_->pendingLegacy = false;
            legacyLines_.clear();
            legacyPositions_.clear();
            if (ManuscriptPath::same(path, pendingSavePath_)) pendingSavePath_.clear();
            QString error;
            if (!bookmarks_->publishSave(&error)) showNotice(error);
            if (converted)
                updateCompanions(CompanionAction::Flush);
            if (store_->draftPath().isEmpty() && !configPromotionFailed_ && !options_->pending() &&
                !removeDraftConfig(&error)) showNotice(error);
        }
    };
    bookmarks_ = new Bookmarks(editor_,
        [this] { return editor_->textCursor().blockNumber() + 1 + editor_->virtualRows(); },
        editor_->document(),
        [this](int line) {
            const auto &model = editor_->model();
            const auto &record = model.record(line - 1);
            return model.isGeneric() ? record.text : record.title;
        },
        [this](int line) {
            const auto block = editor_->document()->findBlockByNumber(line - 1);
            if (block.isValid()) jump(block.position());
        });
    spelling_ = new SpellCheck(editor_, editor_);
    synonymWriting_ = new SynonymWriting(editor_, synonyms_->matcher());
    words_ = new WordTools(editor_);
    words_->onNotice = [this](const QString &message) { showNavigationStatus(message); };
    connectWritingTools();
    editor_->model().onDailyCountError = [this](const QString &error) { showNotice(error); };
    store_->onChanged = [this] { changed(); if (host_->workspaceChanged) host_->workspaceChanged(false); };
    store_->onError = [this](const QString &error) {
        pendingSavePath_.clear();
        if (host_->closingSession_ == this) {
            host_->selectSession(this);
            host_->cancelClose();
        }
        showNotice(error);
    };
    store_->onPathChanged = [this](const QString &, const QString &target) {
        pendingSavePath_.clear();
        if (!loading_) {
            const QString dailyError = editor_->model().saveDailyCountAs(target);
            if (!dailyError.isEmpty()) showNotice(dailyError);
            if (!updateCompanions(CompanionAction::SaveAs, target)) {
                store_->keepEditing();
                if (host_->closingSession_ == this) host_->cancelClose();
            }
        }
        if (host_->active_ == this && host_->isActiveWindow()) prefs_.remember(target);
        changed();
    };
    store_->onSaveAsNeeded = [this] { chooseFile(true); };
    store_->onReadyToClose = [this] { host_->closeReady(this); };
    side_->jumpTo = [this](int pos) { jump(pos); };
    search_->recordOrigin = [this](const QTextCursor &c) { trail_.remember(c); };
    editor_->model().observe(this, [this](const CrumbChange &change) {
        if ((change.modeChanged || change.titlesChanged) && host_->active_ == this) host_->updateModeControls();
        if (!loading_ && (change.textChanged || change.markerConfirmed)) {
            store_->markEdited();
            bookmarks_->refresh();
            if (host_->active_ == this && host_->isActiveWindow()) prefs_.remember(store_->path());
        }
    });
    connect(editor_, &QPlainTextEdit::cursorPositionChanged, this, [this] {
        if (host_->active_ == this) host_->syncFormattingTools();
        if (host_->workspaceChanged && !loading_) host_->workspaceChanged(false);
        if (!loading_ && host_->active_ == this && host_->isActiveWindow()) prefs_.remember(store_->path());
    });

    connect(editor_, &QPlainTextEdit::selectionChanged, this, [this] {
        if (host_->active_ == this)
            host_->syncFormattingTools();
    });

    // A new window can still have the preceding desktop palette while Qt
    // delivers its theme change. Every tab starts with the chosen editor palette.
    applyPreferences(prefs_.applyControlTheme());
    changed();
}

ManuscriptSession::~ManuscriptSession()
{
    editor_->onViPrompt = {};
    editor_->model().onDailyCountError = {};
    store_->onChanged = {};
    store_->onError = {};
    store_->onSaveAsNeeded = {};
    store_->onReadyToClose = {};
    store_->onPathChanged = {};
    store_->captureMetadata = {};
    store_->captureFormat = {};
    store_->onFormatPublished = {};
    store_->onPublished = {};
    bookmarks_->onChanged = {};
    synonyms_->onChanged = {};
    delete synonymWriting_; // Disconnect from the matcher while both panels are alive.
    delete spelling_; // Its viewport callbacks belong to the still-live editor.
    // A search or occurrence worker may still reference the document during
    // its teardown. Destroy document clients before deleting their editor.
    delete search_;
    delete side_;
    delete synonyms_;
    delete bookmarks_;
    delete words_;
    delete options_;
    delete editor_;
}

bool ManuscriptSession::load(const QString& name, bool recovery, int interpretation, const QString& encoding)
{
    loading_ = true;
    QString text, error;
    if (!FormatCompanion::recover(name, &error)) {
        loading_ = false;
        showNotice(error);
        return false;
    }
    const bool legacy = !recovery && (interpretation >= 2 || (!interpretation && FormatCompanion::isLegacy(name)));
    bool ok = recovery ? store_->openDraft(name, &text, &error)
                       : store_->open(name, prefs_.enabled("backup"), &text, &error, encoding);
    // Companion detection takes precedence over import heuristics. Decode the
    // actual source before translating a legacy title or mapping bookmarks.
    if (!ok && !recovery && encoding.isEmpty()) {
        QFile input(name);
        if (input.open(QIODevice::ReadOnly)) {
            const auto bytes = input.readAll();
            const auto inspection = DocumentFormats::inspectText(bytes);
            if (!inspection.encodingReason.isEmpty()) {
                QString chosen;
                if (DocumentFormats::chooseDecoder(host_, bytes, inspection, &chosen))
                    ok = store_->open(name, prefs_.enabled("backup"), &text, &error, chosen);
                else
                    error.clear();
            }
        }
    }
    if (ok) {
        showNotice({});
        trail_.clear();
        search_->reset();
        words_->closeThesaurus();
        commandPrefix_ = CommandPrefix::None;
        configDraft_ = recovery ? name : QString();
        QString configError;
        if (!options_->resetForPath(recovery ? name : store_->path(), &configError)) showNotice(configError);
        legacyLines_.clear();
        legacyPositions_.clear();
        if (legacy) {
            text = FormatCompanion::convert(text, editor_->literalGuillemets(), &legacyLines_, &legacyPositions_,
                options_->legacyTitleRules(interpretation == 3));
            options_->pendingLegacy = true;

        }
        editor_->loadText(text);
        if (legacy && !editor_->model().isGeneric() && (text.contains(u'«') || text.contains(u'‹'))) {
            options_->preserveLiteralDialogue(&configError);
            if (!configError.isEmpty())
                showNotice(configError);
        }
        openingCaret_ = editor_->isVisible() ? -1 : editor_->textCursor().position();
        const QString dailyError = editor_->model().openDailyCount(recovery ? name : store_->path());
        if (!dailyError.isEmpty()) showNotice(dailyError);
        side_->reset();
        updateCompanions(CompanionAction::Open, recovery ? name : store_->path());
        if (recovery) showNotice("Recovered an unsaved manuscript. Use Save As to give it a filename.");
        prefs_.remember(store_->path());
    } else {
        showNotice(error);
    }
    loading_ = false;
    changed();
    return ok;
}

QString ManuscriptSession::path() const { return store_->path(); }

void ManuscriptSession::applyPreferences(const QPalette &p)
{
    editor_->setPaperPalette(p);
    editor_->setPaperActive(host_->isActiveWindow());
    const QFont font = prefs_.manuscriptFont();
    options_->setGeneral(TitleSpacing::decode(prefs_.settings().value("editor/title-spacing").toByteArray())
            .value_or(TitleSpacing()));
    editor_->setViewFonts(font, prefs_.rawFont());
    editor_->setSmartLists(prefs_.enabled("smart-lists"), prefs_.enabled("number-headings"));
    editor_->setSmartPunctuation(prefs_.enabled("smart-punctuation"));
    editor_->setCopyDeletedText(prefs_.enabled("copy-deleted"));
    synonymWriting_->applySettings(prefs_.synonymSettings());
    spelling_->setEnabled(prefs_.enabled("spell-check"));
    store_->configureLiveSave(prefs_.enabled("live-save"), prefs_.saveDelay());
    side_->updateCurrent();
}

QString ManuscriptSession::label() const
{
    if (!path().isEmpty()) return QFileInfo(path()).fileName();
    return untitledNumber_ == 1 ? tr("Untitled") : tr("Untitled %1").arg(untitledNumber_);
}

bool ManuscriptSession::needsConfirmation() const
{
    return store_->needsCloseConfirmation() || (!options_->pendingLegacy && companionsPending());
}

bool ManuscriptSession::removeDraftConfig(QString *error)
{
    if (configDraft_.isEmpty()) return true;
    for (const auto* suffix : { ".config", ".characters", ".recurring", ".dictionary", ".bookmarks", ".fmt" }) {
        const auto sidecar = configDraft_ + QLatin1String(suffix);
        if (QFileInfo::exists(sidecar) && !QFile::remove(sidecar)) {
            *error = tr("Could not remove the private recovery companion %1.").arg(sidecar);
            return false;
        }
    }
    configDraft_.clear();
    return true;
}

void ManuscriptSession::changed()
{
    if (!editor_->viSelectionActive() && !commandPending())
        statusMessage_ = synonymHint_.isEmpty() ? store_->status() : synonymHint_;
    host_->sessionChanged(this);
}

void ManuscriptSession::setStatusMessage(const QString &message)
{
    statusMessage_ = message;
    if (host_->active_ == this) host_->updateFooter();
}

void ManuscriptSession::showNotice(const QString &message)
{
    noticeMessage_ = message;
    if (host_->active_ == this) host_->updateFooter();
}

void ManuscriptSession::showNavigationStatus(const QString &message)
{
    setStatusMessage(message);
    QTimer::singleShot(2500, this, [this, message] {
        if (statusMessage_ == message && !editor_->viSelectionActive() && !commandPending()) changed();
    });
}

void ManuscriptSession::chooseFile(bool saving)
{
    if (chooser_) {
        if (saving && chooser_->acceptMode() != QFileDialog::AcceptSave) {
            chooser_->close();
            chooser_.clear();
        } else {
            chooser_->raise();
            chooser_->activateWindow();
            return;
        }
    }
    auto *dialog = new QFileDialog(editor_, saving ? "Save Manuscript As" : "Open Manuscript");
    chooser_ = dialog;
    connect(dialog, &QDialog::finished, this, [this, dialog] {
        if (chooser_ == dialog) chooser_.clear();
        if (host_->active_ == this) host_->restoreEditorFocus(dialog);
    });
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowModality(Qt::NonModal);
    dialog->setAcceptMode(saving ? QFileDialog::AcceptSave : QFileDialog::AcceptOpen);
    dialog->setFileMode(saving ? QFileDialog::AnyFile : QFileDialog::ExistingFiles);
    dialog->setNameFilters({"Text files (*.txt)", "All files (*)"});
    if (!path().isEmpty()) dialog->setDirectory(QFileInfo(path()).absolutePath());
    if (saving) dialog->selectFile(path().isEmpty()
        ? (editor_->model().isGeneric() ? "Manuscript.txt" : "Crumbs.txt")
        : QFileInfo(path()).fileName());
    if (!saving) connect(dialog, &QFileDialog::filesSelected, this, [this](const QStringList &files) {
        for (const auto &file : files) host_->openDocumentInTab(file);
    });
    if (saving) connect(dialog, &QFileDialog::fileSelected, this, [this](const QString &name) {
        if (!host_->canWritePath(this, name)) {
            store_->keepEditing();
            if (host_->closingSession_ == this) host_->cancelClose();
            showNotice("That manuscript is already open in another tab or window.");
            return;
        }
        editor_->finishTyping();
        pendingSavePath_ = name;
        store_->saveAs(name, prefs_.enabled("backup"));
    });
    if (saving) connect(dialog, &QDialog::rejected, this, [this] {
        store_->keepEditing();
        if (host_->closingSession_ == this) host_->cancelClose();
    });
    dialog->show();
    CommandIcons::setFileDialogIcons(dialog);
}

void ManuscriptSession::save(bool asNew)
{
    if (!pendingSavePath_.isEmpty()) {
        showNotice(tr("Wait for the current Save As operation to finish."));
        return;
    }
    editor_->finishTyping();
    if (asNew || path().isEmpty()) { chooseFile(true); return; }
    if (!options_->pendingLegacy)
        updateCompanions(CompanionAction::Flush);
    if (options_->pendingLegacy || (!path().isEmpty() && !QFileInfo::exists(path() + ".fmt")))
        store_->markEdited();
    store_->save();
}

void ManuscriptSession::jump(int position)
{
    if (position < 0) return;
    if (position != editor_->textCursor().position()) trail_.remember(editor_->textCursor());
    editor_->jumpTo(position);
    editor_->setFocus();
}

void ManuscriptSession::appendCrumb()
{
    editor_->appendCrumb();
    if (!search_->isHidden()) search_->closeSearch(false);
    editor_->setFocus();
}

void ManuscriptSession::goBack(bool forward)
{
    auto target = trail_.move(editor_->textCursor(), forward);
    if (!target.isNull()) {
        editor_->jumpTo(target.position());
        editor_->setFocus();
    } else {
        showNotice(forward ? "No later jump." : "No earlier jump.");
    }
}

void ManuscriptSession::numberingWarning(bool backward)
{
    const auto caret = editor_->textCursor();
    auto warn = editor_->model().nextWarning(caret.selectionStart(), backward);
    if (!warn) { showNotice("No numbering warnings in this manuscript."); return; }
    const auto block = editor_->document()->findBlockByNumber(warn->line);
    if (!block.isValid()) return;
    trail_.remember(caret);
    editor_->selectRange(block.position() + warn->end, block.position() + warn->start);
    editor_->setFocus();
    const QString subject = warn->genre.isEmpty() ? "Crumb number" : warn->genre + " genre number";
    showNotice(QString("%1 on line %2. Expected %3, found %4.")
               .arg(subject).arg(warn->line + 1).arg(warn->expected, warn->actual));
}

bool ManuscriptSession::followAt(int position, bool backward, bool mouse)
{
    if (position < 0) return false;
    QTextCursor c(editor_->document());
    c.setPosition(position);
    const int here = c.positionInBlock();
    const QString line = ManuscriptText::blockText(c.block());
    if (mouse || !editor_->virtualRows()) {
        const auto link = ManuscriptLinks::at(line, here, !mouse);
        if (!link.isEmpty()) {
            ManuscriptLinks::open(link, editor_);
            return true;
        }
    }
    const auto &record = editor_->model().record(c.blockNumber());
    if (editor_->model().isGeneric() || (!mouse && editor_->virtualRows())) {
        if ((mouse || !editor_->virtualRows()) && synonymWriting_->follow(position, backward, mouse)) return true;
        if (!mouse) showNavigationStatus("Place the caret on a web link or a name from Characters or Recurring.");
        return false;
    }
    QString labels = "crumb";
    if (!record.label.isEmpty() && record.label.compare("crumb", Qt::CaseInsensitive) != 0)
        labels += "|" + QRegularExpression::escape(record.label);
    const QRegularExpression expression("(?<![\\p{L}\\p{M}\\p{N}_])(?:" + labels +
        ")\\h+([0-9]+)(?![\\p{L}\\p{M}\\p{N}_])",
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    auto matches = expression.globalMatch(line);
    while (matches.hasNext()) {
        const auto match = matches.next();
        if (here < match.capturedStart() || here > match.capturedEnd() ||
            (mouse && here == match.capturedEnd())) continue;
        bool ok;
        const quint64 number = match.captured(1).toULongLong(&ok);
        const int dest = ok ? editor_->model().findNumber(number, c.position(), false, true) : -1;
        if (dest >= 0) jump(dest);
        else showNotice(QString("Crumb %1 was not found.").arg(match.captured(1)));
        return true;
    }
    if (synonymWriting_->follow(position, backward, mouse)) return true;
    if (!mouse) showNavigationStatus("Place the caret on a web link, a mention, or a reference such as “crumb 200”.");
    return false;
}
