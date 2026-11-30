#include "formatcompanion.h"
#include "prettytext.h"
#include "titlespacing.h"
#include "genericparagraph.h"
#include "guillemetmarkup.h"
extern "C" {
#include "crumb.h"
}
#include <QCryptographicHash>
#include <QFileInfo>
#include <QLockFile>
#include <algorithm>
#include <memory>
#include <vector>
#include <QJsonArray>
#include <QSaveFile>

namespace {
bool fail(QString* error, const QString& why)
{
    if (error)
        *error = why;
    return false;
}
bool readFile(const QString& p, QByteArray& contents, QString* err)
{
    QFile file(p);
    if (!file.open(QIODevice::ReadOnly))
        return fail(err, file.errorString());
    contents = file.readAll();
    return file.error() == QFileDevice::NoError || fail(err, file.errorString());
}
QByteArray digest(QByteArray text)
{
    if (text.startsWith(QByteArray::fromHex("efbbbf")))
        text.remove(0, 3);
    text.replace("\r\n", "\n");
    text.replace('\r', '\n');
    return QCryptographicHash::hash(text, QCryptographicHash::Sha256).toHex();
}
}
bool FormatCompanion::isLegacy(const QString& path)
{
    if (path.isEmpty() || QFileInfo::exists(path + ".fmt") || QFileInfo(path + ".fmt").isSymLink())
        return false;
    for (const auto* suffix : { ".characters", ".recurring", ".config", ".dictionary", ".bookmarks" })
        if (QFileInfo::exists(path + suffix) || QFileInfo(path + suffix).isSymLink())
            return true;
    return false;
}
QString FormatCompanion::convert(const QString& source, bool literal, QVector<int>* sourceLines, QVector<Position>* positions, LegacyTitles titles)
{
    const auto lines = source.split(u'\n');
    QStringList out;
    sourceLines->resize(lines.size());
    if (positions) positions->clear();
    int oldStart = 0, newStart = 0;
    CwCrumb row {};
    cw_crumb_parse(lines.first().toUtf8().constData(), true, &row);
    const bool generic = row.record_start == 0;
    cw_crumb_clear(&row);
    for (int i = 0; i < lines.size(); ++i) {
        const int old = i;
        QString text = lines[i];
        if (generic && !literal) {
            for (const auto& span : GuillemetMarkup::pairs(text)) {
                // The earlier editor displayed the author's brackets and braces literally.
                if (text.lastIndexOf(QStringLiteral("‹{"), span.open) > text.lastIndexOf(QStringLiteral("}›"), span.open)
                    && text.indexOf(QStringLiteral("}›"), span.close) >= 0)
                    continue;
                text[span.open] = u'‹';
                text[span.close] = u'›';
            }
        }
        (*sourceLines)[i] = out.size() + 1;
        if (generic && GenericParagraph::canHaveMarker(lines[i])) {
            const int marker = i + 1 < lines.size() ? GenericParagraph::markerLevel(lines[i + 1]) : 0;
            const bool knownOlderOpening = i == 0 && titles != LegacyTitles::Explicit;
            const bool followedByBlank = i + 1 < lines.size() && lines[i + 1].trimmed().isEmpty()
                && !(i + 2 == lines.size() && lines.last().isEmpty()); // A terminal LF ends a line.
            const bool implicitTitle = knownOlderOpening && titles == LegacyTitles::Inferred
                && (marker || followedByBlank || !lines[i].contains(u'.') || (lines[i].isUpper() && !lines[i].isLower()));
            if (implicitTitle || (marker && (knownOlderOpening || GenericParagraph::markerAllowed(i, marker)))) {
                const bool main = implicitTitle || (i == 0 && titles == LegacyTitles::Explicit);
                text.prepend(PrettyText::prefix(main ? -1 : marker));
                if (marker) (*sourceLines)[++i] = out.size() + 1;
            }
        }
        if (positions) {
            const int content = newStart + int(text.size() - lines[old].size());
            positions->append({oldStart, content, int(lines[old].size())});
            if (i != old)
                positions->append({oldStart + int(lines[old].size()) + 1, content, 0});
        }
        oldStart += int(lines[old].size()) + 1;
        if (i != old) oldStart += int(lines[i].size()) + 1;
        newStart += int(text.size()) + 1;
        out << text;
    }
    return out.join(u'\n');
}
int FormatCompanion::convertPosition(const QVector<Position>& positions, int oldOffset)
{
    if (positions.isEmpty()) return oldOffset;
    auto it = std::upper_bound(positions.begin(), positions.end(), oldOffset,
        [](int offset, const Position& line) { return offset < line.oldStart; });
    if (it != positions.begin()) --it;
    return it->newStart + qBound(0, oldOffset - it->oldStart, it->length);
}

