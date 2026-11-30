#include "formatcompanion.h"
#include <QLockFile>
#include "storage.h"
#include "draft.h"
#include "documentstore.h"
#include "manuscriptpath.h"
#include "genericparagraph.h"
#include "manuscriptspacing.h"

extern "C" {
#include "crumb.h"
}

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QThreadPool>
#include <QTimer>
#include <QDeadlineTimer>
#include <climits>

#include <algorithm>
#include <deque>
#include <utility>

namespace {

// Work on the worker's snapshot. A new blank writing row, its caret, undo
// history and live paragraph marks must survive even frequent autosaves.
QByteArray manuscriptBytes(const QString &snapshot, int provisionalMarker, bool literalGuillemets)
{
    Q_UNUSED(provisionalMarker);
    Q_UNUSED(literalGuillemets);
    return snapshot.toUtf8();
}

enum class Operation { Save, SaveAs, Draft, Discard };
enum class Closing { No, Confirming, Saving, KeepingDraft, Discarding, Done };

struct Request {
    Operation operation = Operation::Save;
    QString destination;
    bool backup = false;
    bool automatic = false;
    std::shared_ptr<const CwTargetStamp> stamp = {};
    DocumentStore::FormatState format = {};
};

struct Result {
    bool ok = false;
    bool canceled = false;
    bool recovered = false;
    bool companionsPublished = false;
    QString error;
    QString path;
    QString backup;
    QString draft;
};

QString localPath(const char *name)
{
#ifdef Q_OS_WIN
    // GLib filenames are UTF-8 on Windows. Qt's encodeName/decodeName use
    // the legacy system code page there, which can lose manuscript names.
    return name ? QDir::fromNativeSeparators(QString::fromUtf8(name)) : QString();
#else
    return name ? QFile::decodeName(name) : QString();
#endif
}

QByteArray diskPath(const QString &name)
{
#ifdef Q_OS_WIN
    return name.toUtf8();
#else
    return QFile::encodeName(name);
#endif
}

QString takeError(GError *&error)
{
    QString message = error ? QString::fromUtf8(error->message) : QStringLiteral("Unknown file error.");
    g_clear_error(&error);
    return message;
}

// After open, the UI reads only the path copies returned with a completed
// operation. The mutable disk identity, private draft and newline map have a
// single owner even when the UI accepts another edit during a write.
class DiskDocument {
public:
    ~DiskDocument()
    {
        cw_file_free(file);
        g_free(draft);
    }

    CwFile *file = nullptr;
    char *draft = nullptr;

