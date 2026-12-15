import QtQuick
import QtQuick.Controls
import org.mauikit.controls as Maui

ToolButton
{
    id: control
    property var popup
    readonly property var client: inputMethodsClient
    readonly property string currentLabel: {
        for (const method of client.methods)
        {
            if (method.id !== client.current) continue
            if (!method.id.startsWith("keyboard-")) return method.label || ""

            const parts = method.id.substring("keyboard-".length).split("-")
            const layout = parts.shift()
            const abbreviation = layout === "latam" ? "LatAm" : layout.toUpperCase()
            const variant = parts.join(" ").replace(/_/g, " ").split(" ")
                .map(word => word.charAt(0).toUpperCase() + word.slice(1)).join(" ")
            return variant.length ? abbreviation + " " + variant : abbreviation
        }
        return ""
    }
    icon.name: "maui-settings-input"
    text: currentLabel
    display: ToolButton.TextBesideIcon
    font.pointSize: Maui.Style.fontSizes.small
    font.weight: Maui.Style.defaultFont.weight
    padding: Maui.Style.space.small
    Accessible.name: i18n("Input Methods")
    ToolTip.visible: false
    ToolTip.text: ""
    onClicked: {
        client.refresh()
        if (popup) popup.toggleFromAnchor(control)
    }
}
