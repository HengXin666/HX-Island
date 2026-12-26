#include "ui/shooter.h"

#include <QDir>
#include <QImage>
#include <QQuickWindow>
#include <QTimer>

namespace island {

Shooter::Shooter(QQuickWindow *window, QObject *stage, QString dir, QObject *parent)
    : QObject(parent), window_(window), stage_(stage), dir_(std::move(dir)) {}

void Shooter::start() {
    QDir().mkpath(dir_);
    QVariant list;
    QMetaObject::invokeMethod(stage_, "shotList", Q_RETURN_ARG(QVariant, list));
    shots_ = list.toList();
    // let the first frame and fonts land
    QTimer::singleShot(600, this, &Shooter::next);
}

void Shooter::next() {
    if (index_ >= shots_.size()) {
        qInfo("[shooter] %d shots, %d failed", int(shots_.size()), failures_);
        emit finished(failures_);
        return;
    }
    const QVariantMap shot = shots_.at(index_).toMap();
    QMetaObject::invokeMethod(stage_, "prepareShot", Q_ARG(QVariant, shot));
    QTimer::singleShot(shot.value(QStringLiteral("wait"), 350).toInt(), this, [this, shot] { grab(shot); });
}

void Shooter::grab(const QVariantMap &shot) {
    const QImage img = window_->grabWindow();
    const QString path = dir_ + QLatin1Char('/') + shot.value(QStringLiteral("file")).toString() + QStringLiteral(".png");
    if (img.isNull() || !img.save(path)) {
        ++failures_;
        qWarning("[shooter] failed: %s", qPrintable(path));
    } else {
        qInfo("[shooter] %s", qPrintable(path));
    }
    QMetaObject::invokeMethod(stage_, "finishShot", Q_ARG(QVariant, shot));
    ++index_;
    QTimer::singleShot(60, this, &Shooter::next);
}

} // namespace island