    Result perform(const Request &request, const QString &snapshot, int provisionalMarker,
                   bool literalGuillemets, bool needRecovery,
                   CwWriteGate *gate)
    {
        Result result;
        GError *error = nullptr;
        if (request.operation == Operation::Discard) {
            if (!draft || !QFileInfo::exists(localPath(draft)) || QFile::remove(localPath(draft))) {
                g_clear_pointer(&draft, g_free);
                result.ok = true;
            } else {
                result.error = QStringLiteral("Could not remove the recovery draft %1.").arg(localPath(draft));
            }
        } else if (snapshot.contains(QChar::Null) || !snapshot.isValidUtf16()) {
            result.error = QStringLiteral("The manuscript contains a NUL or an invalid Unicode character.");
        } else {
            const QByteArray utf8 = manuscriptBytes(snapshot, provisionalMarker, literalGuillemets);
            const QString source = localPath(cw_file_path(file));
            const bool copying = request.operation == Operation::SaveAs
                && !ManuscriptPath::same(source, request.destination);
            const QString target = copying ? request.destination : source;
            const bool named = request.operation != Operation::Draft && !target.isEmpty() && !request.format.spacing.isEmpty();
            // An error before the C writer runs must leave the session attached
            // to its source, including its original startup backup and draft.
            result.path = source;
            result.backup = localPath(cw_file_backup_path(file));
            result.draft = localPath(draft);
            std::unique_ptr<QLockFile> lock;
            bool transaction = false;
            if (named) {
                lock = std::make_unique<QLockFile>(target + ".fmt-write.lock");
                if (!lock->tryLock(0)) {
                    result.error = QObject::tr("Another save is writing %1.").arg(target);
                    return result;
                }
                if (!FormatCompanion::finish(target, &result.error)) return result;
                const QFileInfo format(target + ".fmt");
                transaction = copying || request.format.legacy || (!format.exists() && !format.isSymLink());
                if (transaction) {
                    if (!FormatCompanion::canCarry(source, request.format.companions, copying, &result.error)
                        || !FormatCompanion::stage(target, utf8, request.format.spacing,
                            request.format.companions, copying, &result.error)) return result;
                }
            }
            // Adopt a Save As destination only after all of its files are recoverable.
            std::unique_ptr<CwFile, decltype(&cw_file_free)> copy(nullptr, cw_file_free);
            switch (request.operation) {
            case Operation::Save:
                result.ok = cw_file_save_guarded(file, utf8.constData(), gate, &error);
                break;
            case Operation::SaveAs: {
                if (!copying) {
                    result.ok = cw_file_save_guarded(file, utf8.constData(), gate, &error);
                } else {
                    const QByteArray name = diskPath(request.destination);
                    copy.reset(cw_file_save_as_guarded(file, name.constData(), utf8.constData(),
                                                       request.backup, request.stamp.get(), gate, &error));
                    result.ok = bool(copy);
                }
                break;
            }
            case Operation::Draft:
                result.ok = cw_draft_write(&draft, utf8.constData(), &error);
                break;
            case Operation::Discard:
                break;
            }

            if (transaction) {
                if (result.ok)
                    result.ok = FormatCompanion::finish(target, &result.error);
                else
                    QFile::remove(target + ".fmt-pending"); // The guarded writer refused publication.
            }
            result.companionsPublished = result.ok && transaction;
            if (result.ok && copy) {
                cw_file_free(file);
                file = copy.release();
            }
            if (result.ok && request.operation != Operation::Draft) {
                cw_draft_remove(&draft);
            } else if (error) {
                result.canceled = g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED);
                result.error = takeError(error);
                if (!result.canceled && needRecovery && request.operation != Operation::Draft) {
                    result.recovered = cw_draft_write(&draft, utf8.constData(), &error);
                    if (result.recovered)
                        result.error += QStringLiteral(" A private recovery draft is saved.");
                    else
                        result.error += QStringLiteral(" Recovery draft: ") + takeError(error);
                }
            }
        }
        result.path = localPath(cw_file_path(file));
        result.backup = localPath(cw_file_backup_path(file));
        result.draft = localPath(draft);
        return result;
    }
};

} // namespace

