// SPDX-License-Identifier: BSD-3-Clause
// Copyright 2026 Nitrux Latinoamericana S.C. <hello@nxos.org>

#include "valenzbridge.h"
#include "valenzbridge_p.h"
#include "mauikit_system_control.h"

#include <QDebug>
#include <KCalendarCore/Event>
#include <KCalendarCore/FileStorage>
#include <KCalendarCore/MemoryCalendar>
#include <KCalendarCore/OccurrenceIterator>
#include <QColor>
#include <QDateTime>
#include <QHash>
#include <QSettings>
#include <QFile>
#include <QSet>
#include <QSharedPointer>
#include <QTimeZone>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <QThread>
#include <csignal>
#include <unistd.h>

namespace
{

bool readAgendaCalendarEvents(const QString &filePath, const QDate &selectedDate, QVariantList &events)
{
    if (!selectedDate.isValid() || !QFile::exists(filePath)) return false;

    auto calendar = QSharedPointer<KCalendarCore::MemoryCalendar>::create(QTimeZone::systemTimeZone());
    KCalendarCore::FileStorage storage(calendar, filePath);
    if (!storage.open() || !storage.load()) {
        qWarning() << "[Valenz][Agenda] failed to read calendar file:" << filePath;
        return false;
    }

    QSettings settings(QStringLiteral("Maui"), QStringLiteral("agenda"));
    QHash<qint64, QColor> colors;
    for (const auto &entry : settings.value(QStringLiteral("Agenda/calendarColors")).toStringList()) {
        const auto separator = entry.indexOf(QLatin1Char(9));
        if (separator <= 0) continue;
        const QColor color(entry.mid(separator + 1));
        if (color.isValid()) colors.insert(entry.left(separator).toLongLong(), color);
    }

    // Match MauiKit Calendar's incidenceColor and collectionColor for local events.
    const auto eventColor = [&colors](const KCalendarCore::Event::Ptr &event) {
        const QColor color(event->customProperty("MauiCalendar", "Color"));
        if (color.isValid()) return color;
        const auto id = event->customProperty("MauiCalendar", "CollectionId").toLongLong();
        if (colors.contains(id)) return colors.value(id);
        switch (id) {
        case 0: return QColor(0x1d, 0x99, 0xf3);
        case 1: return QColor(0x52, 0xb7, 0x88);
        case 2: return QColor(0xd8, 0x9b, 0x4a);
        default: return QColor::fromHsv(static_cast<int>((id % 360) * 83 % 360), 160, 220);
        }
    };

    const QDateTime dayStart(selectedDate, QTime(0, 0), QTimeZone::systemTimeZone());
    const QDateTime dayEnd(selectedDate.addDays(1), QTime(0, 0), QTimeZone::systemTimeZone());
    QSet<QString> seen;
    const auto appendEvent = [&events, &eventColor, &seen, &selectedDate, &dayStart, &dayEnd](const KCalendarCore::Event::Ptr &event,
                                                                                 const QDateTime &start) {
        if (!event || !start.isValid()) return;
        const auto end = event->endDateForStart(start);
        if (!end.isValid()) return;
        if (event->allDay()) {
            if (start.date() > selectedDate || end.date() < selectedDate) return;
        } else if (start >= dayEnd || end <= dayStart) {
            return;
        }
        const auto key = event->customProperty("MauiCalendar", "CollectionId") + QLatin1Char(39)
            + event->uid() + QLatin1Char(39)
            + (event->allDay() ? start.date().toString(Qt::ISODate) : QString::number(start.toMSecsSinceEpoch()));
        if (seen.contains(key)) return;
        seen.insert(key);
        events.append(QVariantMap {
            {QStringLiteral("dateKey"), selectedDate.toString(Qt::ISODate)},
            {QStringLiteral("start"), start.toString(Qt::ISODate)},
            {QStringLiteral("end"), end.toString(Qt::ISODate)},
            {QStringLiteral("title"), event->summary()},
            {QStringLiteral("color"), eventColor(event)},
            {QStringLiteral("location"), event->location()},
            {QStringLiteral("description"), event->description()},
            {QStringLiteral("allDay"), event->allDay()}
        });
    };

    KCalendarCore::OccurrenceIterator iterator(*calendar, dayStart.addDays(-1), dayEnd);
    while (iterator.hasNext()) {
        iterator.next();
        appendEvent(iterator.incidence().dynamicCast<KCalendarCore::Event>(), iterator.occurrenceStartDate());
    }
    for (const auto &incidence : calendar->incidences()) {
        const auto event = incidence.dynamicCast<KCalendarCore::Event>();
        if (event && !event->recurs() && !event->hasRecurrenceId())
            appendEvent(event, event->dtStart());
    }
    return true;
}

bool setBluezAdapterPowered(bool enabled)
{
    return MauiKitSystem::setControlCenterBluetoothEnabled(enabled);
}

bool setWirelessRadioEnabled(bool enabled)
{
    return MauiKitSystem::runCommandText(QStringLiteral("nmcli"),
                                         QStringList { QStringLiteral("radio"),
                                                       QStringLiteral("wifi"),
                                                       enabled ? QStringLiteral("on") : QStringLiteral("off") },
                                         nullptr,
                                         1000);
}

}

bool ValenzBridge::enabled() const
{
    return m_enabled;
}

void ValenzBridge::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
        return;

    m_enabled = enabled;
    Q_EMIT enabledChanged(m_enabled);
}

int ValenzBridge::currentWorkspace() const
{
    return m_currentWorkspace;
}

