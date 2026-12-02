#ifndef CRUMBWRITER_PREFERENCES_H
#define CRUMBWRITER_PREFERENCES_H

#include <QFont>
#include <QPalette>
#include <QPointer>
#include <QSettings>
#include <functional>

class QDialog;
class QStackedWidget;
class QWidget;
class ManuscriptOptions;
struct SynonymWritingSettings;

class Preferences {
public:
    explicit Preferences(const QString &file = {});
    QSettings &settings() { return settings_; }
    bool enabled(const QString &key) const;
    int saveDelay() const;
    QFont rawFont() const;
    QFont manuscriptFont() const;
    QPalette applyControlTheme() const;
    SynonymWritingSettings synonymSettings() const;
    QString lastDocument() const;
    void remember(const QString &path);
    void show(QWidget *parent, ManuscriptOptions *manuscript);
    void selectManuscript(QWidget *parent, ManuscriptOptions *manuscript);
    void setWritingFont(const QFont &font);
    std::function<void()> changed;
private:
    void set(const QString &key, const QVariant &value);
    QWidget *synonymPage(QWidget *parent);
    QSettings settings_;
    QPointer<QDialog> dialog_;
    QPointer<QStackedWidget> titlePages_, paragraphPages_;
    QPointer<ManuscriptOptions> currentManuscript_;
};

void showShortcutHelp(QWidget *parent);

#endif
