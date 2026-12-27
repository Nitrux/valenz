// SPDX-License-Identifier: BSD-3-Clause
// Copyright 2026 Nitrux Latinoamericana S.C. <hello@nxos.org>

#include "valenzbridge.h"
#include "valenzbridge_p.h"

#include <QDBusConnection>
#include <QDBusServiceWatcher>
#include <QDir>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <QTemporaryDir>
#include <utility>

ValenzBridge::ValenzBridge(QObject *parent)
    : QObject(parent)
{
    initializeConfig();
    refreshSharedSettingsFromFile();
    setAgendaInstalled(isAgendaInstalled());

    // Waydroid can create the launcher and its PNG in either order after login.
    auto *waydroidWatcher = new QFileSystemWatcher(this);
    auto *waydroidReload = new QTimer(this);
    waydroidReload->setSingleShot(true);
    waydroidReload->setInterval(250);
    const auto waydroidFiles = [waydroidWatcher]() {
        const QString apps = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation);
        const QString icons = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
            + QStringLiteral("/waydroid/data/icons");
        QStringList paths;
        for (QString path : {apps, icons})
        {
            // Watch the nearest existing parent until the first install creates the directory.
            while (!path.isEmpty() && !QFileInfo(path).isDir())
                path = QFileInfo(path).absolutePath();
            if (!path.isEmpty() && !QDir(path).isRoot() && !paths.contains(path))
                paths.append(path);
        }
        for (const auto &path : waydroidWatcher->directories())
            if (!paths.contains(path))
                waydroidWatcher->removePath(path);
        for (const auto &path : std::as_const(paths))
            if (!waydroidWatcher->directories().contains(path))
                waydroidWatcher->addPath(path);

        return QDir(apps).entryList({QStringLiteral("waydroid.*.desktop")}, QDir::Files)
            + QDir(icons).entryList({QStringLiteral("*.png")}, QDir::Files);
    };
    connect(waydroidWatcher, &QFileSystemWatcher::directoryChanged, waydroidReload,
            [waydroidReload] { waydroidReload->start(); });
    connect(waydroidReload, &QTimer::timeout, this, [this, waydroidFiles, previous = waydroidFiles()]() mutable {
        const auto current = waydroidFiles();
        if (current == previous)
            return;
        previous = current;
        desktopIconLookup() = buildDesktopIconLookup();
        refreshFocusedWindowState();
    });

    m_agendaCalendarFilePath = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + QStringLiteral("/Maui/agenda/default.ics");
    m_agendaCalendarWatcher = new QFileSystemWatcher(this);
    const auto watchAgendaCalendar = [this](const QString &) {
        const QFileInfo calendarFile(m_agendaCalendarFilePath);
        const QStringList directories {
            QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation),
            calendarFile.dir().absolutePath(),
            calendarFile.dir().absolutePath() + QStringLiteral("/..")
        };
        for (const auto &directory : directories) {
            const auto path = QDir(directory).canonicalPath();
            if (!path.isEmpty() && !m_agendaCalendarWatcher->directories().contains(path))
                m_agendaCalendarWatcher->addPath(path);
        }
        if (calendarFile.exists() && !m_agendaCalendarWatcher->files().contains(m_agendaCalendarFilePath))
            m_agendaCalendarWatcher->addPath(m_agendaCalendarFilePath);
        if (!m_agendaDate.isEmpty())
            QTimer::singleShot(100, this, [this] { refreshAgendaEvents(m_agendaDate); });
    };
    connect(m_agendaCalendarWatcher, &QFileSystemWatcher::fileChanged, this, watchAgendaCalendar);
    connect(m_agendaCalendarWatcher, &QFileSystemWatcher::directoryChanged, this, watchAgendaCalendar);
    watchAgendaCalendar({});
    QDBusConnection::sessionBus().connect(QStringLiteral("org.maui.agenda"), QStringLiteral("/Agenda"),
                                          QStringLiteral("org.maui.agenda"), QStringLiteral("calendarChanged"),
                                          this, SLOT(onAgendaCalendarChanged()));
    auto *agendaWatcher = new QDBusServiceWatcher(QStringLiteral("org.maui.agenda"), QDBusConnection::sessionBus(),
                                                   QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(agendaWatcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &newOwner) {
                if (!newOwner.isEmpty()) {
                    if (!m_agendaDate.isEmpty()) refreshAgendaEvents(m_agendaDate);
                    return;
                }

                if (m_agendaUiHandoffPending || m_agendaDate.isEmpty()) return;
                QTimer::singleShot(1000, this, [this] {
                    const auto *busInterface = QDBusConnection::sessionBus().interface();
                    if (m_agendaUiHandoffPending || m_agendaDate.isEmpty() || !busInterface) return;
                    const auto registered = busInterface->isServiceRegistered(QStringLiteral("org.maui.agenda"));
                    if (registered.isValid() && registered.value()) return;
                    m_agendaDaemonPid = 0;
                    refreshAgendaEvents(m_agendaDate);
                });
            });

    m_weatherNetwork = new QNetworkAccessManager(this);
    connect(m_weatherNetwork, &QNetworkAccessManager::finished, this, &ValenzBridge::onWeatherReplyFinished);

    m_artworkNetwork = new QNetworkAccessManager(this);
    m_artworkCacheDir = new QTemporaryDir(QDir::tempPath() + QStringLiteral("/valenz-artwork-XXXXXX"));
    m_artworkTimeoutTimer = new QTimer(this);
    m_artworkTimeoutTimer->setSingleShot(true);
    connect(m_artworkTimeoutTimer, &QTimer::timeout, this, [this] {
        if (m_artworkReply)
            m_artworkReply->abort();
    });

    m_weatherRefreshTimer = new QTimer(this);
    m_weatherRefreshTimer->setTimerType(Qt::CoarseTimer);
    connect(m_weatherRefreshTimer, &QTimer::timeout, this, &ValenzBridge::refreshWeather);
    updateWeatherRefreshTimerInterval();
    refreshKeyboardLayouts();
    refreshWorkspaceState();
    refreshFocusedWindowState();
    connectHyprlandEventSocket();
    connectMprisSignalObservers();

    m_mprisRefreshTimer = new QTimer(this);
    m_mprisRefreshTimer->setInterval(kMprisRefreshIntervalMs);
    m_mprisRefreshTimer->setTimerType(Qt::CoarseTimer);
    connect(m_mprisRefreshTimer, &QTimer::timeout, this, &ValenzBridge::refreshMprisState);

    m_mprisPlaybackTimer = new QTimer(this);
    m_mprisPlaybackTimer->setInterval(kMprisPlaybackTickMs);
    m_mprisPlaybackTimer->setTimerType(Qt::CoarseTimer);
    connect(m_mprisPlaybackTimer, &QTimer::timeout, this, &ValenzBridge::updateMprisTimestampFromTicker);

    refreshMprisState();
    updateMprisRefreshTimer();
    QTimer::singleShot(0, this, &ValenzBridge::refreshWeather);
    initializeControlCenterRuntime();
    initializeConfigWatcher();
}

