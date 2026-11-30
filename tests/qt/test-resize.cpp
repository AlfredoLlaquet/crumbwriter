#include "documentstore.h"
#include "mainwindow.h"
#include "manuscripteditor.h"
#include "preferences.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QKeyEvent>
#include <QPaintEvent>
#include <QTemporaryDir>
#include <QSysInfo>
#include <QTimer>
#include <QTextBlock>
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <ctime>
#include <vector>

static double ms(const QElapsedTimer& timer)
{
    return timer.nsecsElapsed() / 1000000.0;
}

static double guiCpuMs()
{
#if defined(CLOCK_THREAD_CPUTIME_ID)
    timespec stamp {};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &stamp) == 0)
        return stamp.tv_sec * 1000. + stamp.tv_nsec / 1000000.;
#endif
    return -1;
}

// Time the real window through the paint of the edited line, including Qt's
// resize and key handling. The compositor can present that frame later.
class PaintTimer final : public QApplication {
public:
    using QApplication::QApplication;

    void start(ManuscriptEditor *view, int position)
    {
        editor = view;
        expectedPosition = position;
        elapsedMs = -1;
        paintMs = 0;
        clock.start();
    }

    double waitForPaint()
    {
        if (elapsedMs < 0) {
            QEventLoop loop;
            paintLoop = &loop;
            QTimer::singleShot(8000, &loop, &QEventLoop::quit);
            loop.exec();
            paintLoop = nullptr;
        }
        editor = nullptr;
        return elapsedMs;
    }

    double paintMs = 0;

protected:
    bool notify(QObject *receiver, QEvent *event) override
    {
        const bool caretPaint = editor && receiver == editor->viewport()
            && event->type() == QEvent::Paint && editor->textCursor().position() == expectedPosition;
        const double begin = caretPaint ? ms(clock) : 0.;
        bool result = QApplication::notify(receiver, event);
        if (caretPaint && elapsedMs < 0) {
            const double finished = ms(clock);
            // Check the region after Qt has laid out and painted the editor.
            // Querying cursor geometry first can itself perform synchronous layout.
            if (static_cast<QPaintEvent*>(event)->region().intersects(editor->cursorRect())) {
                elapsedMs = finished;
                paintMs = finished - begin;
                if (paintLoop) paintLoop->quit();
            }
        }
        return result;
    }

private:
    QEventLoop* paintLoop = nullptr;
    ManuscriptEditor *editor = nullptr;
    int expectedPosition = -1;
    double elapsedMs = -1;
    QElapsedTimer clock;
};

static bool exercise(PaintTimer &app, const QString &directory, int count, bool generic = false)
{
    const QByteArray body = "Proportional text wraps across several visual lines. ";
    QByteArray original = generic ? QByteArray() : QByteArray("Resize//");
    for (int n = 1; n <= count; ++n) {
        if (n > 1)
            original += '\n';
        if (!generic)
            original += "Crumb " + QByteArray::number(n) + ": Genre #" + QByteArray::number(n) + ": ";
        original += body.repeated(3 + n % 4) + "End.";
    }
    QString path = directory + "/Manuscript-" + QString::number(count) + ".txt";
    QFile fixture(path);
    if (!fixture.open(QIODevice::WriteOnly) || fixture.write(original) != original.size())
        return false;
    fixture.close();
    // Give every paragraph several visible, overlapping alias matches while
    // resizing and typing. A whole-document rescan here would scale with count.
    QFile names(path + ".characters");
    QFile terms(path + ".recurring");
    if (!names.open(QIODevice::WriteOnly) || names.write("Proportional text, text\n") < 0 ||
        !terms.open(QIODevice::WriteOnly) || terms.write("visual lines, lines\n") < 0)
        return false;
    names.close();
    terms.close();

    Preferences prefs(directory + "/settings.ini");
    prefs.settings().setValue("editor/backup", false);
    prefs.settings().setValue("editor/live-save", false);
    MainWindow window(prefs);
    if (!window.loadDocument(path))
        return false;
    ManuscriptEditor *editor = window.editor();
    window.resize(1050, 680);
    app.start(editor, int(original.size())); // This timed fixture uses ASCII.
    window.show();
    editor->setFocus();
    if (app.waitForPaint() < 0 || editor->textCursor().blockNumber() != count - 1)
        return false;

    std::vector<double> latency;
    auto wide = editor->viewport()->width();
    auto narrow = wide;
    for (int step = 0; step < 20; ++step) {
        int offset = step < 10 ? step : 19 - step;
        int width = 1030 - 40 * offset;
        app.start(editor, editor->textCursor().position() + 1);
        window.resize(width, 680 + (step % 3) * 12);
        QKeyEvent typed(QEvent::KeyPress, Qt::Key_X, Qt::NoModifier, "x");
        QCoreApplication::sendEvent(editor, &typed);
        double ms = app.waitForPaint();
        if (ms < 0 || editor->textCursor().blockNumber() != count - 1)
            return false;
        narrow = std::min(narrow, editor->viewport()->width());
        latency.push_back(ms);
    }
    std::sort(latency.begin(), latency.end());
    std::printf("Qt %s: %d %s, manuscript width %d to %d px, resize and key to completed "
                "paint p95 %.1f ms, max %.1f ms (20 samples)\n",
                qVersion(), count, generic ? "paragraphs" : "crumbs", wide, narrow, latency[18], latency.back());
    return narrow < wide && editor->manuscriptText().toUtf8() == original + QByteArray(20, 'x');
}