void ValenzBridge::setCurrentWorkspace(int workspace)
{
    const int clampedWorkspace = clampWorkspace(workspace);
    if (m_currentWorkspace == clampedWorkspace)
        return;

    m_currentWorkspace = clampedWorkspace;
    Q_EMIT currentWorkspaceChanged(m_currentWorkspace);
}

int ValenzBridge::workspaceCount() const
{
    return m_workspaceCount;
}

void ValenzBridge::setWorkspaceCount(int count)
{
    const int normalizedCount = qMax(1, count);
    if (m_workspaceCount == normalizedCount)
        return;

    m_workspaceCount = normalizedCount;
    Q_EMIT workspaceCountChanged(m_workspaceCount);

    const int clampedCurrent = clampWorkspace(m_currentWorkspace);
    if (m_currentWorkspace != clampedCurrent)
    {
        m_currentWorkspace = clampedCurrent;
        Q_EMIT currentWorkspaceChanged(m_currentWorkspace);
    }
}

QString ValenzBridge::mediaTitle() const
{
    return m_mediaTitle;
}

void ValenzBridge::setMediaTitle(const QString &title)
{
    if (m_mediaTitle == title)
        return;

    m_mediaTitle = title;
    Q_EMIT mediaTitleChanged(m_mediaTitle);
}

QString ValenzBridge::mediaArtist() const
{
    return m_mediaArtist;
}

void ValenzBridge::setMediaArtist(const QString &artist)
{
    if (m_mediaArtist == artist)
        return;

    m_mediaArtist = artist;
    Q_EMIT mediaArtistChanged(m_mediaArtist);
}

QString ValenzBridge::mediaTimestamp() const
{
    return m_mediaTimestamp;
}

void ValenzBridge::setMediaTimestamp(const QString &timestamp)
{
    if (m_mediaTimestamp == timestamp)
        return;

    m_mediaTimestamp = timestamp;
    Q_EMIT mediaTimestampChanged(m_mediaTimestamp);
}

QString ValenzBridge::mediaArtSource() const
{
    return m_mediaArtSource;
}

void ValenzBridge::setMediaArtSource(const QString &source)
{
    requestMediaArtwork(source);
}

void ValenzBridge::updateMediaArtSource(const QString &source)
{
    if (m_mediaArtSource == source)
        return;

    m_mediaArtSource = source;
    Q_EMIT mediaArtSourceChanged(m_mediaArtSource);
}

bool ValenzBridge::mediaPlaying() const
{
    return m_mediaPlaying;
}

QString ValenzBridge::screenPlacement() const
{
    return m_screenPlacement;
}

void ValenzBridge::setScreenPlacement(const QString &placement)
{
    const QString normalized = normalizeScreenPlacement(placement);
    if (m_screenPlacement == normalized)
        return;

    m_screenPlacement = normalized;
    persistControlCenterState();
    Q_EMIT screenPlacementChanged(m_screenPlacement);
}

void ValenzBridge::setMediaPlaying(bool playing)
{
    if (m_mediaPlaying == playing)
        return;

    m_mediaPlaying = playing;
    Q_EMIT mediaPlayingChanged(m_mediaPlaying);
}

bool ValenzBridge::mprisVisible() const
{
    return m_mprisVisible;
}

void ValenzBridge::setMprisVisible(bool visible)
{
    if (m_mprisVisible == visible)
        return;

    m_mprisVisible = visible;
    Q_EMIT mprisVisibleChanged(m_mprisVisible);
}

bool ValenzBridge::mprisAlwaysVisible() const
{
    return m_mprisAlwaysVisible;
}

void ValenzBridge::setMprisAlwaysVisible(bool alwaysVisible)
{
    if (m_mprisAlwaysVisible == alwaysVisible)
        return;

    m_mprisAlwaysVisible = alwaysVisible;
    persistMprisState();
    Q_EMIT mprisAlwaysVisibleChanged(m_mprisAlwaysVisible);
}

QVariantList ValenzBridge::mprisSources() const
{
    return m_mprisSources;
}

QVariantList ValenzBridge::agendaEvents() const
{
    return m_agendaEvents;
}

bool ValenzBridge::agendaInstalled() const
{
    return m_agendaInstalled;
}

void ValenzBridge::onAgendaCalendarChanged()
{
    if (!m_agendaDate.isEmpty()) refreshAgendaEvents(m_agendaDate);
}

