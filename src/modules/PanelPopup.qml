import QtQuick
import QtQuick.Window

import org.mauikit.controls as Maui

Window
{
    id: panelPopup

    property int _geometryRevision: 0
    property bool _fadeOutPending: false
    property bool _panelOpen: false
    readonly property int _fadeInDurationMs: 25
    readonly property int _fadeOutDurationMs: 100

    Maui.Theme.colorSet: Maui.Theme.View
    color: "transparent"
    visible: false
    flags: Qt.FramelessWindowHint | Qt.Popup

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

    function _screenGeometry()
    {
        const screen = transientParent ? transientParent.screen : null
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

    function _preparePanel()
    {
        if (transientParent && transientParent.closeTransientPopups)
            transientParent.closeTransientPopups()
        aboutToShow()
        _fadeOutPending = false
        _panelOpen = false
    }

    signal aboutToShow()

    function open()
    {
        if (visible)
            return

        _preparePanel()
        _showPanel()
    }

    function _showPanel()
    {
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

    function _resetPanel()
    {
        _fadeOutTimer.stop()
        _panelOpen = false
    }

    Timer
    {
        id: _fadeOutTimer
        interval: panelPopup._fadeOutDurationMs
        repeat: false
        onTriggered:
        {
            if (panelPopup._fadeOutPending)
            {
                panelPopup._fadeOutPending = false
                panelPopup.visible = false
            }
        }
    }
}
