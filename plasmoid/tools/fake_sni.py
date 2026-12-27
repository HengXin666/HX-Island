#!/usr/bin/python3
# Fake StatusNotifierWatcher plus a few StatusNotifierItems with dbusmenus, for the hidden plasmoidviewer session.
# Every Activate / SecondaryActivate / Scroll / ContextMenu / menu Event is appended to $FAKE_SNI_LOG
import os, sys, time
import dbus, dbus.service, dbus.mainloop.glib
from gi.repository import GLib

LOG = os.environ.get("FAKE_SNI_LOG", "/tmp/fake_sni.log")
W = "org.kde.StatusNotifierWatcher"
I = "org.kde.StatusNotifierItem"
M = "com.canonical.dbusmenu"
P = "org.freedesktop.DBus.Properties"


def log(*a):
    with open(LOG, "a") as f:
        f.write(" ".join(str(x) for x in a) + "\n")


def disc(size, argb, inner=None):
    # a filled round icon, ARGB32 network order; inner draws a lighter dot in the middle
    out = bytearray()
    c = (size - 1) / 2
    for y in range(size):
        for x in range(size):
            d = ((x - c) ** 2 + (y - c) ** 2) ** 0.5
            if d <= c:
                col = inner if inner and d <= c * 0.42 else argb
                out += bytes(col)
            else:
                out += b"\0\0\0\0"
    return dbus.Array([dbus.Struct((dbus.Int32(size), dbus.Int32(size), dbus.ByteArray(bytes(out))), signature=None)],
                      signature="(iiay)")


class Watcher(dbus.service.Object):
    def __init__(self, bus):
        super().__init__(bus, "/StatusNotifierWatcher")
        self.items = []

    @dbus.service.method(W, in_signature="s", sender_keyword="sender")
    def RegisterStatusNotifierItem(self, service, sender=None):
        addr = service if "/" in service else service + "/StatusNotifierItem"
        self.items.append(addr)
        self.StatusNotifierItemRegistered(addr)

    @dbus.service.method(W, in_signature="s")
    def RegisterStatusNotifierHost(self, service):
        self.StatusNotifierHostRegistered()

    @dbus.service.signal(W, signature="s")
    def StatusNotifierItemRegistered(self, s): pass

    @dbus.service.signal(W, signature="s")
    def StatusNotifierItemUnregistered(self, s): pass

    @dbus.service.signal(W, signature="")
    def StatusNotifierHostRegistered(self): pass

    @dbus.service.method(P, in_signature="ss", out_signature="v")
    def Get(self, iface, prop):
        return self.GetAll(iface)[prop]

    @dbus.service.method(P, in_signature="s", out_signature="a{sv}")
    def GetAll(self, iface):
        return {"RegisteredStatusNotifierItems": dbus.Array(self.items, signature="s"),
                "IsStatusNotifierHostRegistered": dbus.Boolean(True), "ProtocolVersion": dbus.Int32(0)}


class Menu(dbus.service.Object):
    def __init__(self, bus, path, name, entries):
        super().__init__(bus, path)
        self.name = name
        self.entries = entries  # [(id, label, props, children)]

    def node(self, e):
        eid, label, props, children = e
        p = {"label": label}
        p.update(props)
        if children:
            p["children-display"] = "submenu"
        return dbus.Struct((dbus.Int32(eid), dbus.Dictionary(p, signature="sv"),
                            dbus.Array([self.node(c) for c in children], signature="v")), signature="ia{sv}av")

    @dbus.service.method(M, in_signature="iias", out_signature="u(ia{sv}av)")
    def GetLayout(self, parent, depth, props):
        root = (0, "", {}, self.entries)
        return dbus.UInt32(1), self.node(root)

    @dbus.service.method(M, in_signature="isvu")
    def Event(self, eid, event, data, ts):
        log("menu", self.name, eid, event)

    @dbus.service.method(M, in_signature="a(isvu)", out_signature="ai")
    def EventGroup(self, events):
        for e in events:
            log("menu", self.name, int(e[0]), str(e[1]))
        return dbus.Array([], signature="i")

    @dbus.service.method(M, in_signature="i", out_signature="b")
    def AboutToShow(self, eid):
        log("menu", self.name, eid, "aboutToShow")
        return False

    @dbus.service.method(M, in_signature="ai", out_signature="aiai")
    def AboutToShowGroup(self, ids):
        return dbus.Array([], signature="i"), dbus.Array([], signature="i")

    @dbus.service.method(M, in_signature="aias", out_signature="a(ia{sv})")
    def GetGroupProperties(self, ids, props):
        return dbus.Array([], signature="(ia{sv})")

    @dbus.service.method(P, in_signature="ss", out_signature="v")
    def Get(self, iface, prop):
        return {"Version": dbus.UInt32(3), "Status": "normal"}[prop]

    @dbus.service.method(P, in_signature="s", out_signature="a{sv}")
    def GetAll(self, iface):
        return {"Version": dbus.UInt32(3), "Status": "normal"}