static bool typingDuringSave(PaintTimer& app, const QString& directory, int interval)
{
    constexpr int count = 25000;
    const QByteArray line
        = QByteArray("After the tide, the ferryman looked across the water. ").repeated(12) + "Home.";
    const QByteArray source = (line + '\n').repeated(count - 1) + line;
    const QString fileName = directory + "/typing-" + QString::number(interval) + ".txt";
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly) || file.write(source) != source.size())
        return false;
    file.close();
    Preferences prefs(fileName + ".ini");
    prefs.settings().setValue("editor/backup", false);
    prefs.settings().setValue("editor/live-save", interval > 0);
    prefs.settings().setValue("editor/save-delay", qMax(1, interval));
    MainWindow window(prefs);
    if (!window.loadDocument(fileName))
        return false;
    auto* editor = window.editor();
    window.resize(900, 620);
    window.show();
    editor->setFocus();
    const auto block = editor->document()->findBlockByNumber(count - 1);
    auto idle = [](int duration) {
        QEventLoop loop;
        QTimer::singleShot(duration, Qt::PreciseTimer, &loop, &QEventLoop::quit);
        loop.exec();
    };
    // Finish the initial show, layout and queued font/highlighter work. Warm
    // both caret locations before the paired measurements; neither is always first.
    idle(200);
    int middle = line.indexOf("ferryman", line.size() / 2) + 3;
    auto move = [&](bool end) {
        editor->jumpTo(block.position() + (end ? block.length() - 1 : middle), false);
        idle(30);
    };
    for (bool end : {true, false}) {
        move(end);
        for (int i = 0; i < 5; ++i) {
            app.start(editor, editor->textCursor().position() + 1);
            QKeyEvent key(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier, "a");
            QApplication::sendEvent(editor, &key);
            if (app.waitForPaint() < 0) return false;
            if (!end) ++middle;
        }
    }

    // Time the session's actual snapshot and saved-metadata callbacks. The
    // store's capture flags, worker, disk checks and publication are unchanged.
    DocumentStore* store = nullptr;
    for (auto* object : window.findChildren<QObject*>())
        if ((store = dynamic_cast<DocumentStore*>(object))) break;
    if (!store) return false;
    int snapshots = 0, keysDuringWrite = 0;
    double snapshotSum = 0, snapshotMax = 0, metadataSum = 0;
    store->setParagraphSnapshotProvider([&] {
        QElapsedTimer t;
        t.start();
        const auto text = editor->model().snapshotParagraphs();
        const double duration = ms(t);
        snapshotMax = std::max(snapshotMax, duration);
        snapshotSum += duration;
        ++snapshots;
        return text;
    });
    const auto captureMetadata = store->captureMetadata;
    store->captureMetadata = [&] {
        QElapsedTimer t;
        t.start();
        const auto metadata = captureMetadata();
        metadataSum += ms(t);
        return metadata;
    };

    std::vector<double> times[2], keys[2], paint[2], separators[2], followingSpace[2];
    int missed = 0, jumped = 0, stalls = 0;
    const QString characters = QStringLiteral("fair wind rises");
    // Interleave sites in balanced runs. The 16 ms interval allows normal GUI
    // processing, and overdue delivery counts against the scheduled keystroke.
    for (int batch = 0; batch < 24; ++batch) {
        const int site = (batch / 2 + batch % 2) % 2;
        move(site);
        for (int i = 0; i < 25; ++i) {
            const double beforeSnapshot = snapshotSum, beforeMetadata = metadataSum;
            QElapsedTimer due;
            due.start();
            const double cpuBegin = guiCpuMs();
            idle(16);
            const double delayed = std::max(0., ms(due) - 16.);
            const int pos = editor->textCursor().position();
            const QChar ch = characters.at(i % characters.size());
            if (store->isSaving()) ++keysDuringWrite;
            app.start(editor, pos + 1);
            QKeyEvent typed(QEvent::KeyPress, ch.toUpper().unicode(), Qt::NoModifier, QString(ch));
            QElapsedTimer handler;
            handler.start();
            QApplication::sendEvent(editor, &typed);
            const double keyMs = ms(handler);
            if (editor->textCursor().position() != pos + 1) ++jumped;
            if (editor->document()->characterAt(pos) != ch) ++missed;
            const double displayed = app.waitForPaint();
            if (displayed < 0) return false;
            if (!site) ++middle;
            const double total = delayed + displayed;
            times[site].push_back(total);
            keys[site].push_back(keyMs);
            if (ch.isSpace()) separators[site].push_back(keyMs);
            if (i && characters.at((i - 1) % characters.size()).isSpace()) followingSpace[site].push_back(keyMs);
            paint[site].push_back(app.paintMs);
            if (total > 100) {
                ++stalls;
                const double cpu = cpuBegin < 0 ? -1 : guiCpuMs() - cpuBegin;
                std::printf("  pause interval=%d site=%s sample=%zu char=%s total=%.2f ms due-late=%.2f "
                    "key=%.2f wait-for-paint=%.2f viewport-paint=%.2f GUI-CPU=%.2f snapshot=%.2f metadata=%.2f\n",
                    interval, site ? "end" : "middle", times[site].size(), ch.isSpace() ? "space" : "letter",
                    total, delayed, keyMs, std::max(0., displayed - keyMs - app.paintMs), app.paintMs, cpu,
                    snapshotSum - beforeSnapshot, metadataSum - beforeMetadata);
            }
        }
    }
    const auto p95 = [](std::vector<double>& values) {
        std::sort(values.begin(), values.end());
        return values.at(size_t(std::ceil(values.size() * .95)) - 1);
    };
    double middle95 = p95(times[0]), end95 = p95(times[1]);
    std::printf("25000 paragraphs, %d UTF-8 bytes per paragraph; live interval %d; "
        "middle/end key-to-paint p95 %.2f/%.2f ms (max %.2f/%.2f); key-handler p95 %.2f/%.2f; "
        "viewport-paint p95 %.2f/%.2f; snapshots %d (max %.2f ms); keys during active writes %d; "
        "lost keys %d; caret jumps %d; pauses over 100 ms %d\n",
        int(line.size()), interval, middle95, end95, times[0].back(), times[1].back(), p95(keys[0]), p95(keys[1]),
        p95(paint[0]), p95(paint[1]), snapshots, snapshotMax, keysDuringWrite, missed, jumped, stalls);
    std::printf("  space key-handler p95 middle/end %.2f/%.2f ms; first letter after a space %.2f/%.2f ms\n",
        p95(separators[0]), p95(separators[1]), p95(followingSpace[0]), p95(followingSpace[1]));
    std::fflush(stdout);
    store->setParagraphSnapshotProvider([editor] { return editor->model().snapshotParagraphs(); });
    store->captureMetadata = captureMetadata;
    return !missed && !jumped && middle95 < 50 && end95 < 50 && end95 - middle95 <= 17
        && (interval != 1 || snapshots > 0);

}

int main(int argc, char **argv)
{
    PaintTimer app(argc, argv);
    QTemporaryDir directory;
    if (app.arguments().contains("--typing")) {
        std::printf("Qt %s; %s; %s; %s; Qt platform %s; 900 x 620 writing window; 300 measured keys per site.\n",
            qVersion(), qPrintable(QSysInfo::prettyProductName()), qPrintable(QSysInfo::kernelVersion()),
            qPrintable(QSysInfo::currentCpuArchitecture()), qPrintable(app.platformName()));
        bool passed = directory.isValid();
        for (int interval : {0, 1, 300})
            if (!typingDuringSave(app, directory.path(), interval)) passed = false;
        return passed ? 0 : 1;
    }
    if (!directory.isValid() || !exercise(app, directory.path(), 3371)
        || !exercise(app, directory.path(), 25092) || !exercise(app, directory.path(), 25092, true)) {
        std::fprintf(stderr, "Resizing failed to show and preserve typed text at the last crumb.\n");
        return 1;
    }
    return 0;
}
