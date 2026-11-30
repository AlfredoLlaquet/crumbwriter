#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>
#include <optional>

namespace FormatCompanion {
// Exact bytes seen on opening, and bytes corresponding to the editor snapshot.
// An absent sidecar differs from an existing, intentionally empty one.
struct Sidecar {
    QString suffix;
    std::optional<QByteArray> opened;
    QByteArray value;
};
struct Position {
    int oldStart;
    int newStart;
    int length; // Zero on an old marker row: every position belongs to its title.
};

enum class LegacyTitles { Explicit, Inferred, Disabled };
bool isLegacy(const QString& path);
QString convert(const QString& source, bool literal, QVector<int>* sourceLines, QVector<Position>* positions = nullptr,
    LegacyTitles titles = LegacyTitles::Explicit);
int convertPosition(const QVector<Position>& positions, int oldOffset);
QByteArray remapBookmarks(const QByteArray& data, const QVector<int>& lines);
bool write(const QString& path, const QByteArray& data, QString* error);
bool ensure(const QString& path, const QByteArray& spacing, QString* error);

// The worker holds the manuscript's .fmt-write.lock from staging to finishing.
// recover() obtains that same lock when opening an interrupted transaction.
bool canCarry(const QString& source, const QVector<Sidecar>& captured, bool copying, QString* error);
bool stage(const QString& path, const QByteArray& text, const QByteArray& spacing,
    const QVector<Sidecar>& companions, bool copying, QString* error);
bool finish(const QString& path, QString* error);
bool recover(const QString& path, QString* error);
}
