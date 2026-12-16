// SPDX-License-Identifier: BSD-3-Clause
// Copyright 2026 Nitrux Latinoamericana S.C. <hello@nxos.org>

#pragma once

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QtGlobal>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

class QLocalSocket;
class QNetworkAccessManager;
class QNetworkReply;
class QProcess;
class QTemporaryDir;
class QFileSystemWatcher;
class QTimer;

class ValenzBridge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList keyboardLayouts READ keyboardLayouts NOTIFY keyboardLayoutsChanged FINAL)
    Q_PROPERTY(QString currentKeyboardLayout READ currentKeyboardLayout NOTIFY keyboardLayoutsChanged FINAL)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged FINAL)
    Q_PROPERTY(int currentWorkspace READ currentWorkspace WRITE setCurrentWorkspace NOTIFY currentWorkspaceChanged FINAL)
    Q_PROPERTY(int workspaceCount READ workspaceCount WRITE setWorkspaceCount NOTIFY workspaceCountChanged FINAL)
    Q_PROPERTY(QString mediaTitle READ mediaTitle WRITE setMediaTitle NOTIFY mediaTitleChanged FINAL)
    Q_PROPERTY(QString mediaArtist READ mediaArtist WRITE setMediaArtist NOTIFY mediaArtistChanged FINAL)
    Q_PROPERTY(QString mediaTimestamp READ mediaTimestamp WRITE setMediaTimestamp NOTIFY mediaTimestampChanged FINAL)
    Q_PROPERTY(QString mediaArtSource READ mediaArtSource WRITE setMediaArtSource NOTIFY mediaArtSourceChanged FINAL)
    Q_PROPERTY(bool mediaPlaying READ mediaPlaying WRITE setMediaPlaying NOTIFY mediaPlayingChanged FINAL)
    Q_PROPERTY(bool mprisVisible READ mprisVisible WRITE setMprisVisible NOTIFY mprisVisibleChanged FINAL)
    Q_PROPERTY(bool mprisAlwaysVisible READ mprisAlwaysVisible WRITE setMprisAlwaysVisible NOTIFY mprisAlwaysVisibleChanged FINAL)
    Q_PROPERTY(QVariantList mprisSources READ mprisSources NOTIFY mprisSourcesChanged FINAL)
    Q_PROPERTY(QString focusedWindowTitle READ focusedWindowTitle WRITE setFocusedWindowTitle NOTIFY focusedWindowTitleChanged FINAL)
    Q_PROPERTY(QString focusedWindowIconName READ focusedWindowIconName WRITE setFocusedWindowIconName NOTIFY focusedWindowIconNameChanged FINAL)
    Q_PROPERTY(bool darkMode READ darkMode WRITE setDarkMode NOTIFY darkModeChanged FINAL)
    Q_PROPERTY(bool darkModeAvailable READ darkModeAvailable NOTIFY darkModeChanged FINAL)
    Q_PROPERTY(QString colorScheme READ colorScheme NOTIFY colorSchemeChanged FINAL)
    Q_PROPERTY(bool cameraAvailable READ cameraAvailable NOTIFY cameraStateChanged FINAL)
    Q_PROPERTY(bool cameraEnabled READ cameraEnabled WRITE setCameraEnabled NOTIFY cameraStateChanged FINAL)
    Q_PROPERTY(QVariantList windowList READ windowList NOTIFY windowListChanged FINAL)
    Q_PROPERTY(int focusedWindowFullscreenInternal READ focusedWindowFullscreenInternal NOTIFY focusedWindowFullscreenInternalChanged FINAL)
    Q_PROPERTY(int focusedWindowFullscreenClient READ focusedWindowFullscreenClient NOTIFY focusedWindowFullscreenClientChanged FINAL)
    Q_PROPERTY(bool focusedWindowFullscreen READ focusedWindowFullscreen NOTIFY focusedWindowFullscreenChanged FINAL)
    Q_PROPERTY(QString userRealName READ userRealName CONSTANT)
    Q_PROPERTY(QString userAvatarUrl READ userAvatarUrl CONSTANT)
    Q_PROPERTY(QString controlCenterIconMode READ controlCenterIconMode WRITE setControlCenterIconMode NOTIFY controlCenterIconModeChanged FINAL)
    Q_PROPERTY(QString controlCenterNetworkMode READ controlCenterNetworkMode WRITE setControlCenterNetworkMode NOTIFY controlCenterNetworkModeChanged FINAL)
    Q_PROPERTY(QString controlCenterBluetoothState READ controlCenterBluetoothState WRITE setControlCenterBluetoothState NOTIFY controlCenterBluetoothStateChanged FINAL)
    Q_PROPERTY(QString controlCenterVolumeState READ controlCenterVolumeState WRITE setControlCenterVolumeState NOTIFY controlCenterVolumeStateChanged FINAL)
    Q_PROPERTY(QStringList controlCenterPowerProfiles READ controlCenterPowerProfiles WRITE setControlCenterPowerProfiles NOTIFY controlCenterPowerProfilesChanged FINAL)
    Q_PROPERTY(QString controlCenterPowerProfileCurrent READ controlCenterPowerProfileCurrent WRITE setControlCenterPowerProfileCurrent NOTIFY controlCenterPowerProfileCurrentChanged FINAL)
    Q_PROPERTY(bool controlCenterPowerProfileAutomatic READ controlCenterPowerProfileAutomatic NOTIFY controlCenterPowerProfileAutomaticChanged FINAL)
    Q_PROPERTY(QString controlCenterVolumePercentage READ controlCenterVolumePercentage WRITE setControlCenterVolumePercentage NOTIFY controlCenterVolumePercentageChanged FINAL)
    Q_PROPERTY(bool controlCenterBatteryCharging READ controlCenterBatteryCharging WRITE setControlCenterBatteryCharging NOTIFY controlCenterBatteryChargingChanged FINAL)
    Q_PROPERTY(QString controlCenterBatteryPercentage READ controlCenterBatteryPercentage WRITE setControlCenterBatteryPercentage NOTIFY controlCenterBatteryPercentageChanged FINAL)
    Q_PROPERTY(int controlCenterCpuPercentage READ controlCenterCpuPercentage WRITE setControlCenterCpuPercentage NOTIFY controlCenterCpuPercentageChanged FINAL)
    Q_PROPERTY(int controlCenterCpuTemperature READ controlCenterCpuTemperature NOTIFY controlCenterHardwareMetricsChanged FINAL)
    Q_PROPERTY(int controlCenterGpuPercentage READ controlCenterGpuPercentage NOTIFY controlCenterHardwareMetricsChanged FINAL)
    Q_PROPERTY(int controlCenterGpuTemperature READ controlCenterGpuTemperature NOTIFY controlCenterHardwareMetricsChanged FINAL)
    Q_PROPERTY(int controlCenterVramPercentage READ controlCenterVramPercentage NOTIFY controlCenterHardwareMetricsChanged FINAL)
    Q_PROPERTY(int controlCenterRamPercentage READ controlCenterRamPercentage WRITE setControlCenterRamPercentage NOTIFY controlCenterRamPercentageChanged FINAL)
    Q_PROPERTY(int controlCenterDiskUsagePercentage READ controlCenterDiskUsagePercentage WRITE setControlCenterDiskUsagePercentage NOTIFY controlCenterDiskUsagePercentageChanged FINAL)
    Q_PROPERTY(QString controlCenterDiskUsageText READ controlCenterDiskUsageText WRITE setControlCenterDiskUsageText NOTIFY controlCenterDiskUsageTextChanged FINAL)
    Q_PROPERTY(QString controlCenterBrightnessPercentage READ controlCenterBrightnessPercentage WRITE setControlCenterBrightnessPercentage NOTIFY controlCenterBrightnessPercentageChanged FINAL)
    Q_PROPERTY(bool controlCenterBrightnessAvailable READ controlCenterBrightnessAvailable WRITE setControlCenterBrightnessAvailable NOTIFY controlCenterBrightnessAvailableChanged FINAL)
    Q_PROPERTY(QString controlCenterNetworkState READ controlCenterNetworkState WRITE setControlCenterNetworkState NOTIFY controlCenterNetworkStateChanged FINAL)
    Q_PROPERTY(double controlCenterNetworkUploadRate READ controlCenterNetworkUploadRate NOTIFY controlCenterNetworkUploadRateChanged FINAL)
    Q_PROPERTY(double controlCenterNetworkDownloadRate READ controlCenterNetworkDownloadRate NOTIFY controlCenterNetworkDownloadRateChanged FINAL)
    Q_PROPERTY(bool controlCenterBluetoothEnabled READ controlCenterBluetoothEnabled WRITE setControlCenterBluetoothEnabled NOTIFY controlCenterBluetoothEnabledChanged FINAL)
    Q_PROPERTY(bool controlCenterBluetoothAvailable READ controlCenterBluetoothAvailable WRITE setControlCenterBluetoothAvailable NOTIFY controlCenterBluetoothAvailableChanged FINAL)
    Q_PROPERTY(bool controlCenterWirelessAvailable READ controlCenterWirelessAvailable WRITE setControlCenterWirelessAvailable NOTIFY controlCenterWirelessAvailableChanged FINAL)
    Q_PROPERTY(bool controlCenterWirelessEnabled READ controlCenterWirelessEnabled WRITE setControlCenterWirelessEnabled NOTIFY controlCenterWirelessEnabledChanged FINAL)
    Q_PROPERTY(bool controlCenterWirelessConnected READ controlCenterWirelessConnected NOTIFY controlCenterWirelessConnectedChanged FINAL)
    Q_PROPERTY(bool controlCenterWiredConnected READ controlCenterWiredConnected NOTIFY controlCenterWiredConnectedChanged FINAL)
    Q_PROPERTY(int controlCenterBluetoothConnectedDeviceCount READ controlCenterBluetoothConnectedDeviceCount WRITE setControlCenterBluetoothConnectedDeviceCount NOTIFY controlCenterBluetoothConnectedDeviceCountChanged FINAL)
    Q_PROPERTY(bool controlCenterVolumeMuted READ controlCenterVolumeMuted WRITE setControlCenterVolumeMuted NOTIFY controlCenterVolumeMutedChanged FINAL)
    Q_PROPERTY(QString controlCenterMicrophoneVolumePercentage READ controlCenterMicrophoneVolumePercentage WRITE setControlCenterMicrophoneVolumePercentage NOTIFY controlCenterMicrophoneVolumePercentageChanged FINAL)
    Q_PROPERTY(bool controlCenterMicrophoneAvailable READ controlCenterMicrophoneAvailable WRITE setControlCenterMicrophoneAvailable NOTIFY controlCenterMicrophoneAvailableChanged FINAL)
    Q_PROPERTY(bool controlCenterBatteryAvailable READ controlCenterBatteryAvailable WRITE setControlCenterBatteryAvailable NOTIFY controlCenterBatteryAvailableChanged FINAL)
    Q_PROPERTY(bool controlCenterBatteryOnAcPower READ controlCenterBatteryOnAcPower WRITE setControlCenterBatteryOnAcPower NOTIFY controlCenterBatteryOnAcPowerChanged FINAL)
    Q_PROPERTY(bool controlCenterNightLightEnabled READ controlCenterNightLightEnabled WRITE setControlCenterNightLightEnabled NOTIFY controlCenterNightLightEnabledChanged FINAL)
    Q_PROPERTY(bool controlCenterNightLightAvailable READ controlCenterNightLightAvailable WRITE setControlCenterNightLightAvailable NOTIFY controlCenterNightLightAvailableChanged FINAL)
    Q_PROPERTY(QString controlCenterPowerCommand READ controlCenterPowerCommand WRITE setControlCenterPowerCommand NOTIFY controlCenterPowerCommandChanged FINAL)
    Q_PROPERTY(QString controlCenterSettingsCommand READ controlCenterSettingsCommand WRITE setControlCenterSettingsCommand NOTIFY controlCenterSettingsCommandChanged FINAL)
    Q_PROPERTY(QString launcherCommand READ launcherCommand WRITE setLauncherCommand NOTIFY launcherCommandChanged FINAL)
    Q_PROPERTY(QString clipboardCommand READ clipboardCommand WRITE setClipboardCommand NOTIFY clipboardCommandChanged FINAL)
    Q_PROPERTY(QString controlCenterDiskUsagePath READ controlCenterDiskUsagePath WRITE setControlCenterDiskUsagePath NOTIFY controlCenterDiskUsagePathChanged FINAL)
    Q_PROPERTY(int barHeight READ barHeight NOTIFY barHeightChanged FINAL)
    Q_PROPERTY(int barLayerSpacingTop READ barLayerSpacingTop NOTIFY barLayerSpacingTopChanged FINAL)
    Q_PROPERTY(int barLayerSpacingBottom READ barLayerSpacingBottom NOTIFY barLayerSpacingBottomChanged FINAL)
    Q_PROPERTY(int barLayerSpacingLeft READ barLayerSpacingLeft NOTIFY barLayerSpacingLeftChanged FINAL)
    Q_PROPERTY(int barLayerSpacingRight READ barLayerSpacingRight NOTIFY barLayerSpacingRightChanged FINAL)
    Q_PROPERTY(QString screenPlacement READ screenPlacement WRITE setScreenPlacement NOTIFY screenPlacementChanged FINAL)
    Q_PROPERTY(bool agendaInstalled READ agendaInstalled NOTIFY agendaInstalledChanged FINAL)
    Q_PROPERTY(QVariantList agendaEvents READ agendaEvents NOTIFY agendaEventsChanged FINAL)
    Q_PROPERTY(QString weatherIconName READ weatherIconName WRITE setWeatherIconName NOTIFY weatherIconNameChanged FINAL)
    Q_PROPERTY(QString weatherTemperature READ weatherTemperature WRITE setWeatherTemperature NOTIFY weatherTemperatureChanged FINAL)
    Q_PROPERTY(int weatherTemperatureTrend READ weatherTemperatureTrend NOTIFY weatherTemperatureTrendChanged FINAL)
    Q_PROPERTY(QString weatherConditionLabel READ weatherConditionLabel WRITE setWeatherConditionLabel NOTIFY weatherConditionLabelChanged FINAL)
    Q_PROPERTY(QString weatherLocationName READ weatherLocationName NOTIFY weatherLocationNameChanged FINAL)
    Q_PROPERTY(QString weatherFeelsLike READ weatherFeelsLike NOTIFY weatherFeelsLikeChanged FINAL)
    Q_PROPERTY(QString weatherHumidity READ weatherHumidity NOTIFY weatherHumidityChanged FINAL)
    Q_PROPERTY(QString weatherUvIndex READ weatherUvIndex NOTIFY weatherUvIndexChanged FINAL)
    Q_PROPERTY(QString weatherWindSpeed READ weatherWindSpeed NOTIFY weatherWindSpeedChanged FINAL)
    Q_PROPERTY(QVariantList weatherForecast READ weatherForecast NOTIFY weatherForecastChanged FINAL)
    Q_PROPERTY(double weatherLatitude READ weatherLatitude WRITE setWeatherLatitude NOTIFY weatherLatitudeChanged FINAL)
    Q_PROPERTY(double weatherLongitude READ weatherLongitude WRITE setWeatherLongitude NOTIFY weatherLongitudeChanged FINAL)
    Q_PROPERTY(QString weatherTemperatureUnit READ weatherTemperatureUnit WRITE setWeatherTemperatureUnit NOTIFY weatherTemperatureUnitChanged FINAL)
    Q_PROPERTY(int weatherRefreshMinutes READ weatherRefreshMinutes WRITE setWeatherRefreshMinutes NOTIFY weatherRefreshMinutesChanged FINAL)