void ValenzBridge::refreshAgendaEvents(const QString &date)
{
    const auto normalizedDate = date.trimmed();
    m_agendaDate = normalizedDate;
    QVariantList events;
    QVariantList fileEvents;
    const bool fileLoaded = readAgendaCalendarEvents(m_agendaCalendarFilePath, QDate::fromString(normalizedDate, Qt::ISODate), fileEvents);
    const auto publishEvents = [this](const QVariantList &updatedEvents) {
        if (m_agendaEvents == updatedEvents) {
            return;
        }
        m_agendaEvents = updatedEvents;
        Q_EMIT agendaEventsChanged();
    };
    if (!normalizedDate.isEmpty()) {
        QDBusInterface agenda(QStringLiteral("org.maui.agenda"), QStringLiteral("/Agenda"), QStringLiteral("org.maui.agenda"), QDBusConnection::sessionBus());
        if (!agenda.isValid()) {
            const auto *busInterface = QDBusConnection::sessionBus().interface();
            const auto serviceState = busInterface ? busInterface->isServiceRegistered(QStringLiteral("org.maui.agenda")) : QDBusReply<bool>();
            const bool serviceRegistered = serviceState.isValid() && serviceState.value();
            qWarning() << "[Valenz][Agenda] D-Bus interface unavailable; service:" << agenda.service()
                       << "path:" << agenda.path() << "interface:" << agenda.interface()
                       << "serviceRegistered:" << serviceRegistered
                       << "error:" << agenda.lastError().name() << agenda.lastError().message();
            if (!serviceRegistered && m_agendaDaemonPid == 0) {
                const auto program = QStandardPaths::findExecutable(QStringLiteral("agenda"));
                if (program.isEmpty()) {
                    qWarning() << "[Valenz][Agenda] cannot start background calendar service: 'agenda' was not found in PATH";
                } else {
                    qint64 daemonPid = 0;
                    if (QProcess::startDetached(program, {QStringLiteral("--reminder-daemon")}, {}, &daemonPid)) {
                        m_agendaDaemonPid = daemonPid;
                    } else {
                        qWarning() << "[Valenz][Agenda] failed to start headless Agenda calendar service:" << program;
                    }
                }
            } else if (serviceRegistered) {
                qWarning() << "[Valenz][Agenda] service owns its D-Bus name but its /Agenda interface is not available yet";
                QTimer::singleShot(250, this, [this, normalizedDate] { refreshAgendaEvents(normalizedDate); });
            }
            if (fileLoaded) publishEvents(fileEvents);
            return;
        } else {
            const QDBusReply<QStringList> reply = agenda.call(QStringLiteral("eventsForDate"), normalizedDate);
            if (!reply.isValid()) {
                qWarning() << "[Valenz][Agenda] eventsForDate D-Bus call failed for" << normalizedDate
                           << "error:" << reply.error().name() << reply.error().message();
                if (fileLoaded) publishEvents(fileEvents);
                return;
            } else {
                const auto serializedEvents = reply.value();
                int eventIndex = 0;
                for (const auto &serialized : serializedEvents) {
                    QJsonParseError parseError;
                    const auto document = QJsonDocument::fromJson(serialized.toUtf8(), &parseError);
                    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
                        qWarning() << "[Valenz][Agenda] invalid event JSON at index" << eventIndex
                                   << "error:" << parseError.errorString();
                        ++eventIndex;
                        continue;
                    }
                    const auto object = document.object();
                    const auto eventDate = object.value(QStringLiteral("dateKey")).toString();
                    const auto title = object.value(QStringLiteral("title")).toString();
                    if (eventDate.isEmpty() || title.isEmpty())
                        qWarning() << "[Valenz][Agenda] event JSON missing dateKey or title at index" << eventIndex;
                    events.append(QVariantMap {
                        {QStringLiteral("dateKey"), eventDate},
                        {QStringLiteral("start"), object.value(QStringLiteral("start")).toString()},
                        {QStringLiteral("end"), object.value(QStringLiteral("end")).toString()},
                        {QStringLiteral("title"), title},
                        {QStringLiteral("location"), object.value(QStringLiteral("location")).toString()},
                        {QStringLiteral("description"), object.value(QStringLiteral("description")).toString()},
                        {QStringLiteral("allDay"), object.value(QStringLiteral("allDay")).toBool()}
                    });
                    ++eventIndex;
                }
            }
        }
    } else {
        qWarning() << "[Valenz][Agenda] skipped event request because the date is empty";
    }
    if (fileLoaded) {
        events = fileEvents;
    }
    publishEvents(events);
}

void ValenzBridge::openAgenda()
{
    const auto program = QStandardPaths::findExecutable(QStringLiteral("agenda"));
    if (program.isEmpty()) {
        qWarning() << "[Valenz][Agenda] could not open Agenda: executable 'agenda' was not found in PATH";
        return;
    }

    if (m_agendaDaemonPid > 0) {
        m_agendaUiHandoffPending = true;
        if (::kill(static_cast<pid_t>(m_agendaDaemonPid), SIGTERM) != 0)
            qWarning() << "[Valenz][Agenda] could not stop its calendar service; pid:" << m_agendaDaemonPid;

        auto *busInterface = QDBusConnection::sessionBus().interface();
        bool serviceReleased = false;
        for (int attempt = 0; attempt < 40 && busInterface; ++attempt) {
            const auto registered = busInterface->isServiceRegistered(QStringLiteral("org.maui.agenda"));
            if (registered.isValid() && !registered.value()) {
                serviceReleased = true;
                break;
            }
            QThread::msleep(50);
        }
        if (!serviceReleased) {
            m_agendaUiHandoffPending = false;
            qWarning() << "[Valenz][Agenda] did not open the GUI because the calendar service did not release its D-Bus name";
            return;
        }
        m_agendaDaemonPid = 0;
    }

    if (!QProcess::startDetached(program, {})) {
        m_agendaUiHandoffPending = false;
        qWarning() << "[Valenz][Agenda] failed to launch Agenda executable:" << program;
        if (!m_agendaDate.isEmpty()) refreshAgendaEvents(m_agendaDate);
        return;
    }
    const bool handedOffDaemon = m_agendaUiHandoffPending;
    m_agendaUiHandoffPending = false;
    if (handedOffDaemon) {
        QTimer::singleShot(3000, this, [this] {
            const auto *busInterface = QDBusConnection::sessionBus().interface();
            if (m_agendaDate.isEmpty() || !busInterface) return;
            const auto registered = busInterface->isServiceRegistered(QStringLiteral("org.maui.agenda"));
            if (registered.isValid() && registered.value()) return;
            m_agendaDaemonPid = 0;
            refreshAgendaEvents(m_agendaDate);
        });
    }
}

