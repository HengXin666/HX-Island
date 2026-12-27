// StatusNotifierItem and com.canonical.dbusmenu calls through Plasma's QML D-Bus bindings. An item is addressed as
// the tray model's DataEngineSource, "<bus name><object path>"
.pragma library
.import org.kde.plasma.workspace.dbus as DBus

var ITEM = "org.kde.StatusNotifierItem";
var MENU = "com.canonical.dbusmenu";

function split(address) {
    const i = address.indexOf("/");
    return i < 0 ? { service: address, path: "/StatusNotifierItem" } : { service: address.slice(0, i), path: address.slice(i) };
}

function call(service, path, iface, member, args, signature, done) {
    const reply = DBus.SessionBus.asyncCall({ service: service, path: path, iface: iface, member: member,
                                              arguments: args, signature: signature });
    if (done)
        reply.finished.connect(function () { done(reply); });
}

// the bindings hand back value types ({ value } per basic type); JSON flattens them, unwrap gives plain JS
function unwrap(v) {
    if (Array.isArray(v))
        return v.map(unwrap);
    if (v !== null && typeof v === "object") {
        const keys = Object.keys(v);
        if (keys.length === 1 && keys[0] === "value")
            return unwrap(v.value);
        const out = {};
        for (const k of keys)
            out[k] = unwrap(v[k]);
        return out;
    }
    return v;
}

function plain(v) {
    return v === undefined ? undefined : unwrap(JSON.parse(JSON.stringify(v)));
}

// Activate, SecondaryActivate or ContextMenu at a screen point; done(ok) tells whether the app took it
function click(address, method, x, y, done) {
    const a = split(address);
    call(a.service, a.path, ITEM, method, [new DBus.int32(Math.round(x)), new DBus.int32(Math.round(y))], "(ii)",
         function (r) { if (done) done(!r.isError); });
}

function scroll(address, delta, orientation) {
    if (delta === 0)
        return;
    const a = split(address);
    call(a.service, a.path, ITEM, "Scroll", [new DBus.int32(delta), orientation], "(is)");
}

// done(menu object path, or "" when the item has no dbusmenu)
function menuPath(address, done) {
    const a = split(address);
    call(a.service, a.path, "org.freedesktop.DBus.Properties", "Get", [ITEM, "Menu"], "(ss)", function (r) {
        const p = r.isError ? "" : String(plain(r.value) || "");
        done(p === "" || p === "/" || p === "/NO_DBUSMENU" ? "" : p);
    });
}

function cleanLabel(label) {
    return String(label || "").replace(/__/g, "\u0000").replace(/_/g, "").replace(/\u0000/g, "_");
}

function shortcut(s) {
    if (!Array.isArray(s) || s.length === 0)
        return "";
    return s.map(function (chord) {
        return (Array.isArray(chord) ? chord : [chord]).map(function (k) { return k === "Control" ? "Ctrl" : String(k); }).join("+");
    }).join(", ");
}

// a GetLayout node [id, props, children] as a menu entry the popup draws
function entry(node) {
    const p = node[1] || {};
    const kids = (node[2] || []).map(entry).filter(function (e) { return e.visible; });
    const toggle = p["toggle-type"] === "checkmark" || p["toggle-type"] === "radio" ? p["toggle-type"] : "";
    return {
        id: node[0],
        label: cleanLabel(p.label),
        visible: p.visible !== false,
        enabled: p.enabled !== false,
        separator: p.type === "separator",
        toggle: toggle,
        checked: toggle !== "" && p["toggle-state"] === 1,
        iconName: p["icon-name"] || "",
        shortcut: shortcut(p.shortcut),
        submenu: p["children-display"] === "submenu" || kids.length > 0,
        children: kids,
    };
}

// done(root entry or null): AboutToShow, then the whole layout
function layout(service, path, done) {
    call(service, path, MENU, "AboutToShow", [new DBus.int32(0)], "(i)");
    call(service, path, MENU, "GetLayout", [new DBus.int32(0), new DBus.int32(-1), []], "(iias)", function (r) {
        const v = r.isError ? null : plain(r.values);
        done(v && Array.isArray(v[1]) ? entry(v[1]) : null);
    });
}

// done(needs a fresh layout)
function aboutToShow(service, path, id, done) {
    call(service, path, MENU, "AboutToShow", [new DBus.int32(id)], "(i)", function (r) {
        done(!r.isError && plain(r.value) === true);
    });
}

function event(service, path, id, name) {
    call(service, path, MENU, "Event", [new DBus.int32(id), name, new DBus.variant(""),
                                        new DBus.uint32(0)], "(isvu)");
}
