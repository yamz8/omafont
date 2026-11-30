#pragma once

#include <QVariantMap>

#include "filepicker.h"

class QDBusPendingCallWatcher;

// Portal file chooser, copied from Omacut (MIT, David Heinemeier Hansson).
// It closes a request the portal never answers and ignores a reply that
// arrives for a dialog the user already replaced, so a stuck chooser cannot
// wedge the next one. Filters and titles are Omafont's.
class PortalFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr);
    ~PortalFilePicker() override;

    void openProject(const QUrl &folder) override;
    void saveProject(const QUrl &suggested) override;
    void exportFont(const QUrl &suggested) override;

private slots:
    void handleResponse(uint response, const QVariantMap &results);

private:
    enum class Action { None, Open, Save, Export };

    void requestFile(const QString &method, const QString &title, QVariantMap options, Action action);
    bool connectToRequestPath(const QString &path);
    void clearPending();
    void closePendingRequest();

    QString m_pendingPath;
    Action m_pendingAction = Action::None;
    int m_pendingGeneration = 0;
    QDBusPendingCallWatcher *m_pendingWatcher = nullptr;
};