void ValenzBridge::setAgendaInstalled(bool installed)
{
    if (m_agendaInstalled == installed)
        return;

    m_agendaInstalled = installed;
    Q_EMIT agendaInstalledChanged(m_agendaInstalled);
}

QString ValenzBridge::weatherIconName() const
{
    return m_weatherIconName;
}

void ValenzBridge::setWeatherIconName(const QString &iconName)
{
    const QString trimmed = iconName.trimmed();
    if (m_weatherIconName == trimmed)
        return;

    m_weatherIconName = trimmed;
    Q_EMIT weatherIconNameChanged(m_weatherIconName);
}

QString ValenzBridge::weatherTemperature() const
{
    return m_weatherTemperature;
}

void ValenzBridge::setWeatherTemperature(const QString &temperature)
{
    const QString trimmed = temperature.trimmed();
    if (m_weatherTemperature == trimmed)
        return;

    m_weatherTemperature = trimmed;
    Q_EMIT weatherTemperatureChanged(m_weatherTemperature);
}

int ValenzBridge::weatherTemperatureTrend() const
{
    return m_weatherTemperatureTrend;
}

void ValenzBridge::setWeatherTemperatureTrend(int trend)
{
    const int normalized = trend > 0 ? 1 : trend < 0 ? -1 : 0;
    if (m_weatherTemperatureTrend == normalized)
        return;

    m_weatherTemperatureTrend = normalized;
    Q_EMIT weatherTemperatureTrendChanged(m_weatherTemperatureTrend);
}

QString ValenzBridge::weatherConditionLabel() const
{
    return m_weatherConditionLabel;
}

void ValenzBridge::setWeatherConditionLabel(const QString &label)
{
    const QString trimmed = label.trimmed();
    if (m_weatherConditionLabel == trimmed)
        return;

    m_weatherConditionLabel = trimmed;
    Q_EMIT weatherConditionLabelChanged(m_weatherConditionLabel);
}

QString ValenzBridge::weatherLocationName() const
{
    return m_weatherLocationName;
}

void ValenzBridge::setWeatherLocationName(const QString &locationName)
{
    const QString trimmed = locationName.trimmed();
    if (m_weatherLocationName == trimmed)
        return;

    m_weatherLocationName = trimmed;
    Q_EMIT weatherLocationNameChanged(m_weatherLocationName);
}

QString ValenzBridge::weatherFeelsLike() const
{
    return m_weatherFeelsLike;
}

QString ValenzBridge::weatherHumidity() const
{
    return m_weatherHumidity;
}

QString ValenzBridge::weatherUvIndex() const
{
    return m_weatherUvIndex;
}

QString ValenzBridge::weatherWindSpeed() const
{
    return m_weatherWindSpeed;
}

QVariantList ValenzBridge::weatherForecast() const
{
    return m_weatherForecast;
}

void ValenzBridge::setWeatherFeelsLike(const QString &value)
{
    if (m_weatherFeelsLike == value)
        return;

    m_weatherFeelsLike = value;
    Q_EMIT weatherFeelsLikeChanged(m_weatherFeelsLike);
}

void ValenzBridge::setWeatherHumidity(const QString &value)
{
    if (m_weatherHumidity == value)
        return;

    m_weatherHumidity = value;
    Q_EMIT weatherHumidityChanged(m_weatherHumidity);
}

void ValenzBridge::setWeatherUvIndex(const QString &value)
{
    if (m_weatherUvIndex == value)
        return;

    m_weatherUvIndex = value;
    Q_EMIT weatherUvIndexChanged(m_weatherUvIndex);
}

void ValenzBridge::setWeatherWindSpeed(const QString &value)
{
    if (m_weatherWindSpeed == value)
        return;

    m_weatherWindSpeed = value;
    Q_EMIT weatherWindSpeedChanged(m_weatherWindSpeed);
}

void ValenzBridge::setWeatherForecast(const QVariantList &forecast)
{
    if (m_weatherForecast == forecast)
        return;

    m_weatherForecast = forecast;
    Q_EMIT weatherForecastChanged();
}

double ValenzBridge::weatherLatitude() const
{
    return m_weatherLatitude;
}

void ValenzBridge::setWeatherLatitude(double latitude)
{
    const double bounded = qBound(-90.0, latitude, 90.0);
    if (qFuzzyCompare(m_weatherLatitude, bounded))
        return;

    m_weatherLatitude = bounded;
    persistWeatherState();
    Q_EMIT weatherLatitudeChanged(m_weatherLatitude);
    refreshWeather();
}

double ValenzBridge::weatherLongitude() const
{
    return m_weatherLongitude;
}

void ValenzBridge::setWeatherLongitude(double longitude)
{
    const double bounded = qBound(-180.0, longitude, 180.0);
    if (qFuzzyCompare(m_weatherLongitude, bounded))
        return;

    m_weatherLongitude = bounded;
    persistWeatherState();
    Q_EMIT weatherLongitudeChanged(m_weatherLongitude);
    refreshWeather();
}

QString ValenzBridge::weatherTemperatureUnit() const
{
    return m_weatherTemperatureUnit;
}

void ValenzBridge::setWeatherTemperatureUnit(const QString &unit)
{
    const QString normalized = normalizeWeatherTemperatureUnit(unit);
    if (m_weatherTemperatureUnit == normalized)
        return;

    m_weatherTemperatureUnit = normalized;
    persistWeatherState();
    Q_EMIT weatherTemperatureUnitChanged(m_weatherTemperatureUnit);
    refreshWeather();
}

int ValenzBridge::weatherRefreshMinutes() const
{
    return m_weatherRefreshMinutes;
}

