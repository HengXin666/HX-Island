// Plasma tray takeover scripts (tray_plasma.h). The scripts use only the documented Plasma scripting API: panels(),
// widgets(type), readConfig / writeConfig / currentConfigGroup, desktopById() for the tray's inner containment
// (config key SystrayContainmentId, absent on Plasma 6.8 where the applet holds the config), reloadConfig()
#include "tray_plasma.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "config.h"

namespace island::plasma {

namespace {

// iterates every system tray's config holder as `st`, with General as its config group. Older Plasma keeps the
// tray's config in an inner containment the applet names by SystrayContainmentId; Plasma 6.8 has no such key and
// keeps hiddenItems / shownItems in the applet's own General group
const char *kForEachTray = R"JS(
function forEachTray(fn) {
  var ps = panels();
  for (var i = 0; i < ps.length; ++i) {
    var ws = ps[i].widgets("org.kde.plasma.systemtray");
    for (var j = 0; j < ws.length; ++j) {
      var sid = ws[j].readConfig("SystrayContainmentId");
      var st = sid === undefined || sid === null || String(sid) === "" ? ws[j] : desktopById(Number(sid));
      if (!st) continue;
      st.currentConfigGroup = ["General"];
      fn(st);
    }
  }
}
function asList(v) {
  if (v === undefined || v === null || v === "") return [];
  return Array.isArray(v) ? v : String(v).split(",");
}
)JS";

QString jsonList(const QStringList &l) {
    return QString::fromUtf8(QJsonDocument(QJsonArray::fromStringList(l)).toJson(QJsonDocument::Compact));
}

} // namespace

QString backupScript() {
    return QString::fromLatin1(kForEachTray) + QStringLiteral(R"JS(
var out = [];
forEachTray(function (st) {
  out.push({ containment: st.id, hiddenItems: asList(st.readConfig("hiddenItems")),
             shownItems: asList(st.readConfig("shownItems")), showAllItems: String(st.readConfig("showAllItems")),
             disabledStatusNotifiers: asList(st.readConfig("disabledStatusNotifiers")) });
});
print(JSON.stringify(out));
)JS");
}

QString hideScript(const QStringList &ids, const QStringList &keep) {
    return QString::fromLatin1(kForEachTray) + QStringLiteral("var ids = %1;\nvar keep = %2;\n").arg(jsonList(ids), jsonList(keep)) +
           QStringLiteral(R"JS(
var n = 0;
forEachTray(function (st) {
  var hidden = asList(st.readConfig("hiddenItems"));
  var disabled = asList(st.readConfig("disabledStatusNotifiers"));
  ids.forEach(function (id) {
    if (keep.indexOf(id) >= 0) return;
    if (hidden.indexOf(id) < 0) hidden.push(id);
    if (disabled.indexOf(id) < 0) disabled.push(id);
  });
  var shown = asList(st.readConfig("shownItems")).filter(function (id) { return hidden.indexOf(id) < 0; });
  st.writeConfig("hiddenItems", hidden);
  st.writeConfig("disabledStatusNotifiers", disabled);
  st.writeConfig("shownItems", shown);
  st.writeConfig("showAllItems", false);
  st.reloadConfig();
  n++;
});
print(n);
)JS");
}

QString restoreScript(const QByteArray &backupJson) {
    const QJsonDocument doc = QJsonDocument::fromJson(backupJson);
    if (!doc.isArray() || doc.array().isEmpty())
        return {};
    for (const QJsonValue &v : doc.array())
        if (!v.isObject() || !v.toObject().contains(QStringLiteral("containment")))
            return {};
    return QString::fromLatin1(kForEachTray) +
           QStringLiteral("var saved = %1;\n").arg(QString::fromUtf8(doc.toJson(QJsonDocument::Compact))) +
           QStringLiteral(R"JS(
var n = 0;
forEachTray(function (st) {
  saved.forEach(function (s) {
    if (s.containment !== st.id) return;
    st.writeConfig("hiddenItems", s.hiddenItems);
    st.writeConfig("shownItems", s.shownItems);
    st.writeConfig("showAllItems", s.showAllItems === "true");
    if (Array.isArray(s.disabledStatusNotifiers)) st.writeConfig("disabledStatusNotifiers", s.disabledStatusNotifiers);
    st.reloadConfig();
    n++;
  });
});
print(n);
)JS");
}

QByteArray withDisabled(const QByteArray &backupJson, const QByteArray &liveJson) {
    const QString key = QStringLiteral("disabledStatusNotifiers");
    QJsonArray saved = QJsonDocument::fromJson(backupJson).array();
    const QJsonArray live = QJsonDocument::fromJson(liveJson).array();
    bool changed = false;
    for (qsizetype i = 0; i < saved.size(); ++i) {
        QJsonObject s = saved[i].toObject();
        if (s.contains(key))
            continue;
        QJsonArray now;
        for (const QJsonValue &l : live)
            if (l.toObject().value(QStringLiteral("containment")) == s.value(QStringLiteral("containment")))
                now = l.toObject().value(key).toArray();
        s.insert(key, now);
        saved[i] = s;
        changed = true;
    }
    return changed ? QJsonDocument(saved).toJson(QJsonDocument::Compact) : backupJson;
}

QString backupPath() {
    return expandPath(QStringLiteral("$XDG_CONFIG_HOME/hx-island/plasma-tray-backup.json"));
}

} // namespace island::plasma