public:
    explicit ValenzBridge(QObject *parent = nullptr);
    ~ValenzBridge() override;

    bool enabled() const;
    void setEnabled(bool enabled);
    int currentWorkspace() const;
    void setCurrentWorkspace(int workspace);
    int workspaceCount() const;
    void setWorkspaceCount(int count);
    QString mediaTitle() const;
    void setMediaTitle(const QString &title);
    QString mediaArtist() const;
    void setMediaArtist(const QString &artist);
    QString mediaTimestamp() const;
    void setMediaTimestamp(const QString &timestamp);
    QString mediaArtSource() const;
    void setMediaArtSource(const QString &source);
    bool mediaPlaying() const;
    void setMediaPlaying(bool playing);
    bool mprisVisible() const;
    void setMprisVisible(bool visible);
    bool mprisAlwaysVisible() const;
    void setMprisAlwaysVisible(bool alwaysVisible);
    QVariantList mprisSources() const;
    QString focusedWindowTitle() const;
    void setFocusedWindowTitle(const QString &title);
    QString focusedWindowIconName() const;
    bool darkMode() const;
    void setDarkMode(bool enabled);
    bool darkModeAvailable() const;
    QString colorScheme() const;
    bool cameraAvailable() const;
    bool cameraEnabled() const;
    void setCameraEnabled(bool enabled);
    QVariantList windowList() const;
    void setFocusedWindowIconName(const QString &iconName);
    int focusedWindowFullscreenInternal() const;
    void setFocusedWindowFullscreenInternal(int fullscreen);
    int focusedWindowFullscreenClient() const;
    void setFocusedWindowFullscreenClient(int fullscreen);
    bool focusedWindowFullscreen() const;
    QString userRealName() const;
    QString userAvatarUrl() const;
    QString controlCenterIconMode() const;
    void setControlCenterIconMode(const QString &mode);
    QString controlCenterNetworkMode() const;
    void setControlCenterNetworkMode(const QString &state);
    QString controlCenterBluetoothState() const;
    void setControlCenterBluetoothState(const QString &state);
    QString controlCenterVolumeState() const;
    void setControlCenterVolumeState(const QString &state);
    QStringList controlCenterPowerProfiles() const;
    void setControlCenterPowerProfiles(const QStringList &profiles);
    QString controlCenterPowerProfileCurrent() const;
    void setControlCenterPowerProfileCurrent(const QString &profile);
    bool controlCenterPowerProfileAutomatic() const;
    void setControlCenterPowerProfileAutomatic(bool automatic);
    QString controlCenterVolumePercentage() const;
    void setControlCenterVolumePercentage(const QString &value);
    bool controlCenterBatteryCharging() const;
    void setControlCenterBatteryCharging(bool charging);
    QString controlCenterBatteryPercentage() const;
    void setControlCenterBatteryPercentage(const QString &value);
    int controlCenterCpuPercentage() const;
    void setControlCenterCpuPercentage(int percent);
    int controlCenterCpuTemperature() const { return m_controlCenterCpuTemperature; }
    int controlCenterGpuPercentage() const { return m_controlCenterGpuPercentage; }
    int controlCenterGpuTemperature() const { return m_controlCenterGpuTemperature; }
    int controlCenterVramPercentage() const { return m_controlCenterVramPercentage; }
    int controlCenterRamPercentage() const;
    void setControlCenterRamPercentage(int percent);
    int controlCenterDiskUsagePercentage() const;
    void setControlCenterDiskUsagePercentage(int percent);
    QString controlCenterDiskUsageText() const;
    void setControlCenterDiskUsageText(const QString &text);
    QString controlCenterBrightnessPercentage() const;
    void setControlCenterBrightnessPercentage(const QString &value);
    bool controlCenterBrightnessAvailable() const;
    void setControlCenterBrightnessAvailable(bool available);
    QString controlCenterNetworkState() const;
    void setControlCenterNetworkState(const QString &state);
    double controlCenterNetworkUploadRate() const;
    double controlCenterNetworkDownloadRate() const;
    bool controlCenterBluetoothEnabled() const;
    void setControlCenterBluetoothEnabled(bool enabled);
    bool controlCenterBluetoothAvailable() const;
    void setControlCenterBluetoothAvailable(bool available);
    bool controlCenterWirelessAvailable() const;
    void setControlCenterWirelessAvailable(bool available);
    bool controlCenterWirelessEnabled() const;
    void setControlCenterWirelessEnabled(bool enabled);
    bool controlCenterWirelessConnected() const;
    bool controlCenterWiredConnected() const;
    int controlCenterBluetoothConnectedDeviceCount() const;
    void setControlCenterBluetoothConnectedDeviceCount(int count);
    bool controlCenterVolumeMuted() const;
    void setControlCenterVolumeMuted(bool muted);
    QString controlCenterMicrophoneVolumePercentage() const;
    void setControlCenterMicrophoneVolumePercentage(const QString &value);
    bool controlCenterMicrophoneAvailable() const;
    void setControlCenterMicrophoneAvailable(bool available);
    bool controlCenterBatteryAvailable() const;
    void setControlCenterBatteryAvailable(bool available);
    bool controlCenterBatteryOnAcPower() const;
    void setControlCenterBatteryOnAcPower(bool onAcPower);
    bool controlCenterNightLightEnabled() const;
    void setControlCenterNightLightEnabled(bool enabled);
    bool controlCenterNightLightAvailable() const;
    void setControlCenterNightLightAvailable(bool available);
    QString controlCenterPowerCommand() const;
    void setControlCenterPowerCommand(const QString &command);
    QString controlCenterSettingsCommand() const;
    void setControlCenterSettingsCommand(const QString &command);
    QString launcherCommand() const;
    void setLauncherCommand(const QString &command);
    QString clipboardCommand() const;
    void setClipboardCommand(const QString &command);
    QString controlCenterDiskUsagePath() const;
    void setControlCenterDiskUsagePath(const QString &path);
    int barHeight() const;
    int barLayerSpacingTop() const;
    int barLayerSpacingBottom() const;
    int barLayerSpacingLeft() const;
    int barLayerSpacingRight() const;
    QString screenPlacement() const;
    void setScreenPlacement(const QString &placement);
    bool agendaInstalled() const;
    QVariantList agendaEvents() const;
    QString weatherIconName() const;
    void setWeatherIconName(const QString &iconName);
    QString weatherTemperature() const;
    void setWeatherTemperature(const QString &temperature);
    int weatherTemperatureTrend() const;
    void setWeatherTemperatureTrend(int trend);
    QString weatherConditionLabel() const;
    void setWeatherConditionLabel(const QString &label);
    QString weatherLocationName() const;
    QString weatherFeelsLike() const;
    QString weatherHumidity() const;
    QString weatherUvIndex() const;
    QString weatherWindSpeed() const;
    QVariantList weatherForecast() const;
    void setWeatherFeelsLike(const QString &value);
    void setWeatherHumidity(const QString &value);
    void setWeatherUvIndex(const QString &value);
    void setWeatherWindSpeed(const QString &value);
    void setWeatherForecast(const QVariantList &forecast);
    double weatherLatitude() const;
    void setWeatherLatitude(double latitude);
    double weatherLongitude() const;
    void setWeatherLongitude(double longitude);
    QString weatherTemperatureUnit() const;
    void setWeatherTemperatureUnit(const QString &unit);
    int weatherRefreshMinutes() const;
    void setWeatherRefreshMinutes(int minutes);

    Q_INVOKABLE void executeControlCenterPowerCommand();
    Q_INVOKABLE void executeControlCenterSettingsCommand();
    Q_INVOKABLE void toggleVicinae();
    Q_INVOKABLE void openVicinaeClipboard();
    Q_INVOKABLE void launchToma(const QString &captureType, const QString &mode);
    Q_INVOKABLE void setControlCenterVolumePercentageFromSlider(int percent);
    Q_INVOKABLE void setControlCenterMicrophoneVolumePercentageFromSlider(int percent);
    Q_INVOKABLE void setControlCenterBrightnessPercentageFromSlider(int percent);
    Q_INVOKABLE void setControlCenterRuntimeActive(bool active);
    Q_INVOKABLE void setControlCenterGpuPowerLease(bool active);
    Q_INVOKABLE void goToPreviousWorkspace();
    Q_INVOKABLE void goToNextWorkspace();
    Q_INVOKABLE void moveWindowToWorkspace(const QString &address, int workspace);
    QVariantList keyboardLayouts() const { return m_keyboardLayouts; }
    QString currentKeyboardLayout() const { return m_currentKeyboardLayout; }
    Q_INVOKABLE void refreshKeyboardLayouts();
    Q_INVOKABLE void selectKeyboardLayout(const QString &id);
    Q_INVOKABLE bool refreshWorkspaceState();
    Q_INVOKABLE void focusWindow(const QString &address);
    Q_INVOKABLE void refreshSharedSettings();
    Q_INVOKABLE void mediaPreviousTrack();
    Q_INVOKABLE void mediaTogglePlayPause();
    Q_INVOKABLE void mediaNextTrack();
    Q_INVOKABLE void selectMprisSource(const QString &serviceName);
    Q_INVOKABLE QString configFilePath() const;
    Q_INVOKABLE QVariantList controlCenterDiskUsageOptions() const;
    Q_INVOKABLE void refreshControlCenterSystemResources();
    Q_INVOKABLE void refreshControlCenterRuntimeState();
    Q_INVOKABLE void refreshWeather();
    Q_INVOKABLE void refreshAgendaEvents(const QString &date);
    Q_INVOKABLE void openAgenda();