void ValenzBridge::setWeatherRefreshMinutes(int minutes)
{
    const int normalized = qBound(kWeatherRefreshMinMinutes, minutes, kWeatherRefreshMaxMinutes);
    if (m_weatherRefreshMinutes == normalized)
        return;

    m_weatherRefreshMinutes = normalized;
    updateWeatherRefreshTimerInterval();
    persistWeatherState();
    Q_EMIT weatherRefreshMinutesChanged(m_weatherRefreshMinutes);
    refreshWeather();
}

QString ValenzBridge::focusedWindowTitle() const
{
    return m_focusedWindowTitle;
}

void ValenzBridge::setFocusedWindowTitle(const QString &title)
{
    if (m_focusedWindowTitle == title)
        return;

    m_focusedWindowTitle = title;
    Q_EMIT focusedWindowTitleChanged(m_focusedWindowTitle);
}

QString ValenzBridge::focusedWindowIconName() const
{
    return m_focusedWindowIconName;
}

void ValenzBridge::setFocusedWindowIconName(const QString &iconName)
{
    if (m_focusedWindowIconName == iconName)
        return;

    m_focusedWindowIconName = iconName;
    Q_EMIT focusedWindowIconNameChanged(m_focusedWindowIconName);
}

QVariantList ValenzBridge::windowList() const
{
    return m_windowList;
}

int ValenzBridge::focusedWindowFullscreenInternal() const
{
    return m_focusedWindowFullscreenInternal;
}

void ValenzBridge::setFocusedWindowFullscreenInternal(int fullscreen)
{
    const int normalized = qBound(kFullscreenModeNone, fullscreen, kFullscreenModeMax);
    if (m_focusedWindowFullscreenInternal == normalized)
        return;

    const bool wasFullscreen = focusedWindowFullscreen();
    m_focusedWindowFullscreenInternal = normalized;
    Q_EMIT focusedWindowFullscreenInternalChanged(m_focusedWindowFullscreenInternal);

    const bool isFullscreen = focusedWindowFullscreen();
    if (wasFullscreen != isFullscreen)
        Q_EMIT focusedWindowFullscreenChanged(isFullscreen);
}

int ValenzBridge::focusedWindowFullscreenClient() const
{
    return m_focusedWindowFullscreenClient;
}

void ValenzBridge::setFocusedWindowFullscreenClient(int fullscreen)
{
    const int normalized = qBound(kFullscreenModeNone, fullscreen, kFullscreenModeMax);
    if (m_focusedWindowFullscreenClient == normalized)
        return;

    m_focusedWindowFullscreenClient = normalized;
    Q_EMIT focusedWindowFullscreenClientChanged(m_focusedWindowFullscreenClient);
}

bool ValenzBridge::focusedWindowFullscreen() const
{
    return (m_focusedWindowFullscreenInternal & kFullscreenModeFullscreen) != 0;
}

QString ValenzBridge::userRealName() const
{
    return m_userRealName;
}

QString ValenzBridge::userAvatarUrl() const
{
    return m_userAvatarPath;
}

QString ValenzBridge::controlCenterIconMode() const
{
    return m_controlCenterIconMode;
}

void ValenzBridge::setControlCenterIconMode(const QString &mode)
{
    const QString normalized = MauiKitSystem::normalizeControlCenterIconMode(mode);
    if (m_controlCenterIconMode == normalized)
        return;

    m_controlCenterIconMode = normalized;
    persistControlCenterState();
    Q_EMIT controlCenterIconModeChanged(m_controlCenterIconMode);
}

QString ValenzBridge::controlCenterNetworkMode() const
{
    return m_controlCenterNetworkMode;
}

void ValenzBridge::setControlCenterNetworkMode(const QString &state)
{
    const QString normalized = MauiKitSystem::normalizeControlCenterNetworkMode(state);
    if (m_controlCenterNetworkMode == normalized)
        return;

    m_controlCenterNetworkMode = normalized;
    Q_EMIT controlCenterNetworkModeChanged(m_controlCenterNetworkMode);
}

QString ValenzBridge::controlCenterBluetoothState() const
{
    return m_controlCenterBluetoothState;
}

void ValenzBridge::setControlCenterBluetoothState(const QString &state)
{
    const QString normalized = MauiKitSystem::normalizeControlCenterBluetoothState(state);
    if (m_controlCenterBluetoothState == normalized)
        return;

    m_controlCenterBluetoothState = normalized;
    Q_EMIT controlCenterBluetoothStateChanged(m_controlCenterBluetoothState);
}

QString ValenzBridge::controlCenterVolumeState() const
{
    return m_controlCenterVolumeState;
}

void ValenzBridge::setControlCenterVolumeState(const QString &state)
{
    const QString normalized = MauiKitSystem::normalizeControlCenterVolumeState(state);
    if (m_controlCenterVolumeState == normalized)
        return;

    m_controlCenterVolumeState = normalized;
    Q_EMIT controlCenterVolumeStateChanged(m_controlCenterVolumeState);
}

QStringList ValenzBridge::controlCenterPowerProfiles() const
{
    return m_controlCenterPowerProfiles;
}

