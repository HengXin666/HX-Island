// Shooter: walks the shots the QML stage lists (root.shotList()), lets each settle, then saves a window grab as PNG.
// Same scheme as HX-Hako GUI's shooter and the HX-UI-Qt gallery: prepareShot(shot), wait, grab, finishShot(shot)
#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class QQuickWindow;

namespace island {

class Shooter : public QObject {
    Q_OBJECT
public:
    Shooter(QQuickWindow *window, QObject *stage, QString dir, QObject *parent = nullptr);
    void start();

signals:
    void finished(int failures);

private:
    void next();
    void grab(const QVariantMap &shot);
    QQuickWindow *window_;
    QObject *stage_;
    QString dir_;
    QVariantList shots_;
    int index_ = 0;
    int failures_ = 0;
};

} // namespace island