class DocumentStore::State {
public:
    explicit State(DocumentStore *owner) : owner(owner)
    {
        workers.setMaxThreadCount(1);
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, owner, [this] {
            if (!nextSave.hasExpired()) {
                timer.start(int(qMin<qint64>(INT_MAX, nextSave.remainingTime())));
                return;
            }
            autoDue = true;
            pump();
        });
    }

    ~State()
    {
        timer.stop();
        cw_write_gate_cancel(gate.get());
        workers.waitForDone();
    }

    DocumentStore *owner;
    QTimer timer;
    QDeadlineTimer nextSave;
    QThreadPool workers;
    DiskDocument disk;
    std::shared_ptr<CwWriteGate> gate;
    std::function<QStringList()> snapshotProvider;
    std::function<int()> provisionalMarker;
    std::function<bool()> literalGuillemets;
    QString name, backup, draft, message;
    quint64 revision = 0;
    quint64 savedRevision = 0;
    quint64 draftRevision = 0;
    int interval = 300;
    bool live = true;
    bool manuscriptFailed = false;
    bool autoDue = false;
    bool awaitingName = false;
    bool activeAutomatic = false;
    Closing closing = Closing::No;
    std::deque<Request> pending;

    bool dirty() const { return savedRevision != revision; }
    bool busy() const { return bool(gate); }

    void notify()
    {
        if (owner->onChanged)
            owner->onChanged();
    }

    bool canOpen(QString *error) const
    {
        if (!busy() && !dirty() && pending.empty() && draft.isEmpty())
            return true;
        if (error)
            *error = QStringLiteral("Finish the current document before opening another in this window.");
        return false;
    }

    void reset(bool recovery)
    {
        timer.stop();
        autoDue = false;
        closing = Closing::No;
        awaitingName = false;
        manuscriptFailed = false;
        revision = recovery ? 1 : 0;
        savedRevision = 0;
        draftRevision = revision;
        name = localPath(cw_file_path(disk.file));
        backup = localPath(cw_file_backup_path(disk.file));
        draft = localPath(disk.draft);
        message = recovery ? QStringLiteral("Recovered draft") : QStringLiteral("Opened");
        notify();
    }

    void schedule()
    {
        if (!live || closing != Closing::No || !dirty() || timer.isActive() || autoDue)
            return;
        if ((!name.isEmpty() && !manuscriptFailed) || draftRevision != revision) {
            nextSave = QDeadlineTimer(qint64(interval) * 1000);
            timer.start(int(qMin<qint64>(INT_MAX, nextSave.remainingTime())));
        }
    }

    void needName()
    {
        if (!awaitingName && owner->onSaveAsNeeded) {
            awaitingName = true;
            owner->onSaveAsNeeded();
        }
    }

    void finishClose()
    {
        closing = Closing::Done;
        QMetaObject::invokeMethod(owner, [this] {
            if (closing == Closing::Done && owner->onReadyToClose)
                owner->onReadyToClose();
        }, Qt::QueuedConnection);
    }

    void dispatch(Request request)
    {
        const bool writing = request.operation != Operation::Discard;
        if (writing && !snapshotProvider) {
            closing = Closing::No;
            message = QStringLiteral("Could not read the manuscript for saving.");
            notify();
            if (owner->onError)
                owner->onError(message);
            return;
        }
        const quint64 captured = revision;
        // The parsed model already owns the exact UTF-16 for each paragraph.
        // Capture their shared strings and the matching metadata on the GUI
        // thread. Joining, validating and encoding belong to the save worker.
        const QStringList snapshot = writing ? snapshotProvider() : QStringList();
        const int pendingMarker = writing && provisionalMarker ? provisionalMarker() : -1;
        const bool literalQuotes = writing && literalGuillemets && literalGuillemets();
        const QByteArray metadata = writing && owner->captureMetadata ? owner->captureMetadata() : QByteArray();
        if (writing && owner->captureFormat)
            request.format = owner->captureFormat();
        const bool needRecovery = dirty() || request.operation == Operation::Save;
        auto writingGate = std::make_shared<CwWriteGate>();
        gate = writingGate;
        activeAutomatic = request.automatic;
        message = request.operation == Operation::Discard ? QStringLiteral("Discarding unsaved changes") :
                  request.operation == Operation::Draft ? QStringLiteral("Saving recovery draft") :
                                                         QStringLiteral("Saving");
        workers.start([this, request, snapshot, pendingMarker, literalQuotes, captured, metadata, writingGate, needRecovery] {
            const auto text = snapshot.size() == 1 ? snapshot.first() : snapshot.join(u'\n');
            Result result = disk.perform(request, text, pendingMarker, literalQuotes, needRecovery, writingGate.get());
            QMetaObject::invokeMethod(owner, [this, request, captured, metadata, result = std::move(result)] {
                completed(request, captured, result, metadata);
            }, Qt::QueuedConnection);
        });
        notify();
    }

    void pump()
    {
        if (busy() || closing == Closing::Confirming || closing == Closing::Done)
            return;
        if (closing == Closing::Discarding) {
            if (draft.isEmpty())
                finishClose();
            else
                dispatch({Operation::Discard, {}, false, false});
            return;
        }
        if (!pending.empty()) {
            Request next = pending.front();
            pending.pop_front();
            if (next.operation == Operation::Save && name.isEmpty()) {
                needName();
                schedule();
            } else {
                timer.stop();
                autoDue = false;
                dispatch(next);
            }
            return;
        }
        if (closing == Closing::KeepingDraft) {
            if (draft.isEmpty() || draftRevision != revision) dispatch({Operation::Draft, {}, false, false});
            else finishClose();
            return;
        }
        if (closing == Closing::Saving) {
            if (name.isEmpty())
                needName();
            else if (dirty() || manuscriptFailed)
                dispatch({Operation::Save, {}, false, false});
            else
                finishClose();
            return;
        }
        if (autoDue) {
            autoDue = false;
            if (live && dirty()) {
                if (!name.isEmpty() && !manuscriptFailed)
                    dispatch({Operation::Save, {}, false, true});
                else if (draftRevision != revision)
                    dispatch({Operation::Draft, {}, false, true});
            }
        }
    }

    void completed(const Request &request, quint64 captured, const Result &result, const QByteArray &metadata)
    {
        gate.reset();
        const QString oldName = name;
        name = result.path;
        backup = result.backup;
        draft = result.draft;
        if (result.ok && request.operation == Operation::Discard) {
            finishClose();
            return;
        }
        if (result.ok && request.operation == Operation::Draft) {
            draftRevision = captured;
            message = name.isEmpty() ? QStringLiteral("Draft saved") :
                                       QStringLiteral("Recovery draft saved · manuscript save paused");
        } else if (result.ok) {
            savedRevision = captured;
            draftRevision = 0;
            manuscriptFailed = false;
            message = dirty() ? QStringLiteral("Unsaved changes") : QStringLiteral("Saved");
        } else if (result.canceled) {
            message = QStringLiteral("Unsaved changes");
        } else {
            if (result.recovered)
                draftRevision = captured;
            if (request.operation == Operation::Save)
                manuscriptFailed = true;
            message = request.operation == Operation::Draft ? QStringLiteral("Recovery draft failed") :
                                                              QStringLiteral("Save failed");
            if (closing == Closing::Saving || closing == Closing::KeepingDraft || request.operation == Operation::Discard)
                closing = Closing::No;
        }
        const QString publishedPath = result.recovered || (result.ok && request.operation == Operation::Draft)
                                    ? result.draft : result.ok ? result.path : QString();
        if (result.companionsPublished && owner->onFormatPublished)
            owner->onFormatPublished(name, request.format);
        if (oldName != name && owner->onPathChanged)
            owner->onPathChanged(oldName, name);
        if (!publishedPath.isEmpty() && owner->onPublished)
            owner->onPublished(publishedPath, metadata);
        notify();
        if (!result.ok && !result.canceled && closing != Closing::Discarding && owner->onError)
            owner->onError(result.error);
        pump();
    }

    void requestSave(Request request)
    {
        if (closing == Closing::Discarding || closing == Closing::Done)
            return;
        if (!pending.empty() && request.operation == pending.back().operation &&
            request.destination == pending.back().destination && request.backup == pending.back().backup)
            pending.back() = std::move(request);
        else
            pending.push_back(std::move(request));
        pump();
    }
};

