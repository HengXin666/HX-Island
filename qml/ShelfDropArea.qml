// ShelfDropArea: takes files dragged from other apps (text/uri-list). `over` is true while such a drag is on it; a
// drag slipping off for less than 250 ms (the shape growing under it) does not count as leaving. `refuse` turns a drag
// away (one that started on the island itself, an approval waiting).
//   ShelfDropArea { anchors.fill: parent; refuse: view.dragging; onFilesDropped: urls => hub.activate(...) }
import QtQuick

DropArea {
    id: root
    property bool refuse: false
    property bool over: false
    signal filesDropped(var urls) // url strings
    keys: ["text/uri-list"]

    Timer { id: leave; interval: 250; onTriggered: root.over = false }
    onEntered: drag => {
        if (root.refuse || !drag.hasUrls) {
            drag.accepted = false
            return
        }
        drag.accept(Qt.CopyAction)
        leave.stop()
        root.over = true
    }
    onExited: leave.restart()
    onDropped: drop => {
        leave.stop()
        root.over = false
        const urls = drop.urls.map(u => u.toString())
        if (!urls.length)
            return
        drop.accept(Qt.CopyAction)
        root.filesDropped(urls)
    }
}
