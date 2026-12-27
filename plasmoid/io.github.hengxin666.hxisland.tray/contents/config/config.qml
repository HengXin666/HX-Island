import QtQuick
import org.kde.plasma.configuration

ConfigModel {
    ConfigCategory {
        name: i18n("常规")
        icon: "preferences-desktop-notification"
        source: "ConfigGeneral.qml"
    }
}