DocumentStore::DocumentStore(QObject *parent) : QObject(parent), state(std::make_unique<State>(this)) {}
DocumentStore::~DocumentStore() = default;

bool DocumentStore::load(const QString &path, bool backup, bool recovery, QString *text, QString *error, const QString& encoding)
{
    if (!state->canOpen(error))
        return false;
    char *contents = nullptr;
    GError *failure = nullptr;
    const QByteArray filename = diskPath(path);
    CwFile *file = cw_file_open_encoded(filename.constData(), backup, encoding.toLatin1().constData(), &contents, &failure);
    if (!file) {
        const QString message = takeError(failure);
        if (error)
            *error = message;
        return false;
    }
    cw_file_free(state->disk.file);
    if (recovery) {
        state->disk.draft = g_strdup(filename.constData());
        cw_file_free(file);
        state->disk.file = nullptr;
    } else {
        state->disk.file = file;
    }
    if (text)
        *text = QString::fromUtf8(contents);
    g_free(contents);
    state->reset(recovery);
    return true;
}

bool DocumentStore::open(const QString &path, bool backup, QString *text, QString *error, const QString& encoding)
{
    return load(path, backup, false, text, error, encoding);
}

bool DocumentStore::openDraft(const QString &draftPath, QString *text, QString *error)
{
    return load(draftPath, false, true, text, error);
}