void ValenzBridge::setControlCenterPowerProfiles(const QStringList &profiles)
{
    const QStringList normalizedProfiles = normalizePowerProfiles(profiles);
    QString normalizedCurrent = normalizeCurrentPowerProfile(m_controlCenterPowerProfileCurrent, normalizedProfiles);
    if (normalizedCurrent.isEmpty())
        normalizedCurrent = fallbackPowerProfile(normalizedProfiles);

    const bool profilesChanged = m_controlCenterPowerProfiles != normalizedProfiles;
    const bool currentChanged = m_controlCenterPowerProfileCurrent != normalizedCurrent;
    if (!profilesChanged && !currentChanged)
        return;

    m_controlCenterPowerProfiles = normalizedProfiles;
    m_controlCenterPowerProfileCurrent = normalizedCurrent;

    if (profilesChanged)
        Q_EMIT controlCenterPowerProfilesChanged(m_controlCenterPowerProfiles);
    if (currentChanged)
        Q_EMIT controlCenterPowerProfileCurrentChanged(m_controlCenterPowerProfileCurrent);
}

QString ValenzBridge::controlCenterPowerProfileCurrent() const
{
    return m_controlCenterPowerProfileCurrent;
}

void ValenzBridge::updateControlCenterPowerProfileCurrentFromSystem(const QString &profile)
{
    const QString normalized = normalizeCurrentPowerProfile(profile, m_controlCenterPowerProfiles);
    if (normalized.isEmpty() || m_controlCenterPowerProfileCurrent == normalized)
        return;

    m_controlCenterPowerProfileCurrent = normalized;
    Q_EMIT controlCenterPowerProfileCurrentChanged(m_controlCenterPowerProfileCurrent);
}

void ValenzBridge::setControlCenterPowerProfileCurrent(const QString &profile)
{
    const QString normalized = normalizeCurrentPowerProfile(profile, m_controlCenterPowerProfiles);
    if (normalized.isEmpty() || m_controlCenterPowerProfileCurrent == normalized)
        return;

    if (!MauiKitSystem::setCurrentPowerProfile(normalized))
    {
        refreshControlCenterPowerProfileState();
        return;
    }

    updateControlCenterPowerProfileCurrentFromSystem(normalized);
}


bool ValenzBridge::controlCenterPowerProfileAutomatic() const
{
    return m_controlCenterPowerProfileAutomatic;
}

void ValenzBridge::setControlCenterPowerProfileAutomatic(bool automatic)
{
    if (m_controlCenterPowerProfileAutomatic == automatic)
        return;

    m_controlCenterPowerProfileAutomatic = automatic;
    Q_EMIT controlCenterPowerProfileAutomaticChanged(m_controlCenterPowerProfileAutomatic);
}

QString ValenzBridge::controlCenterVolumePercentage() const
{
    return m_controlCenterVolumePercentage;
}

void ValenzBridge::setControlCenterVolumePercentage(const QString &value)
{
    const QString normalized = MauiKitSystem::normalizeBatteryPercentage(value);
    if (m_controlCenterVolumePercentage == normalized)
        return;

    m_controlCenterVolumePercentage = normalized;
    Q_EMIT controlCenterVolumePercentageChanged(m_controlCenterVolumePercentage);
}

QString ValenzBridge::controlCenterMicrophoneVolumePercentage() const
{
    return m_controlCenterMicrophoneVolumePercentage;
}

void ValenzBridge::setControlCenterMicrophoneVolumePercentage(const QString &value)
{
    const QString normalized = MauiKitSystem::normalizeBatteryPercentage(value);
    if (m_controlCenterMicrophoneVolumePercentage == normalized)
        return;

    m_controlCenterMicrophoneVolumePercentage = normalized;
    Q_EMIT controlCenterMicrophoneVolumePercentageChanged(m_controlCenterMicrophoneVolumePercentage);
}

bool ValenzBridge::controlCenterMicrophoneAvailable() const
{
    return m_controlCenterMicrophoneAvailable;
}

void ValenzBridge::setControlCenterMicrophoneAvailable(bool available)
{
    if (m_controlCenterMicrophoneAvailable == available)
        return;

    m_controlCenterMicrophoneAvailable = available;
    Q_EMIT controlCenterMicrophoneAvailableChanged(m_controlCenterMicrophoneAvailable);
}

bool ValenzBridge::controlCenterBatteryCharging() const
{
    return m_controlCenterBatteryCharging;
}

void ValenzBridge::setControlCenterBatteryCharging(bool charging)
{
    if (m_controlCenterBatteryCharging == charging)
        return;

    m_controlCenterBatteryCharging = charging;
    Q_EMIT controlCenterBatteryChargingChanged(m_controlCenterBatteryCharging);
}

QString ValenzBridge::controlCenterBatteryPercentage() const
{
    return m_controlCenterBatteryPercentage;
}

void ValenzBridge::setControlCenterBatteryPercentage(const QString &value)
{
    const QString normalized = MauiKitSystem::normalizeBatteryPercentage(value);
    if (m_controlCenterBatteryPercentage == normalized)
        return;

    m_controlCenterBatteryPercentage = normalized;
    Q_EMIT controlCenterBatteryPercentageChanged(m_controlCenterBatteryPercentage);
}

int ValenzBridge::controlCenterCpuPercentage() const
{
    return m_controlCenterCpuPercentage;
}

void ValenzBridge::setControlCenterCpuPercentage(int percent)
{
    const int normalized = qBound(0, percent, 100);
    if (m_controlCenterCpuPercentage == normalized)
        return;

    m_controlCenterCpuPercentage = normalized;
    Q_EMIT controlCenterCpuPercentageChanged(m_controlCenterCpuPercentage);
}

int ValenzBridge::controlCenterRamPercentage() const
{
    return m_controlCenterRamPercentage;
}

void ValenzBridge::setControlCenterRamPercentage(int percent)
{
    const int normalized = qBound(0, percent, 100);
    if (m_controlCenterRamPercentage == normalized)
        return;

    m_controlCenterRamPercentage = normalized;
    Q_EMIT controlCenterRamPercentageChanged(m_controlCenterRamPercentage);
}