Q_SIGNALS:
    void keyboardLayoutsChanged();
    void enabledChanged(bool enabled);
    void currentWorkspaceChanged(int currentWorkspace);
    void workspaceCountChanged(int workspaceCount);
    void mediaTitleChanged(const QString &title);
    void mediaArtistChanged(const QString &artist);
    void mediaTimestampChanged(const QString &timestamp);
    void mediaArtSourceChanged(const QString &source);
    void mediaPlayingChanged(bool playing);
    void mprisVisibleChanged(bool visible);
    void mprisAlwaysVisibleChanged(bool alwaysVisible);
    void mprisSourcesChanged();
    void focusedWindowTitleChanged(const QString &title);
    void focusedWindowIconNameChanged(const QString &iconName);
    void darkModeChanged();
    void colorSchemeChanged();
    void cameraStateChanged();
    void windowListChanged();
    void focusedWindowFullscreenInternalChanged(int fullscreen);
    void focusedWindowFullscreenClientChanged(int fullscreen);
    void focusedWindowFullscreenChanged(bool fullscreen);
    void controlCenterPowerCommandChanged(const QString &command);
    void controlCenterSettingsCommandChanged(const QString &command);
    void launcherCommandChanged(const QString &command);
    void clipboardCommandChanged(const QString &command);
    void controlCenterDiskUsagePathChanged(const QString &path);
    void barHeightChanged(int height);
    void barLayerSpacingTopChanged(int spacing);
    void barLayerSpacingBottomChanged(int spacing);
    void barLayerSpacingLeftChanged(int spacing);
    void barLayerSpacingRightChanged(int spacing);
    void screenPlacementChanged(const QString &placement);
    void controlCenterIconModeChanged(const QString &mode);
    void controlCenterNetworkModeChanged(const QString &state);
    void controlCenterBluetoothStateChanged(const QString &state);
    void controlCenterVolumeStateChanged(const QString &state);
    void controlCenterPowerProfilesChanged(const QStringList &profiles);
    void controlCenterPowerProfileCurrentChanged(const QString &profile);
    void controlCenterPowerProfileAutomaticChanged(bool automatic);
    void controlCenterVolumePercentageChanged(const QString &value);
    void controlCenterBatteryChargingChanged(bool charging);
    void controlCenterBatteryPercentageChanged(const QString &value);
    void controlCenterCpuPercentageChanged(int percent);
    void controlCenterHardwareMetricsChanged();
    void controlCenterNetworkSampled();
    void controlCenterRamPercentageChanged(int percent);
    void controlCenterDiskUsagePercentageChanged(int percent);
    void controlCenterDiskUsageTextChanged(const QString &text);
    void controlCenterBrightnessPercentageChanged(const QString &value);
    void controlCenterBrightnessAvailableChanged(bool available);
    void controlCenterNetworkStateChanged(const QString &state);
    void controlCenterNetworkUploadRateChanged(double rate);
    void controlCenterNetworkDownloadRateChanged(double rate);
    void controlCenterBluetoothEnabledChanged(bool enabled);
    void controlCenterBluetoothAvailableChanged(bool available);
    void controlCenterWirelessAvailableChanged(bool available);
    void controlCenterWirelessEnabledChanged(bool enabled);
    void controlCenterWirelessConnectedChanged(bool connected);
    void controlCenterWiredConnectedChanged(bool connected);
    void controlCenterBluetoothConnectedDeviceCountChanged(int count);
    void controlCenterVolumeMutedChanged(bool muted);
    void controlCenterMicrophoneVolumePercentageChanged(const QString &value);
    void controlCenterMicrophoneAvailableChanged(bool available);
    void controlCenterBatteryAvailableChanged(bool available);
    void controlCenterBatteryOnAcPowerChanged(bool onAcPower);
    void controlCenterNightLightEnabledChanged(bool enabled);
    void controlCenterNightLightAvailableChanged(bool available);
    void agendaInstalledChanged(bool installed);
    void agendaEventsChanged();
    void weatherIconNameChanged(const QString &iconName);
    void weatherTemperatureChanged(const QString &temperature);
    void weatherTemperatureTrendChanged(int trend);
    void weatherConditionLabelChanged(const QString &label);
    void weatherLocationNameChanged(const QString &locationName);
    void weatherFeelsLikeChanged(const QString &value);
    void weatherHumidityChanged(const QString &value);
    void weatherUvIndexChanged(const QString &value);
    void weatherWindSpeedChanged(const QString &value);
    void weatherForecastChanged();
    void weatherLatitudeChanged(double latitude);
    void weatherLongitudeChanged(double longitude);
    void weatherTemperatureUnitChanged(const QString &unit);
    void weatherRefreshMinutesChanged(int minutes);
    void tomaRecordingStarted();
    void tomaRecordingFinished();

