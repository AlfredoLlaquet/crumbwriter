#include "packagesmoke.h"
#include "documentstore.h"
#include "documentformats.h"
#include "manuscripteditor.h"
#include "mainwindow.h"
#include "preferences.h"
#include "spellwords.h"
#include "symbolcatalog.h"
#include "textcompanion.h"
#include "thesaurus.h"

#include <QApplication>
#include <QDebug>
#include <QElapsedTimer>
#include <QFile>
#include <QIcon>
#include <QTemporaryDir>
#include <QThread>
#include <QWindow>

namespace {
int fail(const QString &message)
{
    qCritical().noquote() << "Crumb Writer package test:" << message;
    return 1;
}

QByteArray readBytes(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

template<typename Predicate> bool until(Predicate ready)
{
    QElapsedTimer clock;
    clock.start();
    while (!ready() && clock.elapsed() < 10000) {
        QApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(5);
    }
    return ready();
}
}

int runPackageSmokeTest()
{
    QTemporaryDir directory;
    if (!directory.isValid()) return fail(directory.errorString());

    Preferences preferences(directory.filePath("settings.ini"));
    MainWindow window(preferences);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    window.show();
    if (!until([&] { return window.windowHandle() && window.windowHandle()->isExposed(); }))
        return fail("The Qt manuscript window could not be displayed.");
    if (QIcon(":/icons/crumbwriter.png").pixmap(32, 32).isNull())
        return fail("The manuscript icon could not be decoded.");
    if (QIcon(":/bsd-first/badge.png").pixmap(72, 72).isNull() ||
        !readBytes(":/bsd-first/CC0").contains("CC0 1.0 Universal"))
        return fail("The BSD first artwork or its dedication is missing.");
    if (!readBytes(":/license/LICENSE").contains("WITHOUT WARRANTY"))
        return fail("The offline software license is missing.");
    const auto &symbols = SymbolCatalog::instance();
    const auto heart = symbols.search("U+2661");
    if (heart.size() != 1 || symbols.at(heart.first()).text != QStringLiteral("♡"))
        return fail("The offline symbol catalog could not be searched.");
    if (!SpellWords::available() || !SpellWords().issues(QStringLiteral("She’s writing in color")).isEmpty() ||
        SpellWords().issues("zzqzwrrp").isEmpty())
        return fail("The American English spelling dictionary is unusable.");
    const auto &thesaurus = EnglishThesaurus::instance();
    bool foundPhysician = false;
    for (const auto &sense : thesaurus.lookup("doctor"))
        for (const auto &term : sense.terms)
            if (term.word == QStringLiteral("physician")) foundPhysician = true;
    if (!foundPhysician) return fail("The offline US English thesaurus could not look up doctor.");
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN)
    if (!thesaurus.usingBundledDictionary()) return fail("The packaged US English thesaurus is missing.");
    if (!SpellWords::usingBundledDictionary()) return fail("The packaged en_US dictionary is missing.");
#endif

    if (!readBytes(":/help/README.md").contains("## Contents") ||
        !readBytes(":/license/NOTICE.md").contains("WordNet"))
        return fail("The integrated guide or third-party notices are missing.");
    if (!readBytes(":/help/Pretty-Text-Format.txt").contains("Pretty Text"))
        return fail("The offline Pretty Text specification is missing.");
    QString conversionError;
    window.editor()->loadText("━ A Book\nA short PDF proof.");
    const auto pdf = directory.filePath(QStringLiteral("Prova Núria 東京.pdf"));
    if (!DocumentFormats::exportFile(pdf, DocumentFormats::Format::Pdf, {}, window.editor(), &conversionError) ||
        !DocumentFormats::importFile(pdf, DocumentFormats::Format::Pdf, {}, &conversionError).contains("short PDF proof"))
        return fail("Installed PDF export or text extraction failed. " + conversionError);

    const QString manuscript = directory.filePath(QStringLiteral("Capítol 風.txt"));
    const QByteArray original = QByteArray::fromHex("efbbbf") + "Chapter one\r\n";
    QFile file(manuscript);
    if (!file.open(QIODevice::WriteOnly) || file.write(original) != original.size()) return fail(file.errorString());
    file.close();
    DocumentStore store;
    QString loaded, error;
    if (!store.open(manuscript, true, &loaded, &error)) return fail(error);
    if (loaded != QStringLiteral("Chapter one\n") || readBytes(store.backupPath()) != original)
        return fail("Unicode filename, newline decoding or byte-for-byte backup failed.");
    const QString revised = QStringLiteral("L’escriptor—風…\n");
    store.setSnapshotProvider([&] { return revised; });
    store.onError = [&](const QString &reason) { error = reason; };
    store.markEdited();
    store.save();
    if (!until([&] { return !store.isDirty() || !error.isEmpty(); }) || !error.isEmpty())
        return fail(error.isEmpty() ? QStringLiteral("Saving timed out.") : error);
    if (readBytes(manuscript) != QString(revised).replace(u'\n', "\r\n").toUtf8())
        return fail("The saved UTF-8 manuscript has incorrect bytes.");
    TextCompanion dictionary(".dictionary");
    const auto word = QStringLiteral("Cézanne\n").toUtf8();
    if (!dictionary.openManuscript(manuscript, &error) || !dictionary.write(word, &error)) return fail(error);
    if (readBytes(manuscript + ".dictionary") != word) return fail("Unicode sidecar round trip failed.");
    return 0;
}
