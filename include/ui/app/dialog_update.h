#pragma once

#include <QDialog>
#include <QUrl>
#include <functional>

class DialogUpdate : public QDialog {
    Q_OBJECT

public:
    DialogUpdate(const QString &version, bool preRelease, const QString &notes, const QUrl &releaseUrl, bool canUpdate,
                 const QString &notice, QWidget *parent = nullptr);

    static void check(QWidget *parent, bool previews, const std::function<void()> &quitForUpdate);

signals:
    void updateRequested();
};
