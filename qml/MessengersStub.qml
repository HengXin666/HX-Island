// MessengersStub: the `messengers` provider's QML face (docs: r4 MSG-CONTRACT) serving the contract's fixture, for the
// UI and its shots until the C++ provider (SNI + notifications) lands: HX_ISLAND_FAKE_MESSENGERS=1 makes main.cpp hand
// this to the island; ShotStage makes its own. 2 WeChat (multi-open) + 1 QQ, the first two unread, as
// tests/fixtures/messengers.json. Same API as the provider: instances, anyUnread, arrived(id, app), activate(id).
import QtQuick

QtObject {
    id: stub
    property var instances: [
        { id: "wechat:1", app: "wechat", index: 1, unread: true, count: -1, icon: "" },
        { id: "wechat:2", app: "wechat", index: 2, unread: true, count: -1, icon: "" },
        { id: "qq:1", app: "qq", index: 1, unread: false, count: -1, icon: "" }
    ]
    readonly property bool anyUnread: instances.some(i => i.unread)
    property string lastActivated: ""
    signal arrived(string id, string app)

    // raising an instance's window reads it (contract: cleared when we raise that instance)
    function activate(id) {
        lastActivated = id
        setUnread(id, false)
    }
    function setUnread(id, on) {
        instances = instances.map(i => i.id === id ? Object.assign({}, i, { unread: on }) : i)
    }
    // dev / tests: a message for `id` (unread + the edge light)
    function fire(id) {
        const i = instances.find(x => x.id === id)
        if (!i)
            return
        setUnread(id, true)
        arrived(id, i.app)
    }
}
