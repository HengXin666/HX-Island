// SetSection: the column a settings section fills: egui's item spacing 5 between its cards and labels
// (daozai src/extras.rs:1759 settings_apply_style). `s` is SetRoot: s.val(path, fallback), s.put(path, v),
// s.moduleOn(key), s.setModule(key, on), s.go(section), s.openPage(key).
import QtQuick
import QtQuick.Layouts

ColumnLayout {
    property var s
    spacing: 5
}
