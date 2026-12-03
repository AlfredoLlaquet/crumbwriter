#include "mainwindow.h"
#include "buildinfo.h"

#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFile>
#include <QLabel>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QShortcut>
#include <QUrl>
#include <QVBoxLayout>

namespace {
class AboutDialog final : public QDialog {
public:
    using QDialog::QDialog;
protected:
    bool event(QEvent *event) override
    {
        const auto type = event->type();
        // QDialog handles DeferredDelete by destroying this widget.
        if (type != QEvent::Resize && type != QEvent::LayoutRequest && type != QEvent::Show)
            return QDialog::event(event);
        const bool handled = QDialog::event(event);
        if (layout()) {
            const auto natural = layout()->totalMinimumSize();
            const int wrapped = layout()->totalHeightForWidth(qMax(width(), natural.width()));
            const QSize required(natural.width(), qMax(natural.height(), wrapped));
            if (minimumSize() != required) setMinimumSize(required);
        }
        return handled;
    }
};

class BadgeButton final : public QPushButton {
public:
    explicit BadgeButton(QWidget *parent) : QPushButton(parent) { refresh(); }
protected:
    void changeEvent(QEvent *event) override {
        QPushButton::changeEvent(event);
        if (event->type() == QEvent::PaletteChange) refresh();
    }
private:
    void refresh() {
        setIcon(QIcon(palette().window().color().lightness() < 128 ?
                      QStringLiteral(":/bsd-first/badge-dark.png") : QStringLiteral(":/bsd-first/badge.png")));
    }
};

class RepositoryLink final : public QLabel {
public:
    explicit RepositoryLink(QWidget *parent) : QLabel(parent) { updateLink(); }

protected:
    void changeEvent(QEvent *event) override
    {
        QLabel::changeEvent(event);
        if (event->type() == QEvent::PaletteChange) updateLink();
    }

private:
    void updateLink()
    {
        // Rich-text anchors can retain the HTML renderer's default blue.
        setText(QStringLiteral("<a href=\"%1\" style=\"color:%2\">%1</a>")
                    .arg(CrumbWriter::repository, palette().link().color().name()));
    }
};

void showLicense(QDialog *about)
{
    auto *dialog = about->findChild<QDialog *>("licenseDialog", Qt::FindDirectChildrenOnly);
    if (!dialog) {
        dialog = new QDialog(about);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setObjectName("licenseDialog");
        dialog->setWindowTitle(QObject::tr("Crumb Writer License — The Unlicense"));
        auto *layout = new QVBoxLayout(dialog);
        auto *text = new QPlainTextEdit(dialog);
        text->setAccessibleName(QObject::tr("Full license text"));
        text->setReadOnly(true);
        text->setTabChangesFocus(true);
        QFile license(":/license/LICENSE");
        if (license.open(QIODevice::ReadOnly | QIODevice::Text))
            text->setPlainText(QString::fromUtf8(license.readAll()));
        else
            text->setPlainText(QObject::tr("The license could not be read from this copy of Crumb Writer."));
        layout->addWidget(text);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
        QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
        QObject::connect(dialog, &QDialog::finished, about, [about] {
            if (about->isVisible()) about->activateWindow();
        });
        layout->addWidget(buttons);
        dialog->resize(QSize(660, 480).boundedTo(about->screen()->availableGeometry().size() * 0.85));
        text->setFocus(Qt::TabFocusReason);
    }
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}
}

void MainWindow::showAbout()
{
    if (!about_) {
        auto *dialog = new AboutDialog(this);
        about_ = dialog;
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setObjectName("aboutDialog");
        dialog->setWindowTitle(tr("About Crumb Writer"));
        auto *layout = new QVBoxLayout(dialog);
        layout->setContentsMargins(20, 18, 20, 16);
        layout->setSpacing(10);
        auto *title = new QLabel(tr("Crumb Writer %1").arg(CrumbWriter::version), dialog);
        auto font = title->font();
        font.setBold(true);
        font.setPointSizeF(title->fontInfo().pointSizeF() * 1.3);
        title->setFont(font);
        auto *badge = new BadgeButton(dialog);
        badge->setObjectName("bsdFirstBadge");
        badge->setAccessibleName(tr("BSD first — open the badge project"));
        badge->setToolTip(tr("BSD first — open the badge project (Alt+B)"));
        badge->setShortcut(QKeySequence(QStringLiteral("Alt+B")));
        badge->setIconSize(QSize(72, 72));
        badge->setFixedSize(badge->iconSize() + QSize(16, 16));
        badge->setFlat(true);
        badge->setAutoDefault(false);
        connect(badge, &QPushButton::clicked, dialog, [] {
            QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/AlfredoLlaquet/bsd-first")));
        });
        layout->addWidget(badge, 0, Qt::AlignHCenter);
        layout->addWidget(title);
        auto *statement = new QLabel(tr("This application was built and tested on BSD first to make it run well on as many operating systems as possible."), dialog);
        statement->setWordWrap(true);
        layout->addWidget(statement);
        layout->addWidget(new QLabel(tr("Created and directed by <b>Alfredo Llaquet-Alsina</b>. Implemented by <b>ChatGPT</b>."), dialog));
        layout->addWidget(new QLabel(tr("Qt %1").arg(qVersion()), dialog));
        auto *notice = new QLabel(tr("The Unlicense dedicates Crumb Writer’s original code, documentation, and Pretty Text format reference to the "
                                     "public domain. The editor is provided “as is,” without "
                                     "warranty. Writers retain their rights to their manuscripts."), dialog);
        notice->setObjectName("aboutLicenseSummary");
        notice->setWordWrap(true);
        layout->addWidget(notice);

        auto *link = new RepositoryLink(dialog);
        link->setObjectName("repositoryLink");
        link->setAccessibleName(tr("Crumb Writer GitHub repository"));
        link->setWordWrap(true);
        link->setTextInteractionFlags(Qt::TextBrowserInteraction);
        link->setFocusPolicy(Qt::StrongFocus);
        connect(link, &QLabel::linkActivated, dialog, [](const QString &url) {
            QDesktopServices::openUrl(QUrl(url));
        });
        // A label can receive initial focus before Qt selects its first anchor.
        auto *open = new QShortcut(link);
        open->setKeys({QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter)});
        open->setContext(Qt::WidgetShortcut);
        connect(open, &QShortcut::activated, link, [link] { link->linkActivated(CrumbWriter::repository); });
        layout->addWidget(link);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
        auto *license = buttons->addButton(tr("View &License"), QDialogButtonBox::ActionRole);
        license->setObjectName("viewLicense");
        license->setShortcut(QKeySequence(QStringLiteral("Alt+L")));
        connect(license, &QPushButton::clicked, dialog, [dialog] { showLicense(dialog); });
        buttons->button(QDialogButtonBox::Close)->setAutoDefault(false);
        connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
        layout->addWidget(buttons);
        const int available = dialog->screen()->availableGeometry().width();
        const int width = qMin(available, qMax(440, 58 * notice->fontMetrics().averageCharWidth()));
        dialog->resize(width, layout->totalHeightForWidth(width));
        link->setFocus(Qt::TabFocusReason);
    }
    about_->show();
    about_->raise();
    about_->activateWindow();
}
