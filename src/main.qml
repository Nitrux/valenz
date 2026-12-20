
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import QtQuick.Effects

import org.mauikit.controls as Maui

Window
{
    id: root
    readonly property int barHeight: valenzBridge ? valenzBridge.barHeight : 56
    readonly property int barHeightClamped: Math.max(1, Math.min(barHeight, Screen.height > 0 ? Screen.height : barHeight))
    readonly property int barFrameInset: 6
    readonly property int barContentHeight: Math.max(0, barHeightClamped - (barFrameInset * 2))
    readonly property int barLayerSpacingTop: valenzBridge ? valenzBridge.barLayerSpacingTop : 0
    readonly property int barLayerSpacingBottom: valenzBridge ? valenzBridge.barLayerSpacingBottom : 0
    readonly property int barLayerSpacingLeft: valenzBridge ? valenzBridge.barLayerSpacingLeft : 0
    readonly property int barLayerSpacingRight: valenzBridge ? valenzBridge.barLayerSpacingRight : 0
    readonly property real popupSurfaceOpacity: 0.76
    readonly property color popupSurfaceColor: Qt.alpha(Maui.Theme.backgroundColor, root.popupSurfaceOpacity)
    readonly property int popupSurfaceRadius: Maui.Style.radiusV + 3
    readonly property int popupGap: 3
    property int notificationBubbleStackRevision: 0

    function popupTargetY()
    {
        if (!root.contentItem || !root.contentItem.mapToGlobal)
            return null

        const point = root.contentItem.mapToGlobal(0, root.height)
        if (point && isFinite(point.y))
            return point.y + root.popupGap

        return null
    }
    visible: !valenzBridge || !valenzBridge.focusedWindowFullscreen
    readonly property bool useDirectionalSpacing: barLayerSpacingTop > 0 || barLayerSpacingBottom > 0 || barLayerSpacingLeft > 0 || barLayerSpacingRight > 0
    width:
    {
        if (useDirectionalSpacing)
            return Math.max(0, Screen.width - barLayerSpacingLeft - barLayerSpacingRight)

        return Screen.width
    }
    x:
    {
        return 0
    }
    height: barHeightClamped
    minimumHeight: barHeightClamped
    maximumHeight: barHeightClamped
    flags: Qt.FramelessWindowHint | Qt.Tool
    title: i18n("Valenz")
    color: "transparent"

    Maui.WindowBlur
    {
        view: root
        geometry: Qt.rect(0, 0, root.width, barHeightClamped)
        windowRadius: root.popupSurfaceRadius
        enabled: true
    }
    function openCalendarPopup()
    {
        _calendarPopup.toggleFromAnchor()
    }

    function _notificationBubbles()
    {
        return [_notificationsBubble, _notificationsBubbleSecondary, _notificationsBubbleTertiary]
    }

    function _touchNotificationBubbleStackGeometry()
    {
        notificationBubbleStackRevision += 1
    }

    function notificationBubbleY(bubble, targetY)
    {
        const stackRevision = notificationBubbleStackRevision
        const bubbles = _notificationBubbles()
        const bubbleIndex = bubbles.indexOf(bubble)
        if (bubbleIndex <= 0)
            return targetY

        let stackedY = targetY
        for (let index = 0; index < bubbleIndex; ++index)
        {
            const previousBubble = bubbles[index]
            if (previousBubble.visible && !previousBubble._fadeOutPending)
            {
                const previousTargetY = index === 0
                        ? targetY
                        : notificationBubbleY(previousBubble, targetY)
                stackedY = previousTargetY + previousBubble.height + Maui.Style.space.small
            }
        }

        return stackedY
    }

    function _notificationBubbleMarkers()
    {
        return [_notificationsBubbleMarker, _notificationsBubbleSecondaryMarker, _notificationsBubbleTertiaryMarker]
    }

    function _notificationBubbleAnchorPointInContent()
    {
        const anchor = _notificationsCenterButton ? _notificationsCenterButton.popupAnchorMarker : null
        if (!anchor || !root.contentItem || !anchor.mapToItem)
            return null

        const point = anchor.mapToItem(root.contentItem, 0, 0)
        if (!point || !isFinite(point.x) || !isFinite(point.y))
            return null

        return point
    }

    function notificationBubbleMarkerX()
    {
        const stackRevision = notificationBubbleStackRevision
        const point = _notificationBubbleAnchorPointInContent()
        return point ? point.x : 0
    }

    function notificationBubbleMarkerY(index)
    {
        const stackRevision = notificationBubbleStackRevision
        const point = _notificationBubbleAnchorPointInContent()
        if (!point)
            return 0

        const bubbles = _notificationBubbles()
        let markerY = point.y + Maui.Style.space.small + _notificationsBubble._dropOffset
        for (let markerIndex = 0; markerIndex < index; ++markerIndex)
        {
            const bubble = bubbles[markerIndex]
            if (bubble.visible || bubble._openPending || bubble._fadeOutPending)
                markerY += bubble.height + Maui.Style.space.small
        }

        return markerY
    }

    function _notificationBubbleHostAnchorPointInScreen()
    {
        return _notificationBubbleAnchorPointInScreen()
    }

    function _notificationBubbleAnchorPointInScreen()
    {
        const point = _notificationBubbleAnchorPointInContent()
        if (!point)
            return null

        if (root.contentItem && root.contentItem.mapToGlobal)
        {
            const globalPoint = root.contentItem.mapToGlobal(point.x, point.y)
            if (globalPoint && isFinite(globalPoint.x) && isFinite(globalPoint.y))
                return globalPoint
        }

        const screenGeometry = root.screen && root.screen.geometry ? root.screen.geometry : null
        if (!screenGeometry || screenGeometry.width <= 0 || screenGeometry.height <= 0)
            return null

        return Qt.point(screenGeometry.x + root.barLayerSpacingLeft + point.x,
                        screenGeometry.y + root.barLayerSpacingTop + point.y)
    }

    function notificationBubbleHostVisible()
    {
        const anchorPoint = _notificationBubbleHostAnchorPointInScreen()
        if (!anchorPoint)
            return false

        const stackRevision = notificationBubbleStackRevision
        const bubbles = _notificationBubbles()
        for (let index = 0; index < bubbles.length; ++index)
        {
            const bubble = bubbles[index]
            if (bubble.visible || bubble._fadeOutPending)
                return true
        }

        return false
    }

    function notificationBubbleHostWidth()
    {
        const stackRevision = notificationBubbleStackRevision
        const bubbles = _notificationBubbles()
        let hostWidth = 0
        for (let index = 0; index < bubbles.length; ++index)
            hostWidth = Math.max(hostWidth, bubbles[index].width)
        return Math.max(hostWidth, _notificationsBubble._preferredPanelWidth)
    }

    function notificationBubbleHostY()
    {
        const stackRevision = notificationBubbleStackRevision
        const popupTargetY = root.popupTargetY ? root.popupTargetY() : null
        if (popupTargetY !== null)
            return popupTargetY

        const point = _notificationBubbleHostAnchorPointInScreen()
        return point ? point.y : 0
    }

    function notificationBubbleHostX()
    {
        const stackRevision = notificationBubbleStackRevision
        const point = _notificationBubbleHostAnchorPointInScreen()
        return point ? point.x - notificationBubbleHostWidth() : 0
    }

    function notificationBubbleHostBubbleY(index)
    {
        const stackRevision = notificationBubbleStackRevision
        const point = _notificationBubbleAnchorPointInContent()
        if (!point)
            return 0

        const baseY = _notificationsBubbleMarker.y
        return notificationBubbleMarkerY(index) - baseY
    }

    function notificationBubbleHostHeight()
    {
        const stackRevision = notificationBubbleStackRevision
        const point = _notificationBubbleAnchorPointInContent()
        if (!point)
            return 1

        const bubbles = _notificationBubbles()
        const baseY = _notificationsBubbleMarker.y
        let hostHeight = 0
        for (let index = 0; index < bubbles.length; ++index)
        {
            const bubble = bubbles[index]
            if (bubble.visible || bubble._openPending || bubble._fadeOutPending)
                hostHeight = Math.max(hostHeight, notificationBubbleMarkerY(index) - baseY + bubble.height)
        }

        return Math.max(1, hostHeight)
    }

    function notificationCenterHostVisible()
    {
        const stackRevision = notificationBubbleStackRevision
        return root.visible && _notificationsCenterPopup.visible && _notificationBubbleAnchorPointInScreen() !== null
    }

    function notificationCenterHostWidth()
    {
        return Math.max(1, _notificationsCenterPopup.width)
    }

    function notificationCenterHostX()
    {
        const stackRevision = notificationBubbleStackRevision
        const point = _notificationBubbleAnchorPointInScreen()
        return point ? point.x - notificationCenterHostWidth() : 0
    }

    function notificationCenterHostHeight()
    {
        return Math.max(1, _notificationsCenterPopup.height)
    }

    function notificationCenterHostY()
    {
        const stackRevision = notificationBubbleStackRevision
        const popupTargetY = root.popupTargetY ? root.popupTargetY() : null
        if (popupTargetY !== null)
            return popupTargetY

        const point = _notificationBubbleAnchorPointInScreen()
        return point ? point.y : 0
    }

    function configureNotificationCenterPopupAnchor()
    {
        if (!layerShellHelper || !layerShellHelper.configureQtPopupAnchor)
            return

        const point = _notificationBubbleAnchorPointInScreen()
        if (!point)
            return

        layerShellHelper.configureQtPopupAnchor(_notificationsCenterHost,
                                                root,
                                                Math.round(point.x - notificationCenterHostWidth()),
                                                Math.round(notificationCenterHostY()))
    }

    function closeTransientPopups(fromNotificationBubble)
    {
        if (_inputMethodsPopup.visible)
            _inputMethodsPopup.forceClose()

        if (_systemTray && _systemTray.closeTrayMenu)
            _systemTray.closeTrayMenu()

        const keepNotificationBubbles = !!fromNotificationBubble
        if (!keepNotificationBubbles)
        {
            const bubbles = _notificationBubbles()
            for (let index = 0; index < bubbles.length; ++index)
            {
                const bubble = bubbles[index]
                if (bubble.visible && bubble.forceClose)
                    bubble.forceClose()
                else if (bubble.visible)
                    bubble.close()
            }
        }

        if (_calendarPopup.visible && _calendarPopup.forceClose)
            _calendarPopup.forceClose()
        else if (_calendarPopup.visible)
            _calendarPopup.close()

        if (_notificationsCenterPopup.visible && _notificationsCenterPopup.forceClose)
            _notificationsCenterPopup.forceClose()
        else if (_notificationsCenterPopup.visible)
            _notificationsCenterPopup.close()

        if (_mprisSourcesPopup.visible && _mprisSourcesPopup.forceClose)
            _mprisSourcesPopup.forceClose()
        else if (_mprisSourcesPopup.visible)
            _mprisSourcesPopup.close()

        if (_controlCenterPopup.visible && _controlCenterPopup.forceClose)
            _controlCenterPopup.forceClose()
        else if (_controlCenterPopup.visible)
            _controlCenterPopup.close()

        if (_screenCapturePopup.visible && _screenCapturePopup.forceClose)
            _screenCapturePopup.forceClose()
        else if (_screenCapturePopup.visible)
            _screenCapturePopup.close()

        if (_workspaceMovePopup.visible && _workspaceMovePopup.forceClose)
            _workspaceMovePopup.forceClose()
        else if (_workspaceMovePopup.visible)
            _workspaceMovePopup.close()
    }

    function _showNotificationBubble(id, sourceName, messageText, timestampText, iconName, urgencyLevel, actionText, actionKey, actions, replyPlaceholderText, replySubmitButtonText)
    {
        const values = [id, sourceName, messageText, timestampText, iconName, urgencyLevel, actionText, actionKey, actions, replyPlaceholderText, replySubmitButtonText]
        const notificationId = Number(id)
        const critical = Number(urgencyLevel) >= 2
        const bubbles = _notificationBubbles()



        for (let index = 0; index < bubbles.length; ++index)
        {
            const bubble = bubbles[index]
            if (bubble.notificationId === notificationId && bubble.visible)
            {
                bubble.showNotification.apply(bubble, values)
                return
            }
        }

        let target = null
        for (let index = 0; index < bubbles.length; ++index)
        {
            const bubble = bubbles[index]
            if (!bubble.visible && !bubble._openPending && !bubble._fadeOutPending && bubble._pendingCriticalNotifications.length === 0)
            {
                target = bubble
                break
            }
        }

        if (!target && critical)
        {
            for (let index = 0; index < bubbles.length; ++index)
            {
                const bubble = bubbles[index]
                if (!bubble._openPending && bubble.urgencyLevel < 2)
                {
                    target = bubble
                    break
                }
            }
        }

        if (!target)
        {
            if (critical)
                bubbles[0].showNotification.apply(bubbles[0], values)
            return
        }

        target.showNotification.apply(target, values)
    }

    function _pointInsideItem(item, x, y)
    {
        if (!item || !item.visible || !item.width || !item.height)
            return false

        const point = item.mapFromItem(_barInner, x, y)
        return point && point.x >= 0 && point.y >= 0 && point.x <= item.width && point.y <= item.height
    }

    function _isPopupToggleArea(x, y)
    {
        return _pointInsideItem(_inputMethodsButton, x, y)
                || _pointInsideItem(_weatherClock, x, y)
                || _pointInsideItem(_notificationsCenterButton, x, y)
                || _pointInsideItem(_controlCenterButton, x, y)
                || _pointInsideItem(_screenCaptureButton, x, y)
    }

    function toggleMaximized()
    {
        // Valenz uses a fixed-height bar window, so maximize is a no-op.
    }

    function cleanText(value)
    {
        return String(value || "").trim()
    }

    function controlCenterIconMode()
    {
        const mode = String(valenzBridge ? valenzBridge.controlCenterIconMode : "system16").trim().toLowerCase()
        return (mode === "nerd") ? "nerd" : "system16"
    }

    function controlCenterScreenDpi()
    {
        if (root.screen && root.screen.pixelDensity > 0)
            return root.screen.pixelDensity * 25.4
        return Screen.pixelDensity * 25.4
    }

    function controlCenterButtonGlyphName(iconName)
    {
        switch (iconName)
        {
            case "network-wired": return "\uF0E8"
            case "network-wireless": return "\uF1EB"
            case "network-wireless-hotspot": return "\uF1EB"
            case "network-vpn": return "\uF023"
            case "network-cellular-3g": return "\uF10B"
            case "network-disconnect": return "\uF127"
            case "bluetooth-active": return "\uF293"
            case "bluetooth-disabled": return "\uF294"
            case "audio-volume-muted": return "\uF026"
            case "audio-volume-high": return "\uF028"
            case "audio-volume-medium": return "\uF027"
            case "audio-volume-low": return "\uF026"
            case "display-brightness": return "\uF185"
            case "battery": return "\uF240"
            case "battery-full": return "\uF240"
            case "battery-100": return "\uF240"
            case "battery-good": return "\uF241"
            case "battery-080": return "\uF241"
            case "battery-medium": return "\uF242"
            case "battery-060": return "\uF242"
            case "battery-040": return "\uF242"
            case "battery-low": return "\uF243"
            case "battery-caution": return "\uF243"
            case "battery-020": return "\uF243"
            case "battery-empty": return "\uF244"
            case "battery-missing": return "\uF244"
            case "battery-000": return "\uF244"
            case "battery-charging": return "\uEEA1"
            case "battery-full-charging": return "\uEEA1"
            case "battery-good-charging": return "\uEEA1"
            case "battery-medium-charging": return "\uEEA1"
            case "battery-low-charging": return "\uEEA1"
            case "battery-caution-charging": return "\uEEA1"
            case "battery-charging-080": return "\uEEA1"
            case "battery-charging-060": return "\uEEA1"
            case "battery-charging-040": return "\uEEA1"
            case "battery-charging-020": return "\uEEA1"
            case "power-profile-performance": return "\uF0E7"
            case "power-profile-balanced": return "\uEEB2"
            case "power-profile-power-saver": return "\uF06C"
            case "notifications": return "\uF0F3"
            case "notifications-disabled": return "\uF0A2"
            case "system-search": return "\uF002"
            case "edit-paste": return "\uF0EA"
            default: return "\uF128"
        }
    }

    function controlCenterButtonGlyph(iconName)
    {
        return root.controlCenterButtonGlyphName(iconName)
    }

    function controlCenterButtonGlyphColor(kind)
    {
        switch (kind)
        {
            case "network": return Maui.Theme.textColor
            case "bluetooth": return Maui.Theme.textColor
            case "volume": return Maui.Theme.textColor
            default: return Maui.Theme.textColor
        }
    }

    property date nowDateTime: new Date()
    readonly property string weatherIconName: root.cleanText(valenzBridge ? valenzBridge.weatherIconName : "weather-severe-alert")
    readonly property string weatherTemperature: root.cleanText(valenzBridge ? valenzBridge.weatherTemperature : "--°C")
    readonly property int weatherTemperatureTrend: valenzBridge ? valenzBridge.weatherTemperatureTrend : 0
    readonly property string weatherLocationName: root.cleanText(valenzBridge ? valenzBridge.weatherLocationName : "")
    readonly property string clockText: Qt.formatTime(nowDateTime, "hh:mm")
    readonly property string clockPeriodText: Qt.formatTime(nowDateTime, "AP")
    readonly property string dateText:
    {
        const locale = Qt.locale()
        const weekday = locale.dayName(nowDateTime.getDay(), Locale.ShortFormat)
        const month = locale.monthName(nowDateTime.getMonth(), Locale.ShortFormat)
        return weekday.charAt(0).toUpperCase() + weekday.slice(1) + " • "
                + month.charAt(0).toUpperCase() + month.slice(1) + " " + nowDateTime.getDate()
    }
    readonly property bool mprisModuleVisible: valenzBridge ? (valenzBridge.mprisAlwaysVisible || valenzBridge.mprisVisible) : true
    readonly property string controlCenterVolumePercentageText: root.cleanText(valenzBridge ? valenzBridge.controlCenterVolumePercentage : "")
    readonly property bool controlCenterBatteryCharging: valenzBridge ? valenzBridge.controlCenterBatteryCharging : false
    readonly property string controlCenterBatteryPercentageText: root.cleanText(valenzBridge ? valenzBridge.controlCenterBatteryPercentage : "")
    readonly property bool controlCenterBrightnessAvailable: valenzBridge ? valenzBridge.controlCenterBrightnessAvailable : false
    readonly property string controlCenterNetworkState:
    {
        const state = root.cleanText(valenzBridge ? valenzBridge.controlCenterNetworkState : "offline").toLowerCase()
        return (state === "wired" || state === "wireless" || state === "offline") ? state : "offline"
    }
    readonly property bool controlCenterBluetoothEnabled: valenzBridge ? valenzBridge.controlCenterBluetoothEnabled : false
    readonly property bool controlCenterBluetoothAvailable: valenzBridge ? valenzBridge.controlCenterBluetoothAvailable : false
    readonly property int controlCenterBluetoothConnectedDeviceCount: valenzBridge ? valenzBridge.controlCenterBluetoothConnectedDeviceCount : 0
    readonly property bool controlCenterVolumeMuted: valenzBridge ? valenzBridge.controlCenterVolumeMuted : false
    readonly property bool controlCenterBatteryAvailable: valenzBridge ? valenzBridge.controlCenterBatteryAvailable : false
    readonly property bool controlCenterBatteryOnAcPower: valenzBridge ? valenzBridge.controlCenterBatteryOnAcPower : false
    readonly property string controlCenterPowerProfileCurrent: root.cleanText(valenzBridge ? valenzBridge.controlCenterPowerProfileCurrent : "balanced").toLowerCase()
    readonly property string controlCenterNetworkIconName:
    {
        if (controlCenterNetworkState === "wired")
            return "network-wired"
        if (controlCenterNetworkState === "wireless")
            return "network-wireless"
        return "network-disconnect"
    }
    readonly property string controlCenterBluetoothIconName: controlCenterBluetoothEnabled ? "bluetooth-active" : "bluetooth-disabled"
    readonly property string controlCenterVolumeIconName:
    {
        let percentage = parseInt(root.controlCenterVolumePercentageText, 10)
        if (isNaN(percentage))
            percentage = 0
        percentage = Math.max(0, Math.min(100, percentage))

        if (root.controlCenterVolumeMuted || percentage <= 0)
            return "audio-volume-muted"
        if (percentage < 33)
            return "audio-volume-low"
        if (percentage < 66)
            return "audio-volume-medium"
        return "audio-volume-high"
    }
    readonly property string controlCenterBrightnessIconName: "display-brightness"
    readonly property string controlCenterPowerProfileIconName:
    {
        switch (controlCenterPowerProfileCurrent)
        {
            case "performance": return "power-profile-performance"
            case "power-saver": return "power-profile-power-saver"
            case "balanced":
            default: return "power-profile-balanced"
        }
    }
    readonly property string controlCenterBatteryIconName:
    {
        let percentage = parseInt(root.controlCenterBatteryPercentageText, 10)
        if (isNaN(percentage))
            percentage = 0
        percentage = Math.max(0, Math.min(100, percentage))

        if (root.controlCenterBatteryOnAcPower)
        {
            if (percentage >= 95) return "battery-full-charging"
            if (percentage >= 75) return "battery-good-charging"
            if (percentage >= 45) return "battery-medium-charging"
            if (percentage >= 20) return "battery-low-charging"
            return "battery-caution-charging"
        }

        if (percentage >= 95) return "battery-full"
        if (percentage >= 75) return "battery-good"
        if (percentage >= 45) return "battery-medium"
        if (percentage >= 20) return "battery-low"
        if (percentage > 0) return "battery-caution"
        return "battery-empty"
    }
    readonly property bool controlCenterUseSystemThemeIcons:
        {
            const mode = root.controlCenterIconMode()
            return mode !== "nerd"
        }


    Timer
    {
        interval: 1000
        repeat: true
        running: true
        onTriggered: root.nowDateTime = new Date()
    }


    ControlCenter
    {
        id: _controlCenterPopup
        title: i18n("Valenz Control Center")
        anchorButton: _controlCenterButton.popupAnchorMarker
        rootWindow: root
        overlayItem: root.contentItem
        bridge: valenzBridge
        useSystemThemeIcons: root.controlCenterUseSystemThemeIcons
        glyphForIcon: root.controlCenterButtonGlyph
        notificationsControllerRef: notificationsController
    }

    Window
    {
        id: _notificationsCenterHost
        color: "transparent"
        flags: Qt.FramelessWindowHint | Qt.Popup
        transientParent: root
        visible: root.notificationCenterHostVisible()
        x: root.notificationCenterHostX()
        y: root.notificationCenterHostY()
        width: root.notificationCenterHostWidth()
        height: root.notificationCenterHostHeight()

        onClosing: function(closeEvent)
        {
            closeEvent.accepted = false
            root.closeTransientPopups()
        }

        NotificationsCenter
        {
            id: _notificationsCenterPopup
            x: 0
            y: 0
            controller: notificationsController
            anchorButton: _notificationsCenterButton.popupAnchorMarker
            rootWindow: root
            overlayItem: root.contentItem
            useSystemThemeIcons: root.controlCenterUseSystemThemeIcons
            hostWindow: _notificationsCenterHost
        }
    }

    Item
    {
        id: _notificationsBubbleMarker
        property int bubbleIndex: 0
        x: root.notificationBubbleMarkerX()
        y: root.notificationBubbleMarkerY(bubbleIndex)
        opacity: 1
        visible: false

        Rectangle
        {
            anchors.centerIn: parent
            width: Maui.Style.units.gridUnit / 2
            height: width
            radius: width / 2
            color: "#ff1744"
            border.width: 1
            border.color: "white"
            z: 1000
        }
    }

    Item
    {
        id: _notificationsBubbleSecondaryMarker
        property int bubbleIndex: 1
        x: root.notificationBubbleMarkerX()
        y: root.notificationBubbleMarkerY(bubbleIndex)
        opacity: 1
        visible: false

        Rectangle
        {
            anchors.centerIn: parent
            width: Maui.Style.units.gridUnit / 2
            height: width
            radius: width / 2
            color: "#ff9100"
            border.width: 1
            border.color: "white"
            z: 1000
        }
    }

    Item
    {
        id: _notificationsBubbleTertiaryMarker
        property int bubbleIndex: 2
        x: root.notificationBubbleMarkerX()
        y: root.notificationBubbleMarkerY(bubbleIndex)
        opacity: 1
        visible: false

        Rectangle
        {
            anchors.centerIn: parent
            width: Maui.Style.units.gridUnit / 2
            height: width
            radius: width / 2
            color: "#ffea00"
            border.width: 1
            border.color: "white"
            z: 1000
        }
    }

    Connections
    {
        target: _notificationsCenterButton.popupAnchorMarker

        function onXChanged() { root._touchNotificationBubbleStackGeometry() }
        function onYChanged() { root._touchNotificationBubbleStackGeometry() }
        function onWidthChanged() { root._touchNotificationBubbleStackGeometry() }
        function onHeightChanged() { root._touchNotificationBubbleStackGeometry() }
    }

    Window
    {
        id: _notificationsBubbleHost
        color: "transparent"
        flags: Qt.ToolTip | Qt.FramelessWindowHint
        transientParent: root
        visible: root.notificationBubbleHostVisible()
        x: root.notificationBubbleHostX()
        y: root.notificationBubbleHostY()
        width: root.notificationBubbleHostWidth()
        height: root.notificationBubbleHostHeight()

        function bubbleY(index)
        {
            return root.notificationBubbleHostBubbleY(index)
        }

        onClosing: function(closeEvent)
        {
            closeEvent.accepted = false
            root.closeTransientPopups()
        }

        NotificationsBubble
        {
            id: _notificationsBubble
            anchorButton: _notificationsBubbleMarker
            anchorIsBubbleMarker: true
            hostWindow: _notificationsBubbleHost
            bubbleIndex: 0
            rootWindow: root
            overlayItem: root.contentItem
            controller: notificationsController
            notificationsPopup: _notificationsCenterPopup
            useSystemThemeIcons: root.controlCenterUseSystemThemeIcons
        }

        NotificationsBubble
        {
            id: _notificationsBubbleSecondary
            anchorButton: _notificationsBubbleSecondaryMarker
            anchorIsBubbleMarker: true
            hostWindow: _notificationsBubbleHost
            bubbleIndex: 1
            rootWindow: root
            overlayItem: root.contentItem
            controller: notificationsController
            notificationsPopup: _notificationsCenterPopup
            useSystemThemeIcons: root.controlCenterUseSystemThemeIcons
        }

        NotificationsBubble
        {
            id: _notificationsBubbleTertiary
            anchorButton: _notificationsBubbleTertiaryMarker
            anchorIsBubbleMarker: true
            hostWindow: _notificationsBubbleHost
            bubbleIndex: 2
            rootWindow: root
            overlayItem: root.contentItem
            controller: notificationsController
            notificationsPopup: _notificationsCenterPopup
            useSystemThemeIcons: root.controlCenterUseSystemThemeIcons
        }
    }

    ScreenCapturePopup
    {
        id: _screenCapturePopup
        title: i18n("Screen Capture")
        rootWindow: root
        bridge: valenzBridge
        overlayItem: root.contentItem
        anchorButton: _screenCaptureButton.popupAnchorMarker
        useSystemThemeIcons: root.controlCenterUseSystemThemeIcons
        glyphForIcon: root.controlCenterButtonGlyph
    }

    MprisSourcesPopup
    {
        id: _mprisSourcesPopup
        title: i18n("Valenz MPRIS Controls")
        rootWindow: root
        bridge: valenzBridge
        overlayItem: root.contentItem
        anchorItem: _mprisControl.popupAnchorMarker
        showPlaybackControls: _mprisControl.visible && _mprisControl.minimal
    }

    WorkspaceMovePopup
    {
        id: _workspaceMovePopup
        rootWindow: root
        bridge: valenzBridge
        overlayItem: root.contentItem
    }

    Window
    {
        id: _inputMethodsPopup

        property Item anchorItem
        property QtObject rootWindow: root
        property QtObject bridge: inputMethodsClient
        property bool keyboardLayoutsOnly: false
        readonly property string currentSelection: keyboardLayoutsOnly ? valenzBridge.currentKeyboardLayout : bridge.current
        readonly property var entries: keyboardLayoutsOnly ? valenzBridge.keyboardLayouts : bridge.methods
        property Item overlayItem: root.contentItem
        property int reopenGuardMs: 180
        property double _lastClosedAtMs: -1
        property int _geometryRevision: 0
        property bool _fadeOutPending: false
        property bool _panelOpen: false
        property string _pendingInputMethod: ""

        readonly property int _fadeInDurationMs: 25
        readonly property int _fadeOutDurationMs: 100
        readonly property int _baseUnit: Maui.Style.units.gridUnit
        readonly property int _margin: Math.max(Maui.Style.contentMargins, Maui.Style.space.medium)
        readonly property int _dropOffset: Maui.Style.space.small * 2
        readonly property int _panelInsetX: Maui.Style.space.small
        readonly property int _panelInsetY: Maui.Style.space.small
        readonly property color _panelColor: rootWindow ? rootWindow.popupSurfaceColor : Maui.Theme.backgroundColor
        readonly property int _preferredPanelWidth: Maui.Handy.isMobile ? _baseUnit * 12 : _baseUnit * 14
        readonly property int _rowHeight: Maui.Style.rowHeight
        readonly property int _availableHeightFromAnchor:
        {
            const screenGeometry = _screenGeometry()
            if (!screenGeometry || screenGeometry.height <= 0)
                return _preferredPanelHeight

            let targetY = Math.max(Maui.Style.toolBarHeightAlt, Maui.Style.units.gridUnit * 2) + _margin
            const popupTargetY = rootWindow && rootWindow.popupTargetY ? rootWindow.popupTargetY() : null
            if (popupTargetY !== null)
                targetY = popupTargetY
            else if (anchorItem)
            {
                const point = _anchorPointInScreen(0, 0)
                if (point)
                    targetY = point.y + _dropOffset
            }

            return Math.max(0, screenGeometry.height - Math.max(_margin, targetY) - _margin)
        }
        readonly property int _preferredPanelHeight:
            Math.min(Math.max(_rowHeight, Math.max(1, entries.length) * _rowHeight) + (_panelInsetY * 2), _baseUnit * 20)
        readonly property var methodsModel: entries.length ? entries : [{ id: "", name: keyboardLayoutsOnly
            ? i18n("No keyboard layouts available") : bridge && bridge.available ? i18n("No input methods enabled") : i18n("Input methods unavailable") }]

        Maui.Theme.colorSet: Maui.Theme.View

        color: "transparent"
        visible: false
        flags: Qt.FramelessWindowHint | Qt.Popup
        transientParent: rootWindow

        Shortcut
        {
            sequences: [ StandardKey.Cancel ]
            onActivated: _inputMethodsPopup.close()
        }

        onClosing: function(closeEvent)
        {
            if (_fadeOutPending)
                return

            closeEvent.accepted = false
            close()
        }

        function _touchGeometryRevision()
        {
            _geometryRevision += 1
        }

        function _anchorPointInScreen(offsetX, offsetY)
        {
            if (!anchorItem || !anchorItem.mapToGlobal)
                return null

            const point = anchorItem.mapToGlobal(offsetX, offsetY)
            return point && isFinite(point.x) && isFinite(point.y) ? point : null
        }

        function _screenGeometry()
        {
            const screen = rootWindow ? rootWindow.screen : null
            if (screen && screen.availableGeometry && screen.availableGeometry.width > 0 && screen.availableGeometry.height > 0)
                return screen.availableGeometry
            if (screen && screen.geometry && screen.geometry.width > 0 && screen.geometry.height > 0)
                return screen.geometry
            if (screen && screen.width > 0 && screen.height > 0)
                return Qt.rect(0, 0, screen.width, screen.height)
            if (screen && screen.virtualGeometry && screen.virtualGeometry.width > 0 && screen.virtualGeometry.height > 0)
                return screen.virtualGeometry

            return Qt.rect(0, 0, 0, 0)
        }

        function toggleFromAnchor(item, layoutsOnly)
        {
            if (visible && anchorItem === item && keyboardLayoutsOnly === layoutsOnly)
            {
                close()
                return
            }

            if (_lastClosedAtMs >= 0 && (Date.now() - _lastClosedAtMs) < reopenGuardMs)
                return

            if (visible)
                forceClose()

            anchorItem = item
            keyboardLayoutsOnly = layoutsOnly
            open()
        }

        function open()
        {
            if (visible)
                return

            if (rootWindow && rootWindow.closeTransientPopups)
                rootWindow.closeTransientPopups()

            _fadeOutPending = false
            _panelOpen = false
            visible = true
            requestActivate()
            Qt.callLater(function()
            {
                if (visible)
                    _panelOpen = true
            })
        }

        function close()
        {
            if (!visible)
                return

            _fadeOutPending = true
            _panelOpen = false
            _inputMethodsFadeouttimer.restart()
        }

        function forceClose()
        {
            _inputMethodsFadeouttimer.stop()
            _fadeOutPending = false
            _panelOpen = false
            visible = false
        }

        Timer
        {
            id: _inputMethodsFadeouttimer
            interval: _inputMethodsPopup._fadeOutDurationMs
            repeat: false
            onTriggered:
            {
                if (_inputMethodsPopup._fadeOutPending)
                {
                    _inputMethodsPopup._fadeOutPending = false
                    _inputMethodsPopup.visible = false
                }
            }
        }

        width:
        {
            const screenGeometry = _screenGeometry()
            if (!screenGeometry || screenGeometry.width <= 0)
                return _preferredPanelWidth

            return Math.min(_preferredPanelWidth, Math.max(0, screenGeometry.width - (_margin * 2)))
        }

        height: Math.min(_inputMethodsWorkspacelist.contentHeight + (_panelInsetY * 2), _availableHeightFromAnchor)

        onVisibleChanged:
        {
            if (visible)
            {
                _touchGeometryRevision()
                Qt.callLater(_touchGeometryRevision)
                _inputMethodsDeferredgeometryrefreshtimer.restart()
            }
            else
            {
                _inputMethodsFadeouttimer.stop()
                _panelOpen = false
                _lastClosedAtMs = Date.now()
                if (_pendingInputMethod.length)
                {
                    const id = _pendingInputMethod
                    _pendingInputMethod = ""
                    // Select after the popup releases focus to the previous input context.
                    Qt.callLater(function() { bridge.select(id) })
                }
            }
        }

        x:
        {
            const revision = _geometryRevision
            const screenGeometry = _screenGeometry()
            if (!screenGeometry || screenGeometry.width <= 0)
                return 0

            let targetX = _margin
            if (anchorItem)
            {
                const point = _anchorPointInScreen(0, 0)
                if (point)
                    targetX = point.x - (width / 2)
            }

            return Math.max(_margin, Math.min(screenGeometry.width - width - _margin, targetX))
        }

        y:
        {
            const revision = _geometryRevision
            const popupTargetY = rootWindow && rootWindow.popupTargetY ? rootWindow.popupTargetY() : null
            if (popupTargetY !== null)
                return Math.max(_margin, popupTargetY)

            const point = _anchorPointInScreen(0, 0)
            return point ? Math.max(_margin, point.y + _dropOffset) : _margin
        }

        Connections
        {
            target: _inputMethodsPopup.anchorItem
            function onXChanged() { _inputMethodsPopup._touchGeometryRevision() }
            function onYChanged() { _inputMethodsPopup._touchGeometryRevision() }
            function onWidthChanged() { _inputMethodsPopup._touchGeometryRevision() }
            function onHeightChanged() { _inputMethodsPopup._touchGeometryRevision() }
            function onVisibleChanged() { _inputMethodsPopup._touchGeometryRevision() }
        }

        Connections
        {
            target: _inputMethodsPopup.overlayItem
            function onWidthChanged() { _inputMethodsPopup._touchGeometryRevision() }
            function onHeightChanged() { _inputMethodsPopup._touchGeometryRevision() }
            function onXChanged() { _inputMethodsPopup._touchGeometryRevision() }
            function onYChanged() { _inputMethodsPopup._touchGeometryRevision() }
        }

        Connections
        {
            target: _inputMethodsPopup.rootWindow
            function onWidthChanged() { _inputMethodsPopup._touchGeometryRevision() }
            function onHeightChanged() { _inputMethodsPopup._touchGeometryRevision() }
            function onVisibilityChanged() { _inputMethodsPopup._touchGeometryRevision() }
            function onWindowStateChanged() { _inputMethodsPopup._touchGeometryRevision() }
        }

        Timer
        {
            id: _inputMethodsDeferredgeometryrefreshtimer
            interval: 32
            repeat: false
            onTriggered:
            {
                if (_inputMethodsPopup.visible)
                    _inputMethodsPopup._touchGeometryRevision()
            }
        }

        Rectangle
        {
            id: _inputMethodsPanel
            anchors.fill: parent
            opacity: 0
            scale: 0.97
            transformOrigin: Item.Center
            clip: true
            implicitWidth: _inputMethodsPopup.width
            implicitHeight: _inputMethodsWorkspacelist.contentHeight + (_inputMethodsPopup._panelInsetY * 2)
            radius: root.popupSurfaceRadius
            color: _inputMethodsPopup._panelColor
            border.width: Maui.Style.units.gridUnit / 20
            border.color: Qt.alpha(Maui.Theme.textColor, 0.10)
            states: [
                State
                {
                    name: "open"
                    when: _inputMethodsPopup._panelOpen
                    PropertyChanges { target: _inputMethodsPanel; opacity: 1; scale: 1 }
                },
                State
                {
                    name: "closed"
                    when: !_inputMethodsPopup._panelOpen
                    PropertyChanges { target: _inputMethodsPanel; opacity: 0; scale: 0.97 }
                }
            ]
            transitions: Transition
            {
                reversible: true
                NumberAnimation
                {
                    properties: "opacity,scale"
                    duration: _inputMethodsPopup._panelOpen ? _inputMethodsPopup._fadeInDurationMs : _inputMethodsPopup._fadeOutDurationMs
                    easing.type: Easing.InOutCubic
                }
            }
            layer.enabled: visible && GraphicsInfo.api !== GraphicsInfo.Software
            layer.effect: MultiEffect
            {
                autoPaddingEnabled: true
                shadowEnabled: false
                shadowColor: "#80000000"
            }

            Flickable
            {
                anchors.fill: parent
                anchors.leftMargin: _inputMethodsPopup._panelInsetX
                anchors.rightMargin: _inputMethodsPopup._panelInsetX
                anchors.topMargin: _inputMethodsPopup._panelInsetY
                anchors.bottomMargin: _inputMethodsPopup._panelInsetY
                contentWidth: width
                contentHeight: _inputMethodsWorkspacelist.contentHeight
                boundsBehavior: Flickable.StopAtBounds
                clip: true
                interactive: contentHeight > height

                ListView
                {
                    id: _inputMethodsWorkspacelist
                    width: parent.width
                    model: _inputMethodsPopup.methodsModel
                    clip: true
                    height: contentHeight
                    spacing: Maui.Style.space.small
                    boundsBehavior: Flickable.StopAtBounds
                    interactive: false
                    implicitHeight: contentHeight

                    delegate: Rectangle
                    {
                        required property var modelData
                        width: ListView.view ? ListView.view.width : _inputMethodsPopup._preferredPanelWidth
                        height: Math.max(_inputMethodsPopup._rowHeight, _inputMethodRowLayout.implicitHeight + Maui.Style.space.tiny * 2)
                        radius: Maui.Style.radiusV
                        color: modelData.id === _inputMethodsPopup.currentSelection
                               ? Qt.alpha(Maui.Theme.highlightColor, 0.22)
                               : hoveredArea.containsMouse ? Qt.alpha(Maui.Theme.hoverColor, 0.7)
                                                           : Maui.Theme.alternateBackgroundColor
                        border.width: Maui.Style.units.gridUnit / 20
                        border.color: modelData.id === _inputMethodsPopup.currentSelection
                                      ? Qt.alpha(Maui.Theme.highlightColor, 0.65)
                                      : Qt.alpha(Maui.Theme.textColor, 0.10)

                        MouseArea
                        {
                            id: hoveredArea
                            anchors.fill: parent
                            z: 1
                            hoverEnabled: true
                            enabled: modelData.id.length > 0 && modelData.id !== _inputMethodsPopup.currentSelection
                            onClicked:
                            {
                                if (_inputMethodsPopup.keyboardLayoutsOnly)
                                    valenzBridge.selectKeyboardLayout(modelData.id)
                                else
                                    _inputMethodsPopup._pendingInputMethod = modelData.id
                                _inputMethodsPopup.close()
                            }
                        }

                        RowLayout
                        {
                            id: _inputMethodRowLayout
                            anchors.fill: parent
                            anchors.leftMargin: Maui.Style.space.medium
                            anchors.rightMargin: Maui.Style.space.medium
                            anchors.topMargin: Maui.Style.space.tiny
                            anchors.bottomMargin: Maui.Style.space.tiny
                            spacing: Maui.Style.space.small

                            Label
                            {
                                Layout.fillWidth: true
                                text: modelData.name
                                color: Maui.Theme.textColor
                                font.weight: Font.DemiBold
                                elide: Text.ElideNone
                                wrapMode: Text.Wrap
                                Layout.minimumWidth: 0
                            }

                            RadioButton
                            {
                                checked: modelData.id.length > 0 && modelData.id === _inputMethodsPopup.currentSelection
                                enabled: false
                                text: ""
                                padding: 0
                                implicitWidth: Maui.Style.iconSize + (Maui.Style.space.tiny * 2)
                                implicitHeight: Maui.Style.iconSize + (Maui.Style.space.tiny * 2)
                            }
                        }
                    }
                }
            }
        }
    }

    CalendarPopup
    {
        id: _calendarPopup
        title: i18n("Valenz Calendar")
        anchorItem: _weatherClock.popupAnchorMarker
        rootWindow: root
        overlayItem: root.contentItem
        bridge: valenzBridge
    }

    Connections
    {
        target: notificationsController

        function onTransientNotification(id, sourceName, messageText, timestampText, iconName, urgencyLevel, actionText, actionKey, actions, replyPlaceholderText, replySubmitButtonText)
        {
            _showNotificationBubble(id, sourceName, messageText, timestampText, iconName, urgencyLevel, actionText, actionKey, actions, replyPlaceholderText, replySubmitButtonText)
        }
    }

    Item
    {
        id: _barShell
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: barHeightClamped
        Maui.Theme.colorSet: Maui.Theme.View

        Rectangle
        {
            anchors.fill: parent
            Maui.Theme.colorSet: Maui.Theme.Window
            Maui.Theme.inherit: false
            color: Maui.Theme.backgroundColor
            opacity: root.popupSurfaceOpacity
            radius: root.popupSurfaceRadius
        }

        Rectangle
        {
            id: _barInner
            anchors.fill: parent
            anchors.margins: barFrameInset
            Maui.Theme.colorSet: Maui.Theme.Header
            Maui.Theme.inherit: false
            color: Maui.Theme.backgroundColor
            radius: Maui.Style.radiusV
            clip: true

            RowLayout
            {
                id: _barLayout
                anchors.fill: parent
                spacing: 0

                Item
                {
                    id: _leftSection
                    Layout.alignment: Qt.AlignVCenter
                    Layout.fillHeight: true
                    Layout.leftMargin: Maui.Style.space.small
                    implicitWidth: _leftSectionRow.implicitWidth
                    implicitHeight: _leftSectionRow.implicitHeight

                    RowLayout
                    {
                        id: _leftSectionRow
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 0
                        WorkspaceBadge
                        {
                            bridge: valenzBridge
                            padding: Maui.Style.space.small
                        }

                        Item
                        {
                            Layout.preferredWidth: Maui.Style.space.small
                            Layout.fillHeight: true
                        }

                        Maui.Separator
                        {
                            Layout.preferredHeight: 8
                            height: 8
                        }

                        Item
                        {
                            Layout.preferredWidth: Maui.Style.space.small
                            Layout.fillHeight: true
                        }

                        Maui.ToolActions
                        {
                            display: ToolButton.IconOnly
                            checkable: false
                            autoExclusive: false
                            spacing: 2

                            Action
                            {
                                icon.name: "go-previous"
                                enabled: !!valenzBridge
                                onTriggered: valenzBridge.goToPreviousWorkspace()
                            }

                            Action
                            {
                                icon.name: "go-next"
                                enabled: !!valenzBridge
                                onTriggered: valenzBridge.goToNextWorkspace()
                            }
                        }

                        Item
                        {
                            Layout.preferredWidth: Maui.Style.space.small
                            Layout.fillHeight: true
                        }

                        Maui.Separator
                        {
                            Layout.preferredHeight: 8
                            height: 8
                            visible: _windowTitleMiddle.hasWindows
                        }
                    }
                }
                
                Item
                {
                    id: _middleContentArea
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumWidth: Maui.Style.units.gridUnit * 12
                    Layout.alignment: Qt.AlignVCenter

                    readonly property real leftSectionWidth: _leftSection.implicitWidth
                    readonly property real rightSectionWidth: _rightSection.implicitWidth
                    readonly property real globalCenterOffset: (rightSectionWidth - leftSectionWidth) / 2

                    WindowTitle
                    {
                        id: _windowTitleMiddle
                        bridge: valenzBridge
                        workspacePopup: _workspaceMovePopup
                        fallbackTitle: ""
                        referenceHeight: barContentHeight
                        anchors.left: parent.left
                        anchors.leftMargin: Maui.Style.space.small
                        anchors.verticalCenter: parent.verticalCenter
                        width:
                        {
                            const available = _weatherBlock.x + Maui.Style.space.medium - x
                            return Math.max(0, available)
                        }
                    }

                    RowLayout
                    {
                        id: _weatherBlock
                        spacing: Maui.Style.space.medium
                        anchors.verticalCenter: parent.verticalCenter
                        x: _barInner.width / 2 - _barLayout.x - _middleContentArea.x
                           - (implicitWidth + Maui.Style.space.small + spacing) / 2

                        Item
                        {
                            Layout.preferredWidth: Maui.Style.space.small
                            Layout.fillHeight: true
                        }

                        Maui.Separator
                        {
                            Layout.preferredHeight: 8
                            height: 8
                        }

                        WeatherClock
                        {
                            id: _weatherClock
                            checked: _calendarPopup.visible
                            clockText: root.clockText
                            clockPeriodText: root.clockPeriodText
                            dateText: root.dateText
                            weatherIconName: root.weatherIconName
                            weatherTemperature: root.weatherTemperature
                            weatherTemperatureTrend: root.weatherTemperatureTrend
                            weatherLocationName: root.weatherLocationName
                            onClicked: root.openCalendarPopup()
                        }

                        Maui.Separator
                        {
                            Layout.preferredHeight: 8
                            height: 8
                        }
                    }

                    MouseArea
                    {
                        anchors.fill: parent
                        enabled: _inputMethodsPopup.visible || _controlCenterPopup.visible || _notificationsCenterPopup.visible || _notificationsBubble.visible || _notificationsBubbleSecondary.visible || _notificationsBubbleTertiary.visible || _calendarPopup.visible || _mprisSourcesPopup.visible || _screenCapturePopup.visible || _workspaceMovePopup.visible
                        acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
                        hoverEnabled: false
                        propagateComposedEvents: true

                        onPressed: function(mouse)
                        {
                            if (!_isPopupToggleArea(mouse.x, mouse.y))
                                closeTransientPopups()
                            mouse.accepted = false
                        }
                    }
                }

                Item
                {
                    id: _rightSection
                    Layout.alignment: Qt.AlignVCenter
                    Layout.fillHeight: true
                    implicitWidth: _rightSectionRow.implicitWidth
                                   + (_mprisControl.visible ? _mprisControl.implicitWidth + _rightSectionRow.spacing : 0)

                    MprisControl
                    {
                        id: _mprisControl
                        anchors.right: _rightSectionRow.left
                        anchors.rightMargin: _rightSectionRow.spacing
                        anchors.verticalCenter: parent.verticalCenter
                        bridge: valenzBridge
                        popup: _mprisSourcesPopup
                        visible: root.mprisModuleVisible
                        availableWidth: _barLayout.width - _middleContentArea.x - _weatherBlock.x
                                        - _weatherBlock.implicitWidth - _rightSectionRow.implicitWidth
                                        - 2 * _rightSectionRow.spacing
                    }

                    RowLayout
                    {
                        id: _rightSectionRow
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Maui.Style.space.medium

                        Item
                        {
                            // Include the tray's separator and both gaps in the animated width.
                            property real trayWidth: systemTrayController && systemTrayController.count > 0
                                                     ? _systemTray.implicitWidth + _traySeparator.implicitWidth + 2 * _trayRow.spacing
                                                     : 0
                            implicitWidth: trayWidth + (root.mprisModuleVisible ? _traySeparator.implicitWidth : 0)
                            implicitHeight: _trayRow.implicitHeight
                            Layout.rightMargin: root.mprisModuleVisible ? 0 : -_trayRow.spacing
                            visible: root.mprisModuleVisible || trayWidth > 0
                            clip: true

                            Behavior on trayWidth
                            {
                                enabled: Maui.Style.enableEffects
                                NumberAnimation
                                {
                                    duration: 220
                                    easing.type: Easing.InOutCubic
                                }
                            }

                            RowLayout
                            {
                                id: _trayRow
                                anchors.right: parent.right
                                anchors.rightMargin: root.mprisModuleVisible ? 0 : spacing
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: _rightSectionRow.spacing

                                Maui.Separator
                                {
                                    id: _traySeparator
                                    Layout.preferredHeight: 8
                                    height: 8
                                    visible: root.mprisModuleVisible && (systemTrayController && systemTrayController.count > 0)
                                }

                                SystemTray
                                {
                                    id: _systemTray
                                    controller: systemTrayController
                                    rootWindow: root
                                }

                                Maui.Separator
                                {
                                    Layout.preferredHeight: 8
                                    height: 8
                                    visible: root.mprisModuleVisible || (systemTrayController && systemTrayController.count > 0)
                                }
                            }
                        }

                        ScreenCaptureButton
                        {
                            id: _screenCaptureButton
                            popup: _screenCapturePopup
                            useSystemThemeIcons: root.controlCenterUseSystemThemeIcons
                            glyphForIcon: root.controlCenterButtonGlyph
                        }

                        Maui.Separator
                        {
                            id: _inputMethodsLeadingSeparator
                            Layout.preferredHeight: 8
                            height: 8
                        }

                        InputMethodsButton
                        {
                            id: _inputMethodsButton
                            popup: _inputMethodsPopup
                        }

                        Maui.Separator
                        {
                            Layout.preferredHeight: _inputMethodsLeadingSeparator.height
                            height: _inputMethodsLeadingSeparator.height
                        }

                        VicinaeButton
                        {
                            useSystemThemeIcons: root.controlCenterUseSystemThemeIcons
                            glyphForIcon: root.controlCenterButtonGlyph
                        }

                        Maui.Separator
                        {
                            Layout.preferredHeight: 8
                            height: 8
                        }

                        NotificationsCenterButton
                        {
                            id: _notificationsCenterButton
                            popup: _notificationsCenterPopup
                                                        useSystemThemeIcons: root.controlCenterUseSystemThemeIcons
                            iconName: notificationsController && notificationsController.dndEnabled ? "notifications-disabled" : "notifications"
                            glyphForIcon: root.controlCenterButtonGlyph
                            countText: String(Math.max(0, notificationsController ? notificationsController.count : 0))
                        }

                        Maui.Separator
                        {
                            Layout.preferredHeight: 8
                            height: 8
                        }

                        ControlCenterButton
                        {
                            id: _controlCenterButton
                            popup: _controlCenterPopup
                                                        useSystemThemeIcons: root.controlCenterUseSystemThemeIcons
                            networkIconName: root.controlCenterNetworkIconName
                            bluetoothIconName: root.controlCenterBluetoothIconName
                            bluetoothAvailable: root.controlCenterBluetoothAvailable
                            bluetoothConnectedDeviceCount: root.controlCenterBluetoothConnectedDeviceCount
                            volumeIconName: root.controlCenterVolumeIconName
                            brightnessIconName: root.controlCenterBrightnessIconName
                            brightnessAvailable: root.controlCenterBrightnessAvailable
                            batteryIconName: root.controlCenterBatteryIconName
                            batteryPercentageText: root.controlCenterBatteryPercentageText
                            batteryAvailable: root.controlCenterBatteryAvailable
                            powerProfileIconName: root.controlCenterPowerProfileIconName
                            glyphForIcon: root.controlCenterButtonGlyph
                            glyphColorForKind: root.controlCenterButtonGlyphColor
                        }
                    }
                }
            }
        }
    }
}