ValenzBridge::~ValenzBridge()
{
    setControlCenterGpuPowerLease(false);
    if (m_gpuPowerLeaseProcess)
        m_gpuPowerLeaseProcess->waitForFinished(2000);
    cancelMediaArtworkRequest();
    resetBluezArtworkSession();
    delete m_artworkCacheDir;
}

namespace
{
bool startDetachedVicinaeCommand(const QString &command)
{
    QStringList parts = QProcess::splitCommand(command.trimmed());
    if (parts.isEmpty())
        return false;
    const QString program = parts.takeFirst();
    return !program.isEmpty() && QProcess::startDetached(program, parts);
}
}

void ValenzBridge::toggleVicinae()
{
    if (!startDetachedVicinaeCommand(m_launcherCommand))
        startDetachedVicinaeCommand(QStringLiteral("vicinae toggle"));
}

void ValenzBridge::openVicinaeClipboard()
{
    if (!startDetachedVicinaeCommand(m_clipboardCommand))
        startDetachedVicinaeCommand(QStringLiteral("vicinae vicinae://launch/clipboard/history"));
}

void ValenzBridge::launchToma(const QString &captureType, const QString &mode)
{
    const QString action = captureType.trimmed().toLower();
    const QString flag = mode.trimmed().toLower();
    const bool validAction = action == QStringLiteral("screenshot") || action == QStringLiteral("record");
    const bool stopRecording = action == QStringLiteral("record") && flag == QStringLiteral("-stop");
    const bool validMode = stopRecording
            || flag == QStringLiteral("-f")
            || flag == QStringLiteral("-s")
            || flag == QStringLiteral("-w");

    if (!validAction || !validMode)
        return;

    QStringList arguments{action, flag};
    if (action == QStringLiteral("record") && !stopRecording)
        arguments.append(QStringLiteral("--source=valenz"));

    if (action == QStringLiteral("record") && !stopRecording)
    {
        auto *process = new QProcess(this);
        process->setProcessChannelMode(QProcess::MergedChannels);
        process->setStandardInputFile(QProcess::nullDevice());

        connect(process, &QProcess::readyReadStandardOutput, this, [this, process] {
            QByteArray output = process->property("tomaOutput").toByteArray();
            output.append(process->readAllStandardOutput());
            const QByteArray marker = QByteArrayLiteral("TOMA_RECORDING_STARTED\n");
            if (!process->property("recordingStarted").toBool() && output.contains(marker))
            {
                process->setProperty("recordingStarted", true);
                Q_EMIT tomaRecordingStarted();
            }
            if (output.size() >= marker.size())
                output = output.right(marker.size() - 1);
            process->setProperty("tomaOutput", output);
        });

        connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, [this, process](int, QProcess::ExitStatus) {
            if (process->property("recordingStarted").toBool()
                && !process->property("recordingFinished").toBool())
            {
                process->setProperty("recordingFinished", true);
                Q_EMIT tomaRecordingFinished();
            }
            process->deleteLater();
        });

        connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError) {
            if (process->property("recordingStarted").toBool()
                && !process->property("recordingFinished").toBool())
            {
                process->setProperty("recordingFinished", true);
                Q_EMIT tomaRecordingFinished();
            }
            process->deleteLater();
        });

        process->start(QStringLiteral("toma"), arguments);
        return;
    }

    QProcess::startDetached(QStringLiteral("toma"), arguments);
}