class Item(dbus.service.Object):
    def __init__(self, bus, spec):
        super().__init__(bus, "/StatusNotifierItem")
        self.spec = spec

    def props(self):
        s = self.spec
        tip = dbus.Struct(("", dbus.Array([], signature="(iiay)"), s.get("tipTitle", s["title"]), s.get("tip", "")),
                          signature="sa(iiay)ss")
        return {"Category": s.get("category", "ApplicationStatus"), "Id": s["id"], "Title": s["title"],
                "Status": s.get("status", "Active"), "WindowId": dbus.Int32(0),
                "IconName": s.get("iconName", ""), "IconPixmap": s.get("pixmap", dbus.Array([], signature="(iiay)")),
                "OverlayIconName": "", "OverlayIconPixmap": dbus.Array([], signature="(iiay)"),
                "AttentionIconName": "", "AttentionIconPixmap": dbus.Array([], signature="(iiay)"),
                "AttentionMovieName": "", "ToolTip": tip, "IconThemePath": "",
                "ItemIsMenu": dbus.Boolean(s.get("itemIsMenu", False)),
                "Menu": dbus.ObjectPath("/MenuBar" if s.get("menu") else "/NO_DBUSMENU")}

    @dbus.service.method(P, in_signature="ss", out_signature="v")
    def Get(self, iface, prop):
        return self.props()[prop]

    @dbus.service.method(P, in_signature="s", out_signature="a{sv}")
    def GetAll(self, iface):
        return self.props()

    @dbus.service.method(I, in_signature="ii")
    def Activate(self, x, y): log("activate", self.spec["id"], x, y)

    @dbus.service.method(I, in_signature="ii")
    def SecondaryActivate(self, x, y): log("secondary", self.spec["id"], x, y)

    @dbus.service.method(I, in_signature="ii")
    def ContextMenu(self, x, y): log("context", self.spec["id"], x, y)

    @dbus.service.method(I, in_signature="is")
    def Scroll(self, d, o): log("scroll", self.spec["id"], d, o)

    @dbus.service.signal(I, signature="")
    def NewIcon(self): pass

    @dbus.service.signal(I, signature="s")
    def NewStatus(self, s): pass


ITEMS = [
    {"id": "wechat", "title": "微信", "tip": "3 条新消息", "pixmap": disc(32, (255, 7, 193, 96), (255, 255, 255, 255)),
     "menu": [(1, "显示主窗口", {}, []), (2, "免打扰", {"toggle-type": "checkmark", "toggle-state": dbus.Int32(1)}, []),
              (3, "", {"type": "separator"}, []),
              (4, "设置", {}, [(41, "通知", {}, []), (42, "存储空间", {}, [])]),
              (5, "", {"type": "separator"}, []), (6, "退出微信", {"icon-name": "application-exit"}, [])]},
    {"id": "fcitx", "title": "输入法", "iconName": "input-keyboard", "tip": "拼音",
     "menu": [(1, "拼音", {"toggle-type": "radio", "toggle-state": dbus.Int32(1)}, []),
              (2, "英语", {"toggle-type": "radio", "toggle-state": dbus.Int32(0)}, []),
              (3, "", {"type": "separator"}, []), (4, "配置", {"icon-name": "configure"}, [])]},
    {"id": "HX ArchGuard", "title": "HX ArchGuard", "iconName": "security-high", "tip": "守护中",
     "menu": [(1, "打开面板", {}, []), (2, "暂停守护", {"enabled": False}, [])]},
    {"id": "ROG Control Center", "title": "ROG Control Center", "tip": "gpu mode = Ultimate",
     "pixmap": disc(32, (255, 214, 40, 57)), "menu": [(1, "显卡模式", {}, [(11, "Ultimate", {}, []), (12, "Hybrid", {}, [])])]},
    {"id": "magpie", "title": "Magpie", "pixmap": disc(32, (255, 52, 120, 246), (255, 180, 210, 255))},
    {"id": "HXLoLi Studio_hxloli-studio", "title": "HXLoLi Studio", "status": "NeedsAttention",
     "pixmap": disc(32, (255, 250, 140, 200)), "menu": [(1, "打开", {}, [])]},
    {"id": "plasmashell_microphone", "title": "麦克风", "iconName": "microphone-sensitivity-high"},
    {"id": "updates", "title": "软件更新", "iconName": "system-software-update", "status": "Passive"},
]


def main():
    dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
    bus = dbus.SessionBus()
    wname = dbus.service.BusName(W, bus)
    watcher = Watcher(bus)
    keep = [wname, watcher]
    count = int(os.environ.get("FAKE_SNI_COUNT", len(ITEMS)))
    for n, spec in enumerate(ITEMS[:count]):
        b = dbus.SessionBus(private=True)
        name = "org.kde.StatusNotifierItem-%d-%d" % (os.getpid(), n + 1)
        keep += [dbus.service.BusName(name, b), Item(b, spec)]
        if spec.get("menu"):
            keep.append(Menu(b, "/MenuBar", spec["id"], spec["menu"]))
        watcher.RegisterStatusNotifierItem(name)
    log("ready", count)
    GLib.MainLoop().run()


if __name__ == "__main__":
    main()
