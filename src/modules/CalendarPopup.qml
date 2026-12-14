import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts
import QtQuick.Window

import org.mauikit.controls as Maui
import org.mauikit.calendar 1.0 as MauiCalendar

Window
{

    id: calendarPopup

    property Item anchorItem
    property QtObject rootWindow
    property QtObject bridge
    property Item overlayItem
    property date selectedDate: new Date()
    property int displayMonth: selectedDate.getMonth()
    property int displayYear: selectedDate.getFullYear()
    property int reopenGuardMs: 180
    property double _lastClosedAtMs: -1
    property int _geometryRevision: 0
    property var _lastLoggedPosition: null
    property bool _calendarStateSyncing: false
    property bool _fadeOutPending: false
    property bool _panelOpen: false
    property date _eventClock: new Date()
    readonly property var _calendarMonthView: _calendarMonthViewLoader.item

    readonly property int _fadeInDurationMs: 25
    readonly property int _fadeOutDurationMs: 100

    readonly property int _baseUnit: Math.max(20, Maui.Style.units.gridUnit)
    readonly property int _margin: Math.max(Maui.Style.contentMargins, Maui.Style.space.medium)
    readonly property int _dropOffset: 6
    readonly property int _panelInsetX: 6
    readonly property int _panelInsetY: 6
    readonly property color _panelColor: calendarPopup.rootWindow ? calendarPopup.rootWindow.popupSurfaceColor : Maui.Theme.backgroundColor
    readonly property int _preferredPanelWidth: Maui.Handy.isMobile ? _baseUnit * 16 : _baseUnit * 18
    readonly property int _minPanelHeight: Maui.Handy.isMobile ? _baseUnit * 19 : _baseUnit * 20
    readonly property int _preferredPanelHeight: Maui.Handy.isMobile ? _baseUnit * 23 : _baseUnit * 24
    readonly property int _calendarSpacing: Maui.Style.space.small
    readonly property var _eventsModel:
    {
        const events = calendarPopup.bridge ? calendarPopup.bridge.agendaEvents : []
        const sorted = []
        for (let i = 0; i < events.length; ++i)
            sorted.push(events[i])
        sorted.sort((first, second) => {
            if (!!first.allDay !== !!second.allDay)
                return first.allDay ? -1 : 1
            return new Date(first.start).getTime() - new Date(second.start).getTime()
        })
        return sorted
    }
    readonly property real _eventTimeColumnWidth:
    {
        let width = eventTimeFontMetrics.boundingRect(i18n("All day")).width
        for (let i = 0; i < _eventsModel.length; ++i)
        {
            const event = _eventsModel[i]
            const label = event.allDay ? i18n("All day") : new Date(event.start).toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
            width = Math.max(width, eventTimeFontMetrics.boundingRect(label).width)
        }
        return Math.ceil(width) + Maui.Style.space.tiny
    }
    readonly property int _eventsCount: _eventCountForSelectedDate()
    readonly property var _weatherForecast: calendarPopup.bridge ? calendarPopup.bridge.weatherForecast : []
    readonly property var _weatherDetailLabels: [i18nc("Weather apparent temperature", "Feels like"), i18n("Humidity"), i18n("UV index"), i18n("Wind")]
    readonly property var _weatherDetailValues: calendarPopup.bridge ? [calendarPopup.bridge.weatherFeelsLike, calendarPopup.bridge.weatherHumidity, calendarPopup.bridge.weatherUvIndex, calendarPopup.bridge.weatherWindSpeed] : ["--°C", "-- %", "--", "-- km/h"]
    readonly property string _weatherTintKey: _weatherTintKeyForCurrent()
    readonly property color _weatherTintStart: _weatherTintStartForKey(_weatherTintKey)
    readonly property color _weatherTintEnd: _weatherTintEndForKey(_weatherTintKey)
    readonly property bool _agendaInstalled: !!calendarPopup.bridge && calendarPopup.bridge.agendaInstalled
    readonly property int _effectiveMinPanelHeight: _minPanelHeight

    readonly property real _targetY:
    {
        let targetY = _margin
        const popupTargetY = rootWindow && rootWindow.popupTargetY ? rootWindow.popupTargetY() : null
        if (popupTargetY !== null)
            targetY = popupTargetY
        else if (anchorItem)
        {
            const p = _anchorPointInScreen(0, 0)
            if (p)
                targetY = p.y + Maui.Style.space.small + _dropOffset
        }

        return targetY
    }

    readonly property real _availableHeightFromAnchor:
    {
        const screenGeometry = calendarPopup._screenGeometry()
        if (!screenGeometry || screenGeometry.height <= 0)
            return _preferredPanelHeight

        const minY = _margin
        let targetY = Math.max(Maui.Style.toolBarHeightAlt, Maui.Style.units.gridUnit * 2) + _margin
        const popupTargetY = rootWindow && rootWindow.popupTargetY ? rootWindow.popupTargetY() : null
        if (popupTargetY !== null)
            targetY = popupTargetY
        else if (anchorItem)
        {
            const p = _anchorPointInScreen(0, 0)
            if (p)
                targetY = p.y + Maui.Style.space.small + _dropOffset
        }

        const startY = Math.max(minY, targetY)
        return Math.max(0, screenGeometry.height - startY - _margin)
    }

    Maui.Theme.colorSet: Maui.Theme.View

    FontMetrics
    {
        id: eventTimeFontMetrics
        font: Maui.Style.defaultFont
    }

    Component.onCompleted: { }
    color: "transparent"

    visible: false
    flags: Qt.FramelessWindowHint | Qt.Popup
    transientParent: rootWindow

    Shortcut
    {
        sequences: [ StandardKey.Cancel ]
        onActivated: calendarPopup.close()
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

    function _weekdayLabelsShort()
    {
        const locale = Qt.locale()
        const labels = []
        const mondayBaseDate = new Date(2026, 0, 5)
        const firstDay = Math.max(1, Math.min(7, locale.firstDayOfWeek))

        for (let i = 0; i < 7; ++i)
        {
            const dayOffset = ((firstDay - 1) + i) % 7
            const dayDate = new Date(mondayBaseDate)
            dayDate.setDate(mondayBaseDate.getDate() + dayOffset)
            labels.push(dayDate.toLocaleDateString(locale, "ddd").toLowerCase())
        }

        return labels
    }

    function _syncModelFromDisplay()
    {
        if (!_calendarMonthView || _calendarStateSyncing)
            return

        _calendarStateSyncing = true
        _calendarMonthView.setToDate(new Date(displayYear, displayMonth, 1))
        _calendarMonthView.selectedDate = selectedDate
        _calendarStateSyncing = false
    }

    function _syncDisplayFromModel()
    {
        if (!_calendarMonthView || !_calendarMonthView.firstDayOfMonth || _calendarStateSyncing)
            return

        _calendarStateSyncing = true
        displayYear = _calendarMonthView.firstDayOfMonth.getFullYear()
        displayMonth = _calendarMonthView.firstDayOfMonth.getMonth()
        _calendarStateSyncing = false
    }

    function _syncSelectionFromDate(dateValue)
    {
        if (_calendarMonthView)
            _calendarMonthView.selectedDate = dateValue
        _refreshAgendaEvents()
    }

    function _refreshAgendaEvents()
    {
        if (calendarPopup.bridge && calendarPopup.bridge.refreshAgendaEvents)
            calendarPopup.bridge.refreshAgendaEvents(_dateKey(selectedDate))
    }

    function previousMonth()
    {
        if (!_calendarMonthView)
            return
        _calendarMonthView.previousDate()
        _syncDisplayFromModel()
        _refreshAgendaEvents()
    }

    function nextMonth()
    {
        if (!_calendarMonthView)
            return
        _calendarMonthView.nextDate()
        _syncDisplayFromModel()
        _refreshAgendaEvents()
    }

    function _dateKey(dateValue)
    {
        if (!dateValue)
            return ""

        return Qt.formatDate(dateValue, "yyyy-MM-dd")
    }

    function _eventCountForSelectedDate()
    {
        const selectedKey = _dateKey(selectedDate)
        if (!selectedKey)
            return 0

        let count = 0

        for (let i = 0; i < _eventsModel.length; ++i)
        {
            if (_eventsModel[i].dateKey === selectedKey)
                count += 1
        }

        return count
    }

    function _weatherTintKeyForCurrent()
    {
        const label = String(calendarPopup.bridge ? calendarPopup.bridge.weatherConditionLabel : "").toLowerCase()
        const icon = String(calendarPopup.bridge ? calendarPopup.bridge.weatherIconName : "").toLowerCase()
        const value = label + " " + icon

        if (value.indexOf("storm") >= 0 || value.indexOf("thunder") >= 0)
            return "storm"
        if (value.indexOf("snow") >= 0 || value.indexOf("hail") >= 0)
            return "snow"
        if (value.indexOf("rain") >= 0 || value.indexOf("shower") >= 0 || value.indexOf("drizzle") >= 0)
            return "rain"
        if (value.indexOf("fog") >= 0 || value.indexOf("mist") >= 0)
            return "fog"
        if (value.indexOf("cloud") >= 0 || value.indexOf("overcast") >= 0)
            return "cloud"
        if (value.indexOf("clear") >= 0)
            return "clear"

        return "neutral"
    }

    function _weatherTintStartForKey(key)
    {
        switch (key)
        {
            case "clear": return "#3b78b5"
            case "cloud": return "#526b80"
            case "rain": return "#285c85"
            case "storm": return "#4a3d78"
            case "snow": return "#6e9bb7"
            case "fog": return "#707d87"
            default: return "#49667d"
        }
    }

    function _weatherTintEndForKey(key)
    {
        switch (key)
        {
            case "clear": return "#bd8d42"
            case "cloud": return "#293b4b"
            case "rain": return "#1e3f60"
            case "storm": return "#272746"
            case "snow": return "#425f77"
            case "fog": return "#4d5961"
            default: return "#2b4051"
        }
    }

    function _localizedWeatherCondition(label)
    {
        switch (String(label || ""))
        {
        case "Clear": return i18n("Clear")
        case "Mainly clear": return i18n("Mainly clear")
        case "Partly cloudy": return i18n("Partly cloudy")
        case "Overcast": return i18n("Overcast")
        case "Fog": return i18n("Fog")
        case "Drizzle": return i18n("Drizzle")
        case "Freezing drizzle": return i18n("Freezing drizzle")
        case "Rain": return i18n("Rain")
        case "Freezing rain": return i18n("Freezing rain")
        case "Snow": return i18n("Snow")
        case "Rain showers": return i18n("Rain showers")
        case "Snow showers": return i18n("Snow showers")
        case "Thunderstorm": return i18n("Thunderstorm")
        default: return label
        }
    }

    function _weatherDayLabel(dateText)
    {
        const dateValue = new Date(String(dateText || "") + "T12:00:00")
        if (!isFinite(dateValue.getTime()))
            return ""

        return dateValue.toLocaleDateString(Qt.locale(), "ddd")
    }

    function toggleFromAnchor()
    {
        if (visible)
        {
            close()
            return
        }

        if (_lastClosedAtMs >= 0 && (Date.now() - _lastClosedAtMs) < reopenGuardMs)
            return

        open()
    }

    function _anchorPointInScreen(offsetX, offsetY)
    {
        if (!anchorItem || !anchorItem.mapToGlobal)
        {
            return null
        }

        const globalPoint = anchorItem.mapToGlobal(offsetX, offsetY)
        if (globalPoint && isFinite(globalPoint.x) && isFinite(globalPoint.y))
        {
            return globalPoint
        }
        return null
    }

    function _screenGeometry()
    {
        const screen = calendarPopup.rootWindow ? calendarPopup.rootWindow.screen : null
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

    function _tracePosition(reason)
    {
        if (!visible)
            return

        const screenGeometry = _screenGeometry()
        const anchorGlobal = anchorItem && anchorItem.mapToGlobal ? anchorItem.mapToGlobal(0, 0) : null
        const rootContent = rootWindow ? rootWindow.contentItem : null
        const anchorInRoot = anchorItem && rootContent && anchorItem.mapToItem ? anchorItem.mapToItem(rootContent, 0, 0) : null
        const rootContentGlobal = rootContent && rootContent.mapToGlobal ? rootContent.mapToGlobal(0, 0) : null
        const mappedAnchor = _anchorPointInScreen(0, 0)
        const previous = _lastLoggedPosition
        const minX = _margin
        const maxX = Math.max(minX, screenGeometry.width - width - _margin)
        const targetX = mappedAnchor ? mappedAnchor.x - width / 2 : _margin
        const expectedX = Math.max(minX, Math.min(maxX, targetX))
        const expectedY = Math.max(_margin, _targetY)
        const point = function(p) { return p ? { x: p.x, y: p.y } : null }
        JSON.stringify({
            date: Qt.formatDate(selectedDate, "yyyy-MM-dd"),
            popup: { x: x, y: y, width: width, height: height },
            delta: previous ? { x: x - previous.x, y: y - previous.y } : null,
            expected: { x: expectedX, y: expectedY },
            anchorGlobal: point(anchorGlobal),
            anchorInRoot: point(anchorInRoot),
            rootContentGlobal: point(rootContentGlobal),
            rootWindow: rootWindow ? { x: rootWindow.x, y: rootWindow.y, width: rootWindow.width, height: rootWindow.height } : null,
            screen: { x: screenGeometry.x, y: screenGeometry.y, width: screenGeometry.width, height: screenGeometry.height },
            geometryRevision: _geometryRevision
        })
        _lastLoggedPosition = { x: x, y: y }
    }

    onYChanged: _tracePosition("y changed")
    onWidthChanged: _tracePosition("width changed")

    onDisplayMonthChanged: _syncModelFromDisplay()
    onDisplayYearChanged: _syncModelFromDisplay()
    onSelectedDateChanged: _syncSelectionFromDate(selectedDate)

    signal aboutToShow()
    signal opened()
    signal closed()

    function open()
    {
        if (visible)
            return

        if (rootWindow && rootWindow.closeTransientPopups)
            rootWindow.closeTransientPopups()
        aboutToShow()
        _fadeOutPending = false
        _panelOpen = false
        const anchor = _anchorPointInScreen(0, 0)
        const screenGeometry = _screenGeometry()
        if (anchor && screenGeometry.width > 0 && rootWindow && layerShellHelper && layerShellHelper.configureQtPopupAnchor)
        {
            const minX = _margin
            const maxX = Math.max(minX, screenGeometry.width - width - _margin)
            const targetX = Math.max(minX, Math.min(maxX, anchor.x - width / 2))
            // Keep the Wayland popup anchored to this position as its content height changes.
            layerShellHelper.configureQtPopupAnchor(calendarPopup, rootWindow,
                                                    Math.round(targetX), Math.round(Math.max(_margin, _targetY)))
        }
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
        _fadeOutTimer.restart()
    }

    function forceClose()
    {
        _fadeOutTimer.stop()
        _fadeOutPending = false
        _panelOpen = false
        visible = false
    }

    Timer
    {
        id: _deferredGeometryRefreshTimer
        interval: 32
        repeat: false
        onTriggered:
        {
            if (visible)
            {
                _touchGeometryRevision()
            }
        }
    }

    Timer
    {
        interval: 60 * 1000
        running: calendarPopup.visible
        repeat: true
        triggeredOnStart: true
        onTriggered: calendarPopup._eventClock = new Date()
    }

    Timer
    {
        id: _fadeOutTimer
        interval: calendarPopup._fadeOutDurationMs
        repeat: false
        onTriggered:
        {
            if (calendarPopup._fadeOutPending)
            {
                calendarPopup._fadeOutPending = false
                visible = false
            }
        }
    }

    width:
    {
        const screenGeometry = calendarPopup._screenGeometry()
        if (!screenGeometry || screenGeometry.width <= 0)
            return _preferredPanelWidth

        const available = Math.max(0, screenGeometry.width - (_margin * 2))
        if (available <= 0)
            return _preferredPanelWidth

        return Math.min(_preferredPanelWidth, available)
    }

    height:
    {
        const calendarHeight = _calendarCard ? (_calendarCard.implicitHeight + (_panelInsetY * 2)) : _preferredPanelHeight
        const contentHeight = _contentColumn ? (_contentColumn.implicitHeight + (_panelInsetY * 2)) : calendarHeight
        const desiredHeight = contentHeight
        return Math.min(desiredHeight, _availableHeightFromAnchor)
    }

    onVisibleChanged:
    {
        if (visible)
        {
            _lastLoggedPosition = null
            opened()
            selectedDate = new Date()
            displayMonth = selectedDate.getMonth()
            displayYear = selectedDate.getFullYear()
            _syncModelFromDisplay()
            _syncSelectionFromDate(selectedDate)
            _refreshAgendaEvents()
            _touchGeometryRevision()
            Qt.callLater(_touchGeometryRevision)
            _deferredGeometryRefreshTimer.restart()
        }
        else
        {
            _fadeOutTimer.stop()
            _panelOpen = false
            closed()
            _lastClosedAtMs = Date.now()
        }
    }


    x:
    {
        const dep = _geometryRevision
        const screenGeometry = calendarPopup._screenGeometry()
        if (!screenGeometry || screenGeometry.width <= 0)
            return 0

        let targetX = _margin
        if (anchorItem)
        {
            const p = _anchorPointInScreen(0, 0)
            if (p)
                targetX = p.x - (width / 2)
        }

        const minX = _margin
        const maxX = Math.max(minX, screenGeometry.width - width - _margin)
        const finalX = Math.max(minX, Math.min(maxX, targetX))
        return finalX
    }

    y:
    {
        const dep = _geometryRevision
        const overlay = calendarPopup.overlayItem
        if (!overlay)
            return _margin

        const minY = _margin
        let targetY = Math.max(Maui.Style.toolBarHeightAlt, Maui.Style.units.gridUnit * 2) + _margin
        const popupTargetY = rootWindow && rootWindow.popupTargetY ? rootWindow.popupTargetY() : null
        if (popupTargetY !== null)
            targetY = popupTargetY
        else if (anchorItem)
        {
            const p = _anchorPointInScreen(0, 0)
            if (p)
                targetY = p.y + Maui.Style.space.small + _dropOffset
        }

        const finalY = Math.max(minY, targetY)
        return finalY
    }

    Connections
    {
        target: calendarPopup.anchorItem

        function onXChanged() { calendarPopup._touchGeometryRevision() }
        function onYChanged() { calendarPopup._touchGeometryRevision() }
        function onWidthChanged() { calendarPopup._touchGeometryRevision() }
        function onHeightChanged() { calendarPopup._touchGeometryRevision() }
        function onVisibleChanged() { calendarPopup._touchGeometryRevision() }
    }

    Connections
    {
        target: calendarPopup.overlayItem

        function onWidthChanged() { calendarPopup._touchGeometryRevision() }
        function onHeightChanged() { calendarPopup._touchGeometryRevision() }
        function onXChanged() { calendarPopup._touchGeometryRevision() }
        function onYChanged() { calendarPopup._touchGeometryRevision() }
    }

    Connections
    {
        target: calendarPopup.rootWindow

        function onWidthChanged() { calendarPopup._touchGeometryRevision() }
        function onHeightChanged() { calendarPopup._touchGeometryRevision() }
        function onVisibilityChanged() { calendarPopup._touchGeometryRevision() }
        function onWindowStateChanged() { calendarPopup._touchGeometryRevision() }
    }

    Rectangle
    {
        id: _panel
        anchors.fill: parent
        opacity: 0.0
        scale: 0.97
        transformOrigin: Item.Center
        clip: true
        implicitWidth: calendarPopup.width
        implicitHeight: _contentColumn.implicitHeight + (calendarPopup._panelInsetY * 2)
        radius: Maui.Style.radiusV + 3
        color: calendarPopup._panelColor
        border.width: 1
        border.color: Qt.alpha(Maui.Theme.textColor, 0.10)
        states: [
            State
            {
                name: "open"
                when: calendarPopup._panelOpen
                PropertyChanges
                {
                    target: _panel
                    opacity: 1.0
                    scale: 1.0
                }
            },
            State
            {
                name: "closed"
                when: !calendarPopup._panelOpen
                PropertyChanges
                {
                    target: _panel
                    opacity: 0.0
                    scale: 0.97
                }
            }
        ]
        transitions: Transition
        {
            reversible: true
            NumberAnimation
            {
                properties: "opacity,scale"
                duration: calendarPopup._panelOpen ? calendarPopup._fadeInDurationMs : calendarPopup._fadeOutDurationMs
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
            id: _contentFlick
            anchors.fill: parent
            anchors.leftMargin: calendarPopup._panelInsetX
            anchors.rightMargin: calendarPopup._panelInsetX
            anchors.topMargin: calendarPopup._panelInsetY
            anchors.bottomMargin: calendarPopup._panelInsetY
            contentWidth: width
            contentHeight: _contentColumn.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height

            Column
            {
                id: _contentColumn
                width: _contentFlick.width
                spacing: Maui.Style.space.small

                Maui.SectionItem
                {
                    id: _calendarCard
                    width: parent.width
                    flat: false
                    clip: true
                    padding: Maui.Style.space.medium
                    text: ""
                    background: Rectangle
                    {
                        color: Maui.Theme.alternateBackgroundColor
                        radius: Maui.Style.radiusV
                        border.width: 1
                        border.color: Qt.alpha(Maui.Theme.textColor, 0.10)
                    }
                    label2.text: ""
                    template.visible: false

                    ColumnLayout
                    {
                        Layout.fillWidth: true
                        spacing: calendarPopup._calendarSpacing

                        RowLayout
                        {
                            Layout.fillWidth: true

                            ToolButton
                            {
                                display: ToolButton.IconOnly
                                icon.name: "go-previous"
                                onClicked: calendarPopup.previousMonth()
                            }

                            Label
                            {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                font.weight: Font.DemiBold
                                text: i18n("%1 %2", Qt.locale().monthName(calendarPopup.displayMonth, Locale.LongFormat), String(calendarPopup.displayYear))
                            }

                            ToolButton
                            {
                                display: ToolButton.IconOnly
                                icon.name: "go-next"
                                onClicked: calendarPopup.nextMonth()
                            }
                        }

                        Loader
                        {
                            id: _calendarMonthViewLoader
                            Layout.fillWidth: true
                            Layout.preferredHeight: Maui.Style.units.gridUnit * 14
                            active: calendarPopup.visible
                            sourceComponent: Component
                            {
                                MauiCalendar.MonthView
                                {
                                    selectedDate: calendarPopup.selectedDate
                                    dragDropEnabled: false
                                    onFirstDayOfMonthChanged: calendarPopup._syncDisplayFromModel()
                                    onDateClicked: function(date)
                                    {
                                        calendarPopup.selectedDate = date
                                        calendarPopup._refreshAgendaEvents()
                                    }
                                }
                            }
                            onLoaded: calendarPopup._syncModelFromDisplay()
                        }
                    }
                }
                Maui.SectionItem
                {
                    id: _eventsCard
                    visible: calendarPopup._agendaInstalled
                    width: parent.width
                    flat: false
                    clip: true
                    padding: Maui.Style.space.medium
                    text: ""
                    background: Rectangle
                    {
                        color: Maui.Theme.alternateBackgroundColor
                        radius: Maui.Style.radiusV
                        border.width: 1
                        border.color: Qt.alpha(Maui.Theme.textColor, 0.10)
                    }
                    label2.text: ""
                    template.visible: false

                    ColumnLayout
                    {
                        Layout.fillWidth: true
                        spacing: Maui.Style.space.small

                        RowLayout
                        {
                            Layout.fillWidth: true
                            ColumnLayout
                            {
                                spacing: 1

                                Label
                                {
                                    text: i18n("Events")
                                    font.weight: Font.DemiBold
                                }

                                Label
                                {
                                    text: calendarPopup.selectedDate.toLocaleDateString(Qt.locale(), Locale.ShortFormat)
                                    color: Qt.alpha(Maui.Theme.textColor, 0.72)
                                }
                            }

                            Item
                            {
                                Layout.fillWidth: true
                            }

                            Label
                            {
                                Layout.alignment: Qt.AlignTop | Qt.AlignRight
                                text: i18np("%1 event", "%1 events", calendarPopup._eventsCount).arg(calendarPopup._eventsCount)
                                color: Qt.alpha(Maui.Theme.textColor, 0.72)
                            }
                        }
                        Item
                        {
                            Layout.fillWidth: true
                            Layout.preferredHeight: Maui.Style.space.medium
                        }

                        Label
                        {
                            Layout.fillWidth: true
                            visible: calendarPopup._eventsCount === 0
                            text: i18n("No events scheduled for this day.")
                            color: Qt.alpha(Maui.Theme.textColor, 0.72)
                        }

                        Repeater
                        {
                            model: calendarPopup._eventsModel

                            delegate: RowLayout
                            {
                                id: eventRow
                                required property var modelData

                                readonly property bool _hasPassed: {
                                    const end = new Date(modelData.end)
                                    return !isNaN(end.getTime()) && end.getTime() <= calendarPopup._eventClock.getTime()
                                }
                                readonly property string dateKey: modelData.dateKey || ""
                                readonly property string titleText: modelData.title || i18n("Untitled event")
                                readonly property string timeText: modelData.allDay ? i18n("All day") : new Date(modelData.start).toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
                                readonly property string detailsText: {
                                    const details = []
                                    if (modelData.location) details.push(modelData.location)
                                    if (modelData.description) details.push(modelData.description)
                                    return details.join(" • ")
                                }

                                readonly property bool _isForSelectedDate: dateKey === calendarPopup._dateKey(calendarPopup.selectedDate)

                                Layout.fillWidth: true
                                Layout.topMargin: _isForSelectedDate ? Maui.Style.space.small : 0
                                Layout.bottomMargin: _isForSelectedDate ? Maui.Style.space.tiny : 0
                                spacing: Maui.Style.space.small
                                visible: _isForSelectedDate
                                height: _isForSelectedDate ? implicitHeight : 0

                                Label
                                {
                                    Layout.alignment: Qt.AlignTop
                                    text: timeText
                                    font.strikeout: eventRow._hasPassed
                                    Layout.preferredWidth: calendarPopup._eventTimeColumnWidth
                                    horizontalAlignment: Text.AlignRight
                                    color: Qt.alpha(Maui.Theme.textColor, 0.72)
                                }

                                ColumnLayout
                                {
                                    Layout.fillWidth: true
                                    spacing: 1

                                    Label
                                    {
                                        Layout.fillWidth: true
                                        text: titleText
                                        elide: Text.ElideRight
                                        font.weight: Font.Medium
                                        font.strikeout: eventRow._hasPassed
                                    }

                                    Label
                                    {
                                        Layout.fillWidth: true
                                        text: detailsText
                                        elide: Text.ElideRight
                                        color: Qt.alpha(Maui.Theme.textColor, 0.72)
                                    }
                                }
                            }
                        }

                        RowLayout
                        {
                            Layout.fillWidth: true

                            Item
                            {
                                Layout.fillWidth: true
                            }

                            Button
                            {
                                visible: calendarPopup._agendaInstalled
                                text: i18n("Open Agenda")
                                onClicked:
                                {
                                    if (calendarPopup.bridge && calendarPopup.bridge.openAgenda)
                                        calendarPopup.bridge.openAgenda()
                                    calendarPopup.close()
                                }
                            }
                        }
                    }
                }
                Maui.SectionItem
                {
                    id: _weatherCard
                    width: parent.width
                    flat: false
                    clip: true
                    padding: Maui.Style.space.medium
                    text: ""
                    background: Item
                    {
                        Rectangle
                        {
                            anchors.fill: parent
                            radius: Maui.Style.radiusV
                            opacity: 0.78
                            gradient: Gradient
                            {
                                orientation: Gradient.Horizontal

                                GradientStop
                                {
                                    position: 0.0
                                    color: calendarPopup._weatherTintStart
                                }

                                GradientStop
                                {
                                    position: 1.0
                                    color: calendarPopup._weatherTintEnd
                                }
                            }
                        }

                        Rectangle
                        {
                            anchors.fill: parent
                            radius: Maui.Style.radiusV
                            color: Qt.alpha(Maui.Theme.backgroundColor, 0.20)
                            border.width: 1
                            border.color: Qt.alpha(Maui.Theme.textColor, 0.12)
                        }
                    }
                    label2.text: ""
                    template.visible: false

                    ColumnLayout
                    {
                        Layout.fillWidth: true
                        spacing: Maui.Style.space.small

                        RowLayout
                        {
                            Layout.fillWidth: true
                            Layout.leftMargin: Maui.Style.space.medium
                            Layout.rightMargin: Maui.Style.space.medium * 1.5
                            spacing: Maui.Style.space.small
                            visible: calendarPopup.bridge && calendarPopup.bridge.weatherLocationName.length > 0

                            Canvas
                            {
                                Layout.alignment: Qt.AlignVCenter
                                Layout.preferredWidth: Maui.Style.iconSizes.small
                                Layout.preferredHeight: Maui.Style.iconSizes.small
                                property color iconColor: Maui.Theme.textColor
                                Component.onCompleted: requestPaint()
                                onIconColorChanged: requestPaint()
                                onWidthChanged: requestPaint()
                                onHeightChanged: requestPaint()
                                onPaint:
                                {
                                    const context = getContext("2d")
                                    context.clearRect(0, 0, width, height)
                                    context.strokeStyle = iconColor
                                    context.lineWidth = Math.min(width, height) * 0.08
                                    context.lineJoin = "round"
                                    context.lineCap = "round"
                                    context.beginPath()
                                    context.moveTo(width * 0.5, height * 0.94)
                                    context.bezierCurveTo(width * 0.37, height * 0.75, width * 0.18, height * 0.55, width * 0.18, height * 0.36)
                                    context.arc(width * 0.5, height * 0.36, width * 0.32, Math.PI, 0, false)
                                    context.bezierCurveTo(width * 0.82, height * 0.55, width * 0.63, height * 0.75, width * 0.5, height * 0.94)
                                    context.stroke()
                                    context.beginPath()
                                    context.arc(width * 0.5, height * 0.36, width * 0.1, 0, Math.PI * 2)
                                    context.stroke()
                                }
                            }

                            Label
                            {
                                Layout.alignment: Qt.AlignVCenter
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                text: calendarPopup.bridge && calendarPopup.bridge.weatherLocationName.length > 0
                                      ? calendarPopup.bridge.weatherLocationName : ""
                                visible: text.length > 0
                                color: Maui.Theme.textColor
                                font.pointSize: Math.max(17, calendarPopup._baseUnit * 0.8)
                                wrapMode: Text.WordWrap
                            }
                        }

                        RowLayout
                        {
                            Layout.fillWidth: true
                            Layout.leftMargin: Maui.Style.space.medium
                            Layout.rightMargin: Maui.Style.space.medium * 1.5

                            Label
                            {
                                text: calendarPopup.bridge ? calendarPopup.bridge.weatherTemperature : "--°C"
                                font.pointSize: Math.max(27, calendarPopup._baseUnit * 1.35)
                                font.weight: Font.DemiBold
                            }

                            Item
                            {
                                Layout.fillWidth: true
                            }

                            RowLayout
                            {
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                                spacing: Maui.Style.space.small

                                Maui.Icon
                                {
                                    Layout.alignment: Qt.AlignVCenter
                                    Layout.preferredWidth: Math.max(48, calendarPopup._baseUnit * 2.4)
                                    Layout.preferredHeight: Math.max(48, calendarPopup._baseUnit * 2.4)
                                    source: calendarPopup.bridge ? calendarPopup.bridge.weatherIconName : "weather-severe-alert"
                                }

                                Label
                                {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: calendarPopup.bridge ? calendarPopup._localizedWeatherCondition(calendarPopup.bridge.weatherConditionLabel) : ""
                                    horizontalAlignment: Text.AlignRight
                                    color: Qt.alpha(Maui.Theme.textColor, 0.82)
                                    font.pointSize: Math.max(17, calendarPopup._baseUnit * 0.8)
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }

                        RowLayout
                        {
                            Layout.fillWidth: true
                            spacing: Maui.Style.space.tiny

                            Repeater
                            {
                                model: calendarPopup._weatherForecast.slice(0, 3)

                                delegate: ColumnLayout
                                {
                                    required property var modelData
                                    required property int index
                                    Layout.fillWidth: true
                                    spacing: Maui.Style.space.tiny

                                    Label
                                    {
                                        Layout.fillWidth: true
                                        text: calendarPopup._weatherDayLabel(modelData.date)
                                        horizontalAlignment: Text.AlignHCenter
                                        color: Qt.alpha(Maui.Theme.textColor, 0.78)
                                        font.weight: Font.DemiBold
                                    }

                                    Maui.Icon
                                    {
                                        Layout.alignment: Qt.AlignHCenter
                                        Layout.preferredWidth: Math.max(32, calendarPopup._baseUnit * 2.0)
                                        Layout.preferredHeight: Math.max(32, calendarPopup._baseUnit * 2.0)
                                        source: modelData.iconName
                                    }

                                    RowLayout
                                    {
                                        Layout.alignment: Qt.AlignHCenter
                                        spacing: Maui.Style.space.tiny

                                        Label
                                        {
                                            text: modelData.highTemperature
                                            font.weight: Font.DemiBold
                                        }

                                        Label
                                        {
                                            text: modelData.lowTemperature
                                            color: Qt.alpha(Maui.Theme.textColor, 0.60)
                                        }
                                    }
                                }
                            }
                        }

                        RowLayout
                        {
                            Layout.fillWidth: true
                            Layout.topMargin: Maui.Style.space.medium
                            spacing: Maui.Style.space.tiny

                            Repeater
                            {
                                model: calendarPopup._weatherDetailLabels.length

                                delegate: RowLayout
                                {
                                    required property int index
                                    Layout.fillWidth: true
                                    spacing: Maui.Style.space.tiny

                                    Rectangle
                                    {
                                        visible: index > 0
                                        Layout.preferredWidth: 1
                                        Layout.preferredHeight: calendarPopup._baseUnit * 1.2
                                        color: Qt.alpha(Maui.Theme.textColor, 0.15)
                                        Layout.alignment: Qt.AlignVCenter
                                    }

                                    ColumnLayout
                                    {
                                        Layout.fillWidth: true
                                        spacing: 1

                                        Label
                                        {
                                            Layout.fillWidth: true
                                            text: calendarPopup._weatherDetailLabels[index]
                                            horizontalAlignment: Text.AlignHCenter
                                            color: Qt.alpha(Maui.Theme.textColor, 0.62)
                                            font.pointSize: Maui.Style.fontSizes.tiny
                                            elide: Text.ElideRight
                                        }

                                        Label
                                        {
                                            Layout.fillWidth: true
                                            text: calendarPopup._weatherDetailValues[index]
                                            horizontalAlignment: Text.AlignHCenter
                                            font.weight: Font.DemiBold
                                            elide: Text.ElideRight
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
