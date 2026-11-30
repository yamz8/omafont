#pragma once

#include <QList>
#include <QObject>
#include <QUrl>

// Open and save go through the desktop portal. Tests inject a fake so the
// window never waits on a dialog that is not there.
class FilePicker : public QObject {
    Q_OBJECT

public:
    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    ~FilePicker() override = default;

    virtual void openProject(const QUrl &folder) = 0;
    virtual void saveProject(const QUrl &suggested) = 0;
    virtual void exportFont(const QUrl &suggested) = 0;

    // English source text. Backend translates it; the picker does not, so a
    // language switch can rebuild the status line from the same words.
    static constexpr const char *unavailable = "The XDG desktop portal file chooser is not available.";
    static constexpr const char *listenFailed = "Could not listen for the portal file picker response.";
    static constexpr const char *callFailed = "The portal file picker failed: %1";

signals:
    void openSelected(const QUrl &url);
    void saveSelected(const QUrl &url);
    void exportSelected(const QUrl &url);
    void failed(const QString &reason, const QString &detail);
    // The user dismissed the dialog. Not a failure: nothing was chosen.
    void cancelled();
};
