// The desktop's own location, asked once through the xdg-desktop-portal Location portal (GeoClue behind it, KDE's
// 定位 permission decides): CreateSession (accuracy City) -> Start -> the first LocationUpdated -> Session.Close.
// Read-only use of the portal: nothing is configured or restarted. It never looks at the network path, so a proxy
// exit can not move the island to the proxy's city (#69). No answer within the timeout, the user said no, or no
// portal on the bus: done(std::nullopt), and the weather card asks for a city instead of guessing.
#pragma once

#include <QDBusMessage>
#include <QObject>
#include <QTimer>
#include <functional>
#include <optional>

namespace island {

struct GeoFix {
    double lat = 0;
    double lon = 0;
};

class PortalLocation : public QObject {
    Q_OBJECT
public:
    using Done = std::function<void(std::optional<GeoFix>)>;
    explicit PortalLocation(QObject *parent = nullptr);
    ~PortalLocation() override;
    // one fix; a second call while one is running only replaces who is told
    void request(Done done, int timeoutMs = 20000);

private slots:
    void onUpdated(const QDBusMessage &msg);
    void onResponse(const QDBusMessage &msg);

private:
    void finish(std::optional<GeoFix> fix);
    void closeSession();

    Done m_done;
    QString m_session;
    QString m_requestPath;
    QTimer m_timeout;
};

} // namespace island