private Q_SLOTS:
    void scheduleConfigReload();
    void reloadConfig();
    void onMprisPropertiesChanged(const QString &interfaceName, const QVariantMap &changedProperties, const QStringList &invalidatedProperties);
    void onMprisNameOwnerChanged(const QString &serviceName, const QString &oldOwner, const QString &newOwner);
    void onBluezNameOwnerChanged(const QString &serviceName, const QString &oldOwner, const QString &newOwner);
    void onBluezArtworkTransferPropertiesChanged(const QString &interfaceName, const QVariantMap &changedProperties, const QStringList &invalidatedProperties);
    void onWeatherReplyFinished(QNetworkReply *reply);
    void onAgendaCalendarChanged();

private:
    int clampWorkspace(int workspace) const;
    void initializeConfig();
    void initializeConfigWatcher();
    void refreshConfigWatchPaths();
    void connectHyprlandEventSocket();
    void scheduleHyprlandEventSocketReconnect();
    void handleHyprlandEventData();
    void handleHyprlandEventLine(const QString &line);
    void scheduleWorkspaceStateRefresh(int delayMs = 0);
    void scheduleFocusedWindowStateRefresh(int delayMs = 0);
    bool refreshFocusedWindowState();
    bool refreshWindowList();
    void initializeSharedSettingsWatcher();
    void refreshSharedSettingsFromFile();
    bool applyColorScheme(const QString &scheme);
    QString pairedColorScheme(const QString &scheme) const;
    QStringList mprisServiceNames() const;
    QString preferredMprisService() const;
    QVariantMap mprisPlayerProperties(const QString &serviceName) const;
    QVariantMap mprisPlayerMetadata(const QString &serviceName) const;
    qint64 mprisPlayerPositionUs(const QString &serviceName) const;
    QString formatMprisTimeUs(qint64 microseconds) const;
    QString formatMprisTimestamp(qint64 positionUs, qint64 lengthUs) const;
    void refreshMprisState();
    void updateMprisRefreshTimer();
    void clearMprisState();
    void setMprisSources(const QVariantList &sources);
    void updateMprisPlaybackTicker();
    void updateMprisTimestampFromTicker();
    void requestMediaArtwork(const QString &source);
    void requestBluezMediaArtwork(const QString &playerPath, const QString &deviceAddress, const QString &handle, quint16 obexPort);
    void startBluezArtworkTransfer(quint64 requestId);
    void finishBluezArtworkTransfer(bool success);
    void cancelBluezArtworkTransfer();
    void resetBluezArtworkSession();
    void startMediaArtworkRequest(const QUrl &url);
    void handleMediaArtworkReadyRead(QNetworkReply *reply);
    void handleMediaArtworkFinished(QNetworkReply *reply);
    void cancelMediaArtworkRequest();
    void updateMediaArtSource(const QString &source);
    void connectMprisSignalObservers();
    void updateMprisPropertiesSubscription(const QString &serviceName);
    void clearMprisPropertiesSubscription();
    bool invokeMprisPlayerMethod(const QString &method);
    void persistControlCenterState() const;
    void persistMprisState() const;
    void persistWeatherState() const;
    void updateWeatherRefreshTimerInterval();
    void setAgendaInstalled(bool installed);
    void setWeatherLocationName(const QString &locationName);
    void initializeControlCenterRuntime();
    void updateControlCenterRuntimeTimer();
    void refreshControlCenterNetworkState();
    void refreshControlCenterBluetoothState();
    void refreshControlCenterVolumeState();
    void refreshControlCenterSystemResourcesState();
    void refreshControlCenterBatteryState();
    void refreshControlCenterBrightnessState();
    void refreshControlCenterNightLightState();
    void refreshControlCenterPowerProfileState();
    void updateControlCenterPowerProfileCurrentFromSystem(const QString &profile);

    bool m_enabled = true;
    int m_currentWorkspace = 1;
    int m_workspaceCount = 1;
    QString m_mediaTitle;
    QString m_mediaArtist;
    QString m_mediaTimestamp;
    QString m_mediaArtSource;
    bool m_mediaPlaying = false;
    bool m_mprisVisible = false;
    bool m_mprisAlwaysVisible = false;
    QVariantList m_mprisSources;
    QString m_focusedWindowTitle;
    QString m_focusedWindowIconName;
    QStringList m_windowOrder;
    QVariantList m_windowList;
    bool m_darkMode = false;
    bool m_darkModeAvailable = false;
    QString m_colorScheme;
    bool m_cameraAvailable = false;
    bool m_cameraEnabled = false;
    int m_focusedWindowFullscreenInternal = 0;
    int m_focusedWindowFullscreenClient = 0;
    QString m_userRealName;
    QString m_userAvatarPath;
    QString m_controlCenterIconMode;
    QString m_controlCenterNetworkMode;
    QString m_controlCenterBluetoothState;
    QString m_controlCenterVolumeState;
    QStringList m_controlCenterPowerProfiles;
    QString m_controlCenterPowerProfileCurrent;
    bool m_controlCenterPowerProfileAutomatic = true;
    QString m_controlCenterVolumePercentage;
    bool m_controlCenterVolumeMuted = false;
    QString m_controlCenterMicrophoneVolumePercentage = QStringLiteral("0%");
    QString m_controlCenterMicrophoneSource;
    bool m_controlCenterMicrophoneAvailable = false;
    bool m_controlCenterBatteryCharging = false;
    QString m_controlCenterBatteryPercentage;
    int m_controlCenterCpuPercentage = 0;
    int m_controlCenterCpuTemperature = -1;
    int m_controlCenterGpuPercentage = -1;
    int m_controlCenterGpuTemperature = -1;
    int m_controlCenterVramPercentage = -1;
    int m_controlCenterRamPercentage = 0;
    int m_controlCenterDiskUsagePercentage = 0;
    QString m_controlCenterDiskUsageText;
    QString m_controlCenterBrightnessPercentage = QStringLiteral("0%");
    bool m_controlCenterBrightnessAvailable = false;
    QString m_controlCenterNetworkState = QStringLiteral("offline");
    double m_controlCenterNetworkUploadRate = 0.0;
    double m_controlCenterNetworkDownloadRate = 0.0;
    bool m_controlCenterBluetoothEnabled = false;
    bool m_controlCenterBluetoothAvailable = false;
    bool m_controlCenterWirelessAvailable = false;
    bool m_controlCenterWirelessEnabled = false;
    bool m_controlCenterWirelessConnected = false;
    bool m_controlCenterWiredConnected = false;
    int m_controlCenterBluetoothConnectedDeviceCount = 0;
    bool m_controlCenterBatteryAvailable = false;
    bool m_controlCenterBatteryOnAcPower = false;
    bool m_controlCenterNightLightEnabled = false;
    bool m_controlCenterNightLightCommandPending = false;
    bool m_controlCenterNightLightCommandTarget = false;
    int m_controlCenterNightLightPendingChecks = 0;
    bool m_controlCenterNightLightAvailable = false;
    QString m_controlCenterPowerCommand = QStringLiteral("qmlogout");
    QString m_controlCenterSettingsCommand = QStringLiteral("systemsettings");
    QString m_launcherCommand = QStringLiteral("vicinae toggle");
    QString m_clipboardCommand = QStringLiteral("vicinae vicinae://launch/clipboard/history");
    QString m_controlCenterDiskUsagePath = QStringLiteral("/");
    QString m_controlCenterGpuTemperatureDevice;
    QProcess *m_gpuPowerLeaseProcess = nullptr;
    bool m_gpuPowerLeaseRequested = false;
    bool m_gpuPowerLeaseReleaseSent = false;
    QString m_screenPlacement = QStringLiteral("active");
    int m_barHeight = 56;
    int m_barLayerSpacingTop = 0;
    int m_barLayerSpacingBottom = 0;
    int m_barLayerSpacingLeft = 0;
    int m_barLayerSpacingRight = 0;
    bool m_agendaInstalled = false;
    QVariantList m_agendaEvents;
    QString m_agendaDate;
    QString m_agendaCalendarFilePath;
    QFileSystemWatcher *m_agendaCalendarWatcher = nullptr;
    qint64 m_agendaDaemonPid = 0;
    bool m_agendaUiHandoffPending = false;
    QString m_weatherIconName = QStringLiteral("weather-severe-alert");
    QString m_weatherTemperature = QStringLiteral("--°C");
    int m_weatherTemperatureTrend = 0;
    QString m_weatherConditionLabel;
    QString m_weatherLocationName;
    QString m_weatherFeelsLike;
    QString m_weatherHumidity;
    QString m_weatherUvIndex;
    QString m_weatherWindSpeed;
    QVariantList m_weatherForecast;
    double m_weatherLatitude = 40.7128;
    double m_weatherLongitude = -74.0060;
    QString m_weatherTemperatureUnit = QStringLiteral("celsius");
    int m_weatherRefreshMinutes = 20;
    QString m_userConfigPath;
    QString m_userConfigDirPath;
    QFileSystemWatcher *m_configWatcher = nullptr;
    QFileSystemWatcher *m_kdeGlobalsWatcher = nullptr;
    QTimer *m_kdeGlobalsReloadTimer = nullptr;
    QTimer *m_configReloadTimer = nullptr;
    QVariantList m_keyboardLayouts;
    QString m_currentKeyboardLayout;
    QLocalSocket *m_hyprlandEventSocket = nullptr;
    QByteArray m_hyprlandEventBuffer;
    bool m_discardOversizedHyprlandEvent = false;
    QTimer *m_workspaceRefreshTimer = nullptr;
    QTimer *m_focusedWindowRefreshTimer = nullptr;
    QTimer *m_mprisRefreshTimer = nullptr;
    QTimer *m_mprisPlaybackTimer = nullptr;
    QNetworkAccessManager *m_weatherNetwork = nullptr;
    QNetworkAccessManager *m_artworkNetwork = nullptr;
    QNetworkReply *m_artworkReply = nullptr;
    QTimer *m_artworkTimeoutTimer = nullptr;
    QTemporaryDir *m_artworkCacheDir = nullptr;
    QByteArray m_artworkDownloadBuffer;
    QUrl m_artworkRequestedUrl;
    int m_artworkRedirectCount = 0;
    QHash<QString, QString> m_artworkCache;
    QString m_bluezArtworkPlayerPath;
    QString m_bluezArtworkDeviceAddress;
    QString m_bluezArtworkHandle;
    QString m_bluezArtworkSessionPath;
    QString m_bluezArtworkTransferPath;
    QString m_bluezArtworkTargetPath;
    QString m_bluezArtworkSource;
    quint16 m_bluezArtworkObexPort = 0;
    quint64 m_bluezArtworkRequestId = 0;
    bool m_bluezArtworkRequestPending = false;
    QStringList m_artworkCacheOrder;
    QTimer *m_weatherRefreshTimer = nullptr;
    QTimer *m_controlCenterStatusTimer = nullptr;
    bool m_controlCenterRuntimeActive = false;
    bool m_controlCenterRuntimeRefreshInFlight = false;
    bool m_controlCenterRuntimeRefreshPending = false;
    bool m_controlCenterSystemResourcesRefreshInFlight = false;
    bool m_controlCenterSystemResourcesRefreshPending = false;
    QString m_mprisServiceName;
    QString m_mprisPropertiesServiceName;
    qint64 m_mprisTrackLengthUs = 0;
    qint64 m_mprisPositionUs = 0;
    qint64 m_mprisLastPositionUs = 0;
    qint64 m_mprisLastPositionEpochMs = 0;
};