int ValenzBridge::controlCenterDiskUsagePercentage() const
{
    return m_controlCenterDiskUsagePercentage;
}

void ValenzBridge::setControlCenterDiskUsagePercentage(int percent)
{
    const int normalized = qBound(0, percent, 100);
    if (m_controlCenterDiskUsagePercentage == normalized)
        return;

    m_controlCenterDiskUsagePercentage = normalized;
    Q_EMIT controlCenterDiskUsagePercentageChanged(m_controlCenterDiskUsagePercentage);
}

QString ValenzBridge::controlCenterDiskUsageText() const
{
    return m_controlCenterDiskUsageText;
}

void ValenzBridge::setControlCenterDiskUsageText(const QString &text)
{
    const QString normalized = text.trimmed();
    if (m_controlCenterDiskUsageText == normalized)
        return;

    m_controlCenterDiskUsageText = normalized;
    Q_EMIT controlCenterDiskUsageTextChanged(m_controlCenterDiskUsageText);
}

QString ValenzBridge::controlCenterBrightnessPercentage() const
{
    return m_controlCenterBrightnessPercentage;
}

void ValenzBridge::setControlCenterBrightnessPercentage(const QString &value)
{
    const QString normalized = MauiKitSystem::normalizeBatteryPercentage(value);
    if (m_controlCenterBrightnessPercentage == normalized)
        return;

    m_controlCenterBrightnessPercentage = normalized;
    Q_EMIT controlCenterBrightnessPercentageChanged(m_controlCenterBrightnessPercentage);
}

bool ValenzBridge::controlCenterBrightnessAvailable() const
{
    return m_controlCenterBrightnessAvailable;
}

void ValenzBridge::setControlCenterBrightnessAvailable(bool available)
{
    if (m_controlCenterBrightnessAvailable == available)
        return;

    m_controlCenterBrightnessAvailable = available;
    Q_EMIT controlCenterBrightnessAvailableChanged(m_controlCenterBrightnessAvailable);
}

QString ValenzBridge::controlCenterNetworkState() const
{
    return m_controlCenterNetworkState;
}

void ValenzBridge::setControlCenterNetworkState(const QString &state)
{
    const QString normalized = MauiKitSystem::normalizeControlCenterNetworkMode(state);
    if (m_controlCenterNetworkState == normalized)
        return;

    m_controlCenterNetworkState = normalized;
    Q_EMIT controlCenterNetworkStateChanged(m_controlCenterNetworkState);
}

double ValenzBridge::controlCenterNetworkUploadRate() const
{
    return m_controlCenterNetworkUploadRate;
}

double ValenzBridge::controlCenterNetworkDownloadRate() const
{
    return m_controlCenterNetworkDownloadRate;
}

bool ValenzBridge::controlCenterBluetoothEnabled() const
{
    return m_controlCenterBluetoothEnabled;
}

void ValenzBridge::setControlCenterBluetoothEnabled(bool enabled)
{
    if (!MauiKitSystem::controlCenterBluetoothAvailable())
    {
        if (m_controlCenterBluetoothEnabled)
        {
            m_controlCenterBluetoothEnabled = false;
            Q_EMIT controlCenterBluetoothEnabledChanged(m_controlCenterBluetoothEnabled);
        }
        setControlCenterBluetoothState(QStringLiteral("off"));
        return;
    }

    if (m_controlCenterBluetoothEnabled == enabled)
    {
        setControlCenterBluetoothState(enabled ? QStringLiteral("on") : QStringLiteral("off"));
        return;
    }

    if (!setBluezAdapterPowered(enabled))
        return;

    m_controlCenterBluetoothEnabled = enabled;
    Q_EMIT controlCenterBluetoothEnabledChanged(m_controlCenterBluetoothEnabled);
    setControlCenterBluetoothState(enabled ? QStringLiteral("on") : QStringLiteral("off"));
}

bool ValenzBridge::controlCenterBluetoothAvailable() const
{
    return m_controlCenterBluetoothAvailable;
}

void ValenzBridge::setControlCenterBluetoothAvailable(bool available)
{
    if (m_controlCenterBluetoothAvailable == available)
        return;

    m_controlCenterBluetoothAvailable = available;
    Q_EMIT controlCenterBluetoothAvailableChanged(m_controlCenterBluetoothAvailable);
}

bool ValenzBridge::controlCenterWirelessAvailable() const
{
    return m_controlCenterWirelessAvailable;
}

void ValenzBridge::setControlCenterWirelessAvailable(bool available)
{
    if (m_controlCenterWirelessAvailable == available)
        return;

    m_controlCenterWirelessAvailable = available;
    Q_EMIT controlCenterWirelessAvailableChanged(m_controlCenterWirelessAvailable);
}

bool ValenzBridge::controlCenterWirelessEnabled() const
{
    return m_controlCenterWirelessEnabled;
}

void ValenzBridge::setControlCenterWirelessEnabled(bool enabled)
{
    const bool available = MauiKitSystem::controlCenterWirelessAvailable();
    setControlCenterWirelessAvailable(available);

    if (!available)
    {
        if (m_controlCenterWirelessEnabled)
        {
            m_controlCenterWirelessEnabled = false;
            Q_EMIT controlCenterWirelessEnabledChanged(m_controlCenterWirelessEnabled);
        }
        return;
    }

    if (m_controlCenterWirelessEnabled == enabled)
        return;

    if (setWirelessRadioEnabled(enabled))
    {
        m_controlCenterWirelessEnabled = enabled;
        Q_EMIT controlCenterWirelessEnabledChanged(m_controlCenterWirelessEnabled);
    }

    refreshControlCenterRuntimeState();
}

