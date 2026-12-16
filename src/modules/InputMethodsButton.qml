import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import org.mauikit.controls as Maui

ToolButton
{
    id: control

    property var popup
    readonly property var client: inputMethodsClient
    readonly property color activeContentColor: control.icon.color

    display: ToolButton.IconOnly
    down: pressed || _leftClickArea.pressed || _rightClickArea.pressed
    padding: Maui.Style.space.small
    ToolTip.visible: false
    ToolTip.text: ""

    onClicked:
    {
        valenzBridge.refreshKeyboardLayouts()
        if (popup) popup.toggleFromAnchor(control, true)
    }

    MouseArea
    {
        id: _leftClickArea
        parent: control
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: parent.width / 2
        z: control.contentItem.z + 1
        preventStealing: true
        onClicked: control.clicked()
    }

    MouseArea
    {
        id: _rightClickArea
        parent: control
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: parent.width / 2
        z: control.contentItem.z + 1
        preventStealing: true
        onClicked:
        {
            control.client.refresh()
            if (control.popup) control.popup.toggleFromAnchor(control, false)
        }
    }

    contentItem: RowLayout
    {
        spacing: Maui.Style.iconSizes.small

        Item
        {
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: Maui.Style.iconSizes.small
            implicitHeight: Maui.Style.iconSizes.small

            Maui.Icon
            {
                anchors.centerIn: parent
                width: Maui.Style.iconSizes.small
                height: Maui.Style.iconSizes.small
                source: "maui-settings-input"
                color: control.activeContentColor
            }
        }

        Item
        {
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: Maui.Style.iconSizes.small
            implicitHeight: Maui.Style.iconSizes.small

            Maui.Icon
            {
                anchors.centerIn: parent
                width: Maui.Style.iconSizes.small
                height: Maui.Style.iconSizes.small
                source: "valenz-input-method-select"
                color: control.activeContentColor
            }
        }
    }
}