QByteArray FormatCompanion::remapBookmarks(const QByteArray& bytes, const QVector<int>& lines)
{
    auto root = QJsonDocument::fromJson(bytes).object();
    if (!root.value("bookmarks").isArray())
        return bytes;
    auto entries = root.value("bookmarks").toArray();
    for (int i = 0; i < entries.size(); ++i) {
        auto row = entries[i].toObject();
        int n = row.value("line").toInt();
        if (n > 0 && n <= lines.size()) {
            row["line"] = lines[n - 1];
            row.remove("context");
            entries[i] = row;
        }
    }
    root["bookmarks"] = entries;
    return QJsonDocument(root).toJson();
}
bool FormatCompanion::write(const QString& path, const QByteArray& data, QString* error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        return fail(error, QStringLiteral("Cannot write %1. %2").arg(path, file.errorString()));
    return true;
}
namespace {
const QStringList allowedSuffixes { ".fmt", ".bookmarks", ".config", ".characters", ".recurring", ".dictionary" };

bool readOptional(const QString& path, std::optional<QByteArray>& bytes, QString* error)
{
    const QFileInfo info(path);
    if (!info.exists() && !info.isSymLink()) {
        bytes.reset();
        return true;
    }
    QByteArray data;
    if (!readFile(path, data, error)) return false;
    bytes = data;
    return true;
}

QJsonValue fingerprint(const std::optional<QByteArray>& bytes)
{
    return bytes ? QJsonValue(QString::fromLatin1(QCryptographicHash::hash(*bytes, QCryptographicHash::Sha256).toHex()))
                 : QJsonValue(QJsonValue::Null);
}
}

bool FormatCompanion::ensure(const QString& path, const QByteArray& spacing, QString* error)
{
    const QFileInfo fmt(path + ".fmt");
    if (fmt.exists() || fmt.isSymLink()) return true;
    QLockFile lock(path + ".fmt-write.lock");
    if (!lock.tryLock(0)) return fail(error, QObject::tr("Another save is completing %1.").arg(path));
    if (!finish(path, error)) return false;
    const QFileInfo current(fmt.filePath());
    return current.exists() || current.isSymLink() || write(current.filePath(), spacing, error);
}

bool FormatCompanion::canCarry(const QString& source, const QVector<Sidecar>& captured, bool copying, QString* error)
{
    if (source.isEmpty()) return true;
    for (const auto& suffix : allowedSuffixes) {
        // An ordinary migration leaves non-positional lists beside the original.
        // Save As must also carry these lists, including intentionally empty files.
        if (suffix == ".fmt" || (!copying && suffix != ".bookmarks")) continue;
        const QFileInfo file(source + suffix);
        if (!file.exists() && !file.isSymLink()) continue;
        const auto known = std::find_if(captured.begin(), captured.end(),
            [&](const Sidecar& entry) { return entry.suffix == suffix; });
        if (known == captured.end())
            return fail(error, QObject::tr("The companion %1 could not be captured. Reload it before saving the conversion or copy.").arg(file.filePath()));
    }
    return true;
}

bool FormatCompanion::stage(const QString& path, const QByteArray& text, const QByteArray& spacing,
    const QVector<Sidecar>& companions, bool copying, QString* error)
{
    std::optional<QByteArray> original;
    if (!readOptional(path, original, error)) return false;
    QJsonObject changes;
    for (const auto& entry : companions) {
        if (!allowedSuffixes.contains(entry.suffix) || entry.suffix == ".fmt")
            return fail(error, QObject::tr("Unknown companion %1.").arg(entry.suffix));
        if (!copying && entry.opened == entry.value) continue;
        const QString file = path + entry.suffix;
        std::optional<QByteArray> disk;
        if (!readOptional(file, disk, error)) return false;
        if (disk == entry.value) continue;
        if ((copying && disk) || (!copying && disk != entry.opened))
            return fail(error, QObject::tr("%1 changed or belongs to the destination manuscript. Choose another filename or reload.").arg(file));
        changes.insert(entry.suffix, QJsonObject{{"before", fingerprint(disk)}, {"data", QString::fromLatin1(entry.value.toBase64())}});
    }
    // A damaged .fmt on the source still marks a Pretty Text file. Preserve it.
    // Save As writes the active manuscript's display settings at the destination.
    const QFileInfo fmt(path + ".fmt");
    if (copying || (!fmt.exists() && !fmt.isSymLink())) {
        std::optional<QByteArray> oldFormat;
        if (!readOptional(fmt.filePath(), oldFormat, error)) return false;
        if (oldFormat != spacing)
            changes.insert(".fmt", QJsonObject{{"before", fingerprint(oldFormat)}, {"data", QString::fromLatin1(spacing.toBase64())}});
    }
    QJsonObject record{{"version", 1}, {"before", original ? QJsonValue(QString::fromLatin1(digest(*original))) : QJsonValue(QJsonValue::Null)},
        {"after", QString::fromLatin1(digest(text))}, {"companions", changes}};
    return write(path + ".fmt-pending", QJsonDocument(record).toJson(), error);
}