QStringList DocumentStore::recoveryDrafts()
{
    QStringList result;
    GPtrArray *paths = cw_draft_list();
    for (guint i = 0; i < paths->len; ++i)
        result.append(localPath(static_cast<const char *>(g_ptr_array_index(paths, i))));
    g_ptr_array_unref(paths);
    result.sort();
    return result;
}

void DocumentStore::setSnapshotProvider(std::function<QString()> provider,
                                        std::function<int()> provisionalMarker,
                                        std::function<bool()> literalGuillemets)
{
    if (provider)
        state->snapshotProvider = [whole = std::move(provider)] { return QStringList{whole()}; };
    else
        state->snapshotProvider = {};
    state->provisionalMarker = std::move(provisionalMarker);
    state->literalGuillemets = std::move(literalGuillemets);
}

void DocumentStore::setParagraphSnapshotProvider(std::function<QStringList()> provider)
{
    state->snapshotProvider = std::move(provider);
    state->provisionalMarker = {};
    state->literalGuillemets = {};
}

void DocumentStore::markEdited()
{
    const bool wasDirty = isDirty();
    ++state->revision;
    if (!wasDirty) {
        if (!isSaving())
            state->message = QStringLiteral("Unsaved changes");
        state->notify();
    }
    state->schedule();
}

void DocumentStore::configureLiveSave(bool live, int seconds)
{
    seconds = qMax(seconds, 1);
    if (live == state->live && seconds == state->interval)
        return;
    state->live = live;
    state->interval = seconds;
    state->timer.stop();
    state->autoDue = false;
    state->schedule();
}

QString DocumentStore::path() const { return state->name; }
QString DocumentStore::backupPath() const { return state->backup; }
QString DocumentStore::draftPath() const { return state->draft; }
QString DocumentStore::status() const { return state->message; }
bool DocumentStore::isDirty() const { return state->dirty(); }
quint64 DocumentStore::editRevision() const { return state->revision; }
bool DocumentStore::isSaving() const { return state->busy(); }
bool DocumentStore::needsCloseConfirmation() const
{
    return state->closing != Closing::Done && (isDirty() || isSaving() || state->manuscriptFailed ||
                                                !state->pending.empty());
}

void DocumentStore::save() { state->requestSave({Operation::Save, {}, false, false}); }

void DocumentStore::saveAs(const QString &path, bool backup, bool closeAfter)
{
    if (path.isEmpty() || state->closing == Closing::Discarding || state->closing == Closing::Done)
        return;
    state->awaitingName = false;
    auto stamp = std::make_shared<CwTargetStamp>();
    GError *failure = nullptr;
    if (!cw_file_stamp_target(diskPath(path).constData(), stamp.get(), &failure)) {
        state->closing = Closing::No;
        state->message = QStringLiteral("Save As failed");
        state->schedule();
        state->notify();
        const QString error = takeError(failure);
        if (onError)
            onError(error);
        return;
    }
    if (closeAfter)
        state->closing = Closing::Saving;
    state->requestSave({Operation::SaveAs, path, backup, false, std::move(stamp)});
}

void DocumentStore::beginCloseConfirmation()
{
    if (state->closing == Closing::Discarding || state->closing == Closing::Done)
        return;
    state->closing = Closing::Confirming;
    state->timer.stop();
    state->autoDue = false;
    if (state->activeAutomatic)
        cw_write_gate_cancel(state->gate.get());
}

void DocumentStore::keepEditing()
{
    state->closing = Closing::No;
    state->awaitingName = false;
    state->pump();
    state->schedule();
}

bool DocumentStore::draftIsCurrent() const
{
    return !state->draft.isEmpty() && state->draftRevision == state->revision && !state->busy();
}

void DocumentStore::saveAndClose(bool keepDraft)
{
    if (state->closing == Closing::Discarding || state->closing == Closing::Done)
        return;
    state->closing = keepDraft && state->name.isEmpty() ? Closing::KeepingDraft : Closing::Saving;
    state->timer.stop();
    state->autoDue = false;
    state->pump();
}

void DocumentStore::discardAndClose()
{
    if (state->closing == Closing::Done)
        return;
    state->closing = Closing::Discarding;
    state->timer.stop();
    state->autoDue = false;
    state->pending.clear();
    cw_write_gate_cancel(state->gate.get());
    state->pump();
}
