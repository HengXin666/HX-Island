// TrayMenuClient: the com.canonical.dbusmenu of the one item whose menu is open. GetLayout(0, -1) on open and after
// LayoutUpdated / ItemsPropertiesUpdated (coalesced 30 ms), AboutToShow before a submenu shows (re-reads when the
// app says it changed), Event "clicked" / "opened" / "closed". Lives only while the menu is open
#pragma once

#include <QObject>
#include <QString>
#include <QTimer>

#include "tray_types.h"

namespace island {

class TrayMenuClient : public QObject {
    Q_OBJECT
public:
    TrayMenuClient(QString service, QString path, QObject *parent = nullptr);
    ~TrayMenuClient() override;
    void load();
    void aboutToShow(int id);
    void event(int id, const QString &eventId);

signals:
    void layoutReady(const island::DbusMenuLayout &root);

private slots:
    void onLayoutUpdated(uint revision, int parent);
    void onItemsPropertiesUpdated();

private:
    QString service_;
    QString path_;
    QTimer reload_;
    bool closedSent_ = false;
};

} // namespace island