bool FormatCompanion::finish(const QString& path, QString* error)
{
    const QString journal = path + ".fmt-pending";
    if (!QFileInfo::exists(journal)) return true;
    QByteArray bytes;
    std::optional<QByteArray> manuscript;
    if (!readFile(journal, bytes, error) || !readOptional(path, manuscript, error)) return false;
    auto record = QJsonDocument::fromJson(bytes).object();
    if (!record.contains("version") && record.value("spacing").isObject()) {
        const auto spacing = QJsonDocument(record.value("spacing").toObject()).toJson();
        if (!TitleSpacing::decode(spacing))
            return fail(error, QObject::tr("Invalid title spacing in the conversion record for %1.").arg(path));
        QJsonObject changes;
        for (const auto& pair : {qMakePair(QStringLiteral("bookmarks"), QStringLiteral("originalBookmarks")),
                                 qMakePair(QStringLiteral("config"), QStringLiteral("originalConfig"))}) {
            const auto payload = record.value(pair.first).toString();
            if (payload.isEmpty()) continue;
            const auto original = QByteArray::fromBase64Encoding(record.value(pair.second).toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
            if (!original) return fail(error, QObject::tr("Invalid companion backup in the conversion record for %1.").arg(path));
            const auto suffix = u'.' + pair.first;
            const bool missing = original.decoded.isEmpty() && !QFileInfo::exists(path + suffix);
            changes.insert(suffix, QJsonObject{{"before", missing ? QJsonValue(QJsonValue::Null) : fingerprint(original.decoded)}, {"data", payload}});
        }
        const QFileInfo marker(path + ".fmt");
        if (!marker.exists() && !marker.isSymLink())
            changes.insert(".fmt", QJsonObject{{"before", QJsonValue(QJsonValue::Null)}, {"data", QString::fromLatin1(spacing.toBase64())}});
        record.insert("version", 1);
        record.insert("companions", changes);
    }
    if (record.value("version").toInt() != 1 || !record.value("companions").isObject()
        || record.value("after").toString().size() != 64 || !record.contains("before"))
        return fail(error, QObject::tr("Invalid conversion record for %1. Its files were preserved.").arg(path));

    const QJsonValue current = manuscript ? QJsonValue(QString::fromLatin1(digest(*manuscript))) : QJsonValue(QJsonValue::Null);
    if (current == record.value("after")) {
        const auto changes = record.value("companions").toObject();
        // Preflight every sidecar before publishing any remaining part. Restarting
        // after any completed replacement accepts its new bytes as already done.
        QVector<QPair<QString, QByteArray>> pending;
        std::vector<std::unique_ptr<QLockFile>> locks;
        for (auto it = changes.begin(); it != changes.end(); ++it) {
            auto change = it.value().toObject();
            const auto previous = change.value("before");
            auto data = QByteArray::fromBase64Encoding(change.value("data").toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
            if (!allowedSuffixes.contains(it.key()) || !change.value("data").isString() || !data
                || !(previous.isNull() || previous.toString().size() == 64)
                || (it.key() == ".fmt" && !TitleSpacing::decode(data.decoded)))
                return fail(error, QObject::tr("Invalid companion in the conversion record for %1.").arg(path));
            const QString file = path + it.key();
            auto lock = std::make_unique<QLockFile>(file + ".lock");
            if (!lock->tryLock(0)) return fail(error, QObject::tr("Another editor is updating %1. Retry the save.").arg(file));
            locks.push_back(std::move(lock));
            std::optional<QByteArray> disk;
            if (!readOptional(file, disk, error)) return false;
            if (disk == data.decoded) continue;
            if (fingerprint(disk) != previous)
                return fail(error, QObject::tr("%1 changed during conversion. Its contents and recovery record were preserved.").arg(file));
            pending.append({file, std::move(data.decoded)});
        }
        for (const auto& change : pending)
            if (!write(change.first, change.second, error)) return false;
    } else if (current != record.value("before"))
        return fail(error, QObject::tr("The manuscript changed during conversion. Its recovery record was preserved."));
    return QFile::remove(journal) || fail(error, QObject::tr("Could not clear the completed conversion record for %1.").arg(path));
}

bool FormatCompanion::recover(const QString& path, QString* error)
{
    if (path.isEmpty() || !QFileInfo::exists(path + ".fmt-pending")) return true;
    QLockFile lock(path + ".fmt-write.lock");
    if (!lock.tryLock(0)) return fail(error, QObject::tr("Another save is completing %1.").arg(path));
    return finish(path, error);
}