bool ValenzBridge::controlCenterWirelessConnected() const
{
    return m_controlCenterWirelessConnected;
}

bool ValenzBridge::controlCenterWiredConnected() const
{
    return m_controlCenterWiredConnected;
}

int ValenzBridge::controlCenterBluetoothConnectedDeviceCount() const
{
    return m_controlCenterBluetoothConnectedDeviceCount;
}

void ValenzBridge::setControlCenterBluetoothConnectedDeviceCount(int count)
{
    const int normalized = qMax(0, count);
    if (m_controlCenterBluetoothConnectedDeviceCount == normalized)
        return;

    m_controlCenterBluetoothConnectedDeviceCount = normalized;
    Q_EMIT controlCenterBluetoothConnectedDeviceCountChanged(m_controlCenterBluetoothConnectedDeviceCount);
}

bool ValenzBridge::controlCenterVolumeMuted() const
{
    return m_controlCenterVolumeMuted;
}

void ValenzBridge::setControlCenterVolumeMuted(bool muted)
{
    if (m_controlCenterVolumeMuted == muted)
        return;

    m_controlCenterVolumeMuted = muted;
    Q_EMIT controlCenterVolumeMutedChanged(m_controlCenterVolumeMuted);
}

bool ValenzBridge::controlCenterBatteryAvailable() const
{
    return m_controlCenterBatteryAvailable;
}

void ValenzBridge::setControlCenterBatteryAvailable(bool available)
{
    if (m_controlCenterBatteryAvailable == available)
        return;

    m_controlCenterBatteryAvailable = available;
    Q_EMIT controlCenterBatteryAvailableChanged(m_controlCenterBatteryAvailable);
}

bool ValenzBridge::controlCenterBatteryOnAcPower() const
{
    return m_controlCenterBatteryOnAcPower;
}

void ValenzBridge::setControlCenterBatteryOnAcPower(bool onAcPower)
{
    if (m_controlCenterBatteryOnAcPower == onAcPower)
        return;

    m_controlCenterBatteryOnAcPower = onAcPower;
    Q_EMIT controlCenterBatteryOnAcPowerChanged(m_controlCenterBatteryOnAcPower);
}

bool ValenzBridge::controlCenterNightLightEnabled() const
{
    return m_controlCenterNightLightEnabled;
}

bool ValenzBridge::controlCenterNightLightAvailable() const
{
    return m_controlCenterNightLightAvailable;
}

void ValenzBridge::setControlCenterNightLightAvailable(bool available)
{
    if (m_controlCenterNightLightAvailable == available)
        return;

    m_controlCenterNightLightAvailable = available;
    Q_EMIT controlCenterNightLightAvailableChanged(m_controlCenterNightLightAvailable);
}

QString ValenzBridge::controlCenterPowerCommand() const
{
    return m_controlCenterPowerCommand;
}

void ValenzBridge::setControlCenterPowerCommand(const QString &command)
{
    const QString normalized = normalizePowerCommand(command);
    if (m_controlCenterPowerCommand == normalized)
        return;

    m_controlCenterPowerCommand = normalized;
    persistControlCenterState();
    Q_EMIT controlCenterPowerCommandChanged(m_controlCenterPowerCommand);
}

QString ValenzBridge::launcherCommand() const
{
    return m_launcherCommand;
}

void ValenzBridge::setLauncherCommand(const QString &command)
{
    const QString normalized = command.trimmed().isEmpty() ? QStringLiteral("vicinae toggle") : command.trimmed();
    if (m_launcherCommand == normalized)
        return;
    m_launcherCommand = normalized;
    persistControlCenterState();
    Q_EMIT launcherCommandChanged(m_launcherCommand);
}

QString ValenzBridge::clipboardCommand() const
{
    return m_clipboardCommand;
}

void ValenzBridge::setClipboardCommand(const QString &command)
{
    const QString normalized = command.trimmed().isEmpty() ? QStringLiteral("vicinae vicinae://launch/clipboard/history") : command.trimmed();
    if (m_clipboardCommand == normalized)
        return;
    m_clipboardCommand = normalized;
    persistControlCenterState();
    Q_EMIT clipboardCommandChanged(m_clipboardCommand);
}

QString ValenzBridge::controlCenterSettingsCommand() const
{
    return m_controlCenterSettingsCommand;
}

void ValenzBridge::setControlCenterSettingsCommand(const QString &command)
{
    const QString normalized = command.trimmed().isEmpty() ? QStringLiteral("systemsettings") : command.trimmed();
    if (m_controlCenterSettingsCommand == normalized)
        return;

    m_controlCenterSettingsCommand = normalized;
    persistControlCenterState();
    Q_EMIT controlCenterSettingsCommandChanged(m_controlCenterSettingsCommand);
}

QString ValenzBridge::controlCenterDiskUsagePath() const
{
    return m_controlCenterDiskUsagePath;
}

void ValenzBridge::setControlCenterDiskUsagePath(const QString &path)
{
    QString normalized = path.trimmed();
    if (normalized.isEmpty())
        normalized = QStringLiteral("/");
    if (!normalized.startsWith(QLatin1Char('/')))
        normalized.prepend(QLatin1Char('/'));

    if (m_controlCenterDiskUsagePath == normalized)
        return;

    m_controlCenterDiskUsagePath = normalized;
    persistControlCenterState();
    refreshControlCenterSystemResourcesState();
    Q_EMIT controlCenterDiskUsagePathChanged(m_controlCenterDiskUsagePath);
}
