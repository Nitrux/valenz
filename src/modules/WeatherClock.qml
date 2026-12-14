import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import org.mauikit.controls as Maui

ToolButton
{
    id: weatherClock

    property string clockText: ""
    property string clockPeriodText: ""
    property string dateText: ""
    property string weatherIconName: "weather-clear"
    property string weatherTemperature: ""
    property string weatherLocationName: ""
    property int weatherTemperatureTrend: 0
    property Item popupAnchorMarker: _popupAnchorMarker

    padding: 0
    horizontalPadding: Maui.Style.radiusV
    implicitWidth: _clockWeatherGrid.implicitWidth + leftPadding + rightPadding
    implicitHeight: _clockWeatherGrid.implicitHeight

    Item
    {
        id: _popupAnchorMarker
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.bottom
        width: 1
        height: 1
        visible: true

        Rectangle
        {
            anchors.fill: parent
            visible: false
            color: "#ff3b30"
        }
    }

    contentItem: GridLayout
    {
        id: _clockWeatherGrid
        columns: 2
        columnSpacing: Maui.Style.space.small
        rowSpacing: 0

        RowLayout
        {
            Layout.row: 0
            Layout.column: 0
            Layout.fillWidth: true
            spacing: Maui.Style.space.tiny / 2

            Label
            {
                Layout.fillWidth: true
                text: weatherClock.clockText
                color: weatherClock.icon.color
                font.weight: Font.DemiBold
                font.pointSize: Maui.Style.fontSizes.big
                horizontalAlignment: Text.AlignLeft
            }

            Label
            {
                text: weatherClock.clockPeriodText
                color: weatherClock.icon.color
                font.weight: Font.DemiBold
                font.pointSize: Maui.Style.fontSizes.big
                horizontalAlignment: Text.AlignRight
            }
        }

        Label
        {
            Layout.row: 1
            Layout.column: 0
            text: weatherClock.dateText
            color: weatherClock.down || weatherClock.checked ? weatherClock.icon.color : Maui.Theme.disabledTextColor
            font.pointSize: Maui.Style.fontSizes.tiny
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignRight
        }

        RowLayout
        {
            id: _weatherValueRow
            Layout.minimumWidth: implicitWidth
            Layout.fillWidth: true
            Layout.row: 0
            Layout.column: 1
            Layout.alignment: Qt.AlignVCenter
            spacing: Maui.Style.space.small

            Label
            {
                Layout.alignment: Qt.AlignVCenter
                Layout.minimumWidth: implicitWidth
                Layout.fillWidth: true
                text: weatherClock.weatherTemperature
                color: weatherClock.icon.color
                font.weight: Font.DemiBold
                font.pointSize: Maui.Style.fontSizes.big
            }

            Label
            {
                Layout.alignment: Qt.AlignVCenter
                Layout.minimumWidth: implicitWidth
                Layout.fillWidth: true
                text: weatherClock.weatherTemperatureTrend > 0 ? "↑" : weatherClock.weatherTemperatureTrend < 0 ? "↓" : "↔"
                font.pointSize: Maui.Style.fontSizes.big
                horizontalAlignment: Text.AlignHCenter
                color: weatherClock.pressed || weatherClock.down || weatherClock.checked
                       ? Maui.ColorUtils.contrastingTextColor(weatherClock.Maui.Theme.highlightColor)
                       : weatherClock.weatherTemperatureTrend > 0
                         ? Qt.rgba(Maui.Theme.highlightColor.r, Maui.Theme.highlightColor.g, Maui.Theme.highlightColor.b, 1)
                         : weatherClock.weatherTemperatureTrend < 0
                           ? Qt.rgba(Maui.Theme.positiveBackgroundColor.r, Maui.Theme.positiveBackgroundColor.g, Maui.Theme.positiveBackgroundColor.b, 1)
                           : weatherClock.icon.color
            }

            Maui.Icon
            {
                id: _weatherIcon
                Layout.alignment: Qt.AlignVCenter
                Layout.preferredWidth: 16
                Layout.preferredHeight: 16
                width: 16
                height: 16
                source: weatherClock.weatherIconName
                color: weatherClock.icon.color
            }
        }

        Label
        {
            Layout.row: 1
            Layout.column: 1
            Layout.maximumWidth: _weatherValueRow.implicitWidth
            text: weatherClock.weatherLocationName.length > 0
                  ? weatherClock.weatherLocationName : ""
            visible: text.length > 0
            elide: Text.ElideRight
            color: weatherClock.down || weatherClock.checked ? weatherClock.icon.color : Maui.Theme.disabledTextColor
            font.pointSize: Maui.Style.fontSizes.tiny
            horizontalAlignment: Text.AlignLeft
        }
    }
}
