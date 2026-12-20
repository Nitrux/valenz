import QtQuick
import QtQuick.Effects
import QtQuick.Controls
import QtQuick.Layouts

import org.mauikit.controls as Maui

Item
{
    id: mprisControl

    property QtObject bridge
    property var popup
    property real availableWidth: Number.POSITIVE_INFINITY
    readonly property bool minimal: !!popup && availableWidth < _mediaControls.implicitWidth
    readonly property real detailsWidth: _artFrame.implicitWidth + _mediaPrimaryTextWrap.implicitWidth
                                         + 2 * _mediaGrid.columnSpacing
    readonly property bool showDetails: availableWidth >= detailsWidth + _mediaControls.implicitWidth
    property Item popupAnchorMarker: _popupAnchorMarker
    readonly property int actionsButtonHeight: _mediaControls.implicitHeight

    Layout.fillWidth: false
    implicitHeight: visible ? Math.max(_artFrame.implicitHeight, _mediaGrid.implicitHeight, _mediaControls.implicitHeight) : 0
    implicitWidth:
    {
        if (!visible)
            return 0

        const expandedWidth = _mediaControls.implicitWidth + detailsOpacity * detailsWidth
        const animatedWidth = expandedWidth + buttonOpacity * (_mediaButton.implicitWidth - expandedWidth)
        return transitioning ? Math.min(animatedWidth, Math.max(_mediaButton.implicitWidth, availableWidth))
                             : animatedWidth
    }
    clip: transitioning

    property real detailsOpacity: showDetails ? 1 : 0
    property real buttonOpacity: minimal ? 1 : 0
    readonly property bool transitioning: _detailsAnimation.running || _buttonAnimation.running

    Behavior on detailsOpacity
    {
        enabled: !!mprisControl.popup && Maui.Style.enableEffects
        NumberAnimation
        {
            id: _detailsAnimation
            duration: Maui.Style.units.shortDuration
            easing.type: Easing.InOutCubic
        }
    }

    Behavior on buttonOpacity
    {
        enabled: !!mprisControl.popup && Maui.Style.enableEffects
        NumberAnimation
        {
            id: _buttonAnimation
            duration: Maui.Style.units.shortDuration
            easing.type: Easing.InOutCubic
        }
    }

    function cleanText(value)
    {
        return String(value || "").trim()
    }

    function toggleSourcesPopup()
    {
        if (!mprisControl.popup)
            return

        if (mprisControl.popup.visible)
            mprisControl.popup.close()
        else
            mprisControl.popup.open()
    }

    ToolButton
    {
        id: _mediaButton
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        opacity: mprisControl.buttonOpacity
        visible: opacity > 0
        enabled: mprisControl.minimal
        icon.name: "multimedia-player"
        text: i18n("Media controls")
        display: ToolButton.IconOnly
        onClicked: mprisControl.toggleSourcesPopup()
    }

    GridLayout
    {
        id: _mediaGrid
        opacity: 1 - mprisControl.buttonOpacity
        visible: opacity > 0
        enabled: !mprisControl.minimal
        anchors.right: _mediaControls.left
        anchors.rightMargin: columnSpacing
        anchors.verticalCenter: parent.verticalCenter
        height: parent.height
        columns: 2
        columnSpacing: Maui.Style.space.medium
        rowSpacing: 0

        Rectangle
        {
            id: _artFrame
            opacity: mprisControl.detailsOpacity
            Layout.row: 0
            Layout.column: 0
            Layout.rowSpan: 2
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: Math.max(Maui.Style.iconSizes.medium, Maui.Style.toolBarHeightAlt - Maui.Style.space.small)
            implicitHeight: Maui.Style.iconSizes.big
            radius: Math.min(Maui.Style.radiusV, 4)
            color: Maui.Theme.alternateBackgroundColor
            clip: true

            Maui.IconItem
            {
                id: _mediaArtImage
                anchors.fill: parent
                fillMode: Image.PreserveAspectCrop
                imageSource: (mprisControl.bridge && String(mprisControl.bridge.mediaArtSource || "").trim().length > 0)
                        ? mprisControl.bridge.mediaArtSource
                        : ""
                maskRadius: _artFrame.radius
            }

            Maui.Icon
            {
                id: _mediaArtFallback
                anchors.centerIn: parent
                width: Math.min(parent.width, Maui.Style.iconSizes.big)
                height: width
                readonly property color fallbackColor: Maui.ColorUtils.tintWithAlpha(Maui.Theme.textColor, Maui.Theme.highlightColor, 0.2)
                readonly property real fallbackBrightness: Maui.ColorUtils.grayForColor(fallbackColor)
                                                           - Maui.ColorUtils.grayForColor("#4d4d4d")
                source: Math.max(parent.width, parent.height) <= Maui.Style.iconSizes.big
                        ? "qrc:/app/valenz/assets/cover_32x32.svg"
                        : "qrc:/app/valenz/assets/cover_64x64.svg"
                color: fallbackColor
                visible: _mediaArtImage.image.status !== Image.Ready
                         || _mediaArtImage.image.implicitWidth <= 0
                         || _mediaArtImage.image.implicitHeight <= 0

                layer.enabled: visible && GraphicsInfo.api !== GraphicsInfo.Software
                layer.effect: MultiEffect
                {
                    colorization: 1
                    brightness: _mediaArtFallback.fallbackBrightness
                    colorizationColor: _mediaArtFallback.fallbackColor
                }
            }
        }

        Item
        {
            id: _mediaPrimaryTextWrap
            opacity: mprisControl.detailsOpacity
            Layout.row: 0
            Layout.column: 1
            Layout.preferredWidth: implicitWidth
            Layout.alignment: Qt.AlignBottom
            implicitWidth: Math.min(Math.max(Maui.Style.units.gridUnit * 5, _mediaPrimaryText.implicitWidth), Maui.Style.units.gridUnit * 8)
            implicitHeight: _mediaPrimaryText.implicitHeight
            clip: true
            property bool overflow: _mediaPrimaryText.implicitWidth > _mediaPrimaryViewport.width
            property bool scrolling: _mediaPrimaryHover.hovered && overflow
            property real scrollDistance: Math.max(0, _mediaPrimaryText.implicitWidth - _mediaPrimaryViewport.width + (Maui.Style.space.medium * 2))

            HoverHandler
            {
                id: _mediaPrimaryHover
                enabled: mprisControl.detailsOpacity > 0
            }

            onScrollingChanged:
            {
                _mediaPrimaryText.x = 0
                if (scrolling)
                    _mediaPrimaryHoverMarquee.restart()
                else
                    _mediaPrimaryHoverMarquee.stop()
            }

            Item
            {
                id: _mediaPrimaryViewport
                anchors.fill: parent
                clip: true

                Label
                {
                    id: _mediaPrimaryText
                    font.pointSize: Maui.Style.fontSizes.big
                    y: (_mediaPrimaryTextWrap.height - height) / 2
                    text:
                    {
                        const title = mprisControl.cleanText(mprisControl.bridge ? mprisControl.bridge.mediaTitle : "")
                        const artist = mprisControl.cleanText(mprisControl.bridge ? mprisControl.bridge.mediaArtist : "")
                        const parts = []
                        if (title.length > 0)
                            parts.push(title)
                        if (artist.length > 0)
                            parts.push(artist)
                        return parts.length > 0 ? parts.join(" - ") : "No media"
                    }
                    font.weight: Font.DemiBold
                    color: Maui.Theme.textColor
                    wrapMode: Text.NoWrap
                    width: _mediaPrimaryTextWrap.scrolling ? implicitWidth : _mediaPrimaryViewport.width
                    elide: _mediaPrimaryTextWrap.scrolling ? Text.ElideNone : Text.ElideRight
                    onTextChanged:
                    {
                        opacity = 0.2
                        _mediaPrimaryFade.restart()
                    }

                }
            }

            NumberAnimation
            {
                id: _mediaPrimaryFade
                target: _mediaPrimaryText
                property: "opacity"
                from: 0.2
                to: 1.0
                duration: 220
                easing.type: Easing.OutCubic
            }

            SequentialAnimation
            {
                id: _mediaPrimaryHoverMarquee
                loops: Animation.Infinite
                running: false
                PauseAnimation { duration: 250 }
                NumberAnimation
                {
                    target: _mediaPrimaryText
                    property: "x"
                    to: -_mediaPrimaryTextWrap.scrollDistance
                    duration: Math.max(1800, _mediaPrimaryTextWrap.scrollDistance * 28)
                    easing.type: Easing.Linear
                }
                PauseAnimation { duration: 220 }
                NumberAnimation
                {
                    target: _mediaPrimaryText
                    property: "x"
                    to: 0
                    duration: 220
                    easing.type: Easing.OutCubic
                }
            }
        }

        Item
        {
            id: _mediaSecondaryTextWrap
            opacity: mprisControl.detailsOpacity
            Layout.row: 1
            Layout.column: 1
            Layout.preferredWidth: _mediaPrimaryTextWrap.implicitWidth
            Layout.alignment: Qt.AlignTop
            implicitHeight: _mediaSecondaryText.implicitHeight
            clip: true

            Item
            {
                id: _mediaSecondaryViewport
                anchors.fill: parent
                clip: true
                Label
                {
                    id: _mediaSecondaryText
                    font.pointSize: Maui.Style.fontSizes.tiny
                    y: (_mediaSecondaryTextWrap.height - height) / 2
                    color: Maui.Theme.textColor
                    text:
                    {
                        const timestamp = mprisControl.cleanText(mprisControl.bridge ? mprisControl.bridge.mediaTimestamp : "")
                        return timestamp.length > 0 ? timestamp : "--:-- / --:--"
                    }
                    wrapMode: Text.NoWrap
                    width: _mediaSecondaryViewport.width
                    elide: Text.ElideRight
                }
            }
        }
    }

    Maui.ToolActions
    {
        id: _mediaControls
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        opacity: _mediaGrid.opacity
        visible: _mediaGrid.visible
        enabled: _mediaGrid.enabled
        display: ToolButton.IconOnly
        checkable: false
        autoExclusive: false
        expanded: true

        actions: mprisControl.popup ? [sourcesAction, previousAction, playPauseAction, nextAction]
                                    : [previousAction, playPauseAction, nextAction]

        readonly property Action sourcesAction: Action
        {
            icon.name: "application-menu"
            onTriggered: mprisControl.toggleSourcesPopup()
        }

        readonly property Action previousAction: Action
        {
            icon.name: "media-skip-backward"
            onTriggered: mprisControl.bridge.mediaPreviousTrack()
        }

        readonly property Action playPauseAction: Action
        {
            icon.name: mprisControl.bridge && mprisControl.bridge.mediaPlaying ? "media-playback-pause" : "media-playback-start"
            onTriggered: mprisControl.bridge.mediaTogglePlayPause()
        }

        readonly property Action nextAction: Action
        {
            icon.name: "media-skip-forward"
            onTriggered: mprisControl.bridge.mediaNextTrack()
        }
    }

    Item
    {
        id: _popupAnchorMarker
        x: parent.width - (mprisControl.minimal ? _mediaButton.width : _mediaControls.width) / 2
        y: parent.height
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
}
