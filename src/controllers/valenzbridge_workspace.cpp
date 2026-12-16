// SPDX-License-Identifier: BSD-3-Clause
// Copyright 2026 Nitrux Latinoamericana S.C. <hello@nxos.org>

#include "valenzbridge.h"
#include "valenzbridge_p.h"

#include <QHash>

namespace
{
constexpr qsizetype kMaximumHyprlandEventLineBytes = 16 * 1024;
constexpr qint64 kHyprlandReadChunkBytes = 4096;
}

void ValenzBridge::refreshKeyboardLayouts()
{
    QJsonValue devices;
    QVariantList layouts;
    QString current;
    if (runHyprctlJson(QStringList { QStringLiteral("-j"), QStringLiteral("devices") }, &devices))
    {
        const auto keyboards = devices.toObject().value(QStringLiteral("keyboards")).toArray();
        QJsonObject keyboard;
        for (const auto &value : keyboards)
        {
            if (keyboard.isEmpty() || value.toObject().value(QStringLiteral("main")).toBool())
                keyboard = value.toObject();
            if (value.toObject().value(QStringLiteral("main")).toBool())
                break;
        }
        const auto codes = keyboard.value(QStringLiteral("layout")).toString().split(QLatin1Char(','));
        const auto variants = keyboard.value(QStringLiteral("variant")).toString().split(QLatin1Char(','));
        const int active = keyboard.value(QStringLiteral("active_layout_index")).toInt(-1);
        for (int index = 0; index < codes.size(); ++index)
        {
            const QString code = codes.at(index).trimmed();
            if (code.isEmpty())
                continue;
            const QString variant = variants.value(index).trimmed();
            const QString id = QString::number(index);
            QString label = code == QLatin1String("latam") ? QStringLiteral("LatAm") : code.toUpper();
            if (!variant.isEmpty())
                label += QStringLiteral(" (%1)").arg(QString(variant).replace(QLatin1Char('_'), QLatin1Char(' ')));
            layouts.append(QVariantMap {{QStringLiteral("id"), id}, {QStringLiteral("name"), label},
                                        {QStringLiteral("layout"), code}, {QStringLiteral("variant"), variant}});
            if (index == active)
                current = id;
        }
    }
    if (layouts != m_keyboardLayouts || current != m_currentKeyboardLayout)
    {
        m_keyboardLayouts = layouts;
        m_currentKeyboardLayout = current;
        Q_EMIT keyboardLayoutsChanged();
    }
}

void ValenzBridge::selectKeyboardLayout(const QString &id)
{
    QVariantMap selected;
    for (const auto &layout : std::as_const(m_keyboardLayouts))
        if (layout.toMap().value(QStringLiteral("id")).toString() == id)
            selected = layout.toMap();
    if (selected.isEmpty())
        return;

    QJsonValue devices;
    if (!runHyprctlJson(QStringList { QStringLiteral("-j"), QStringLiteral("devices") }, &devices))
        return;
    for (const auto &value : devices.toObject().value(QStringLiteral("keyboards")).toArray())
    {
        const auto keyboard = value.toObject();
        const QString name = keyboard.value(QStringLiteral("name")).toString();
        if (name.isEmpty())
            continue;
        const auto codes = keyboard.value(QStringLiteral("layout")).toString().split(QLatin1Char(','));
        const auto variants = keyboard.value(QStringLiteral("variant")).toString().split(QLatin1Char(','));
        for (int index = 0; index < codes.size(); ++index)
        {
            if (codes.at(index).trimmed() != selected.value(QStringLiteral("layout")).toString()
                || variants.value(index).trimmed() != selected.value(QStringLiteral("variant")).toString())
                continue;
            runHyprctlDispatch(QStringList { QStringLiteral("switchxkblayout"), name, QString::number(index) });
            break;
        }
    }
    refreshKeyboardLayouts();
}

void ValenzBridge::goToPreviousWorkspace()
{
    if (!dispatchWorkspaceFocus(QStringLiteral("-1")))
        return;

    scheduleWorkspaceStateRefresh(50);
}

void ValenzBridge::goToNextWorkspace()
{
    if (!dispatchWorkspaceFocus(QStringLiteral("+1")))
        return;

    scheduleWorkspaceStateRefresh(50);
}

void ValenzBridge::moveWindowToWorkspace(const QString &address, int workspace)
{
    const QString normalizedAddress = address.trimmed();
    if (normalizedAddress.isEmpty() || workspace < 1 || workspace > m_workspaceCount)
        return;

    const QString luaDispatch = QStringLiteral("hl.dsp.window.move({ window = \"address:%1\", workspace = %2 })")
                                    .arg(normalizedAddress)
                                    .arg(workspace);
    const bool dispatched = runHyprctlDispatch(QStringList { QStringLiteral("dispatch"), luaDispatch })
                         || runHyprctlDispatch(QStringList { QStringLiteral("dispatch"),
                                                            QStringLiteral("movetoworkspace"),
                                                            QStringLiteral("%1,address:%2").arg(workspace).arg(normalizedAddress) });
    if (!dispatched)
        return;

    scheduleWorkspaceStateRefresh(50);
}

void ValenzBridge::scheduleWorkspaceStateRefresh(int delayMs)
{
    if (delayMs <= 0)
    {
        refreshWorkspaceState();
        return;
    }

    if (!m_workspaceRefreshTimer)
    {
        m_workspaceRefreshTimer = new QTimer(this);
        m_workspaceRefreshTimer->setSingleShot(true);
        m_workspaceRefreshTimer->setTimerType(Qt::CoarseTimer);
        connect(m_workspaceRefreshTimer, &QTimer::timeout, this, [this]()
        {
            refreshWorkspaceState();
        });
    }

    m_workspaceRefreshTimer->start(delayMs);
}

void ValenzBridge::scheduleFocusedWindowStateRefresh(int delayMs)
{
    if (delayMs <= 0)
    {
        refreshFocusedWindowState();
        return;
    }

    if (!m_focusedWindowRefreshTimer)
    {
        m_focusedWindowRefreshTimer = new QTimer(this);
        m_focusedWindowRefreshTimer->setSingleShot(true);
        m_focusedWindowRefreshTimer->setTimerType(Qt::CoarseTimer);
        connect(m_focusedWindowRefreshTimer, &QTimer::timeout, this, [this]()
        {
            refreshFocusedWindowState();
        });
    }

    m_focusedWindowRefreshTimer->start(delayMs);
}

bool ValenzBridge::refreshWorkspaceState()
{
    QJsonValue activeWorkspace;
    QJsonValue workspaces;

    if (!runHyprctlJson(QStringList { QStringLiteral("-j"), QStringLiteral("activeworkspace") }, &activeWorkspace))
    {
        return false;
    }

    if (!runHyprctlJson(QStringList { QStringLiteral("-j"), QStringLiteral("workspaces") }, &workspaces))
    {
        return false;
    }

    const int currentWorkspace = hyprlandCurrentWorkspace(activeWorkspace);
    const int workspaceCount = hyprlandWorkspaceCount(workspaces);

    if (currentWorkspace < 1 || workspaceCount < 1)
    {
        return false;
    }

    setWorkspaceCount(workspaceCount);
    setCurrentWorkspace(currentWorkspace);
    refreshWindowList();
    return true;
}

bool ValenzBridge::refreshWindowList()
{
    QJsonValue clients;
    if (!runHyprctlJson(QStringList { QStringLiteral("-j"), QStringLiteral("clients") }, &clients))
        return false;

    QJsonValue activeWindow;
    const bool hasActiveWindow = runHyprctlJson(QStringList { QStringLiteral("-j"), QStringLiteral("activewindow") }, &activeWindow);
    const QString activeAddress = hasActiveWindow && activeWindow.isObject()
                                      ? activeWindow.toObject().value(QStringLiteral("address")).toString()
                                      : QString();

    QVariantList windows;
    if (clients.isArray())
    {
        QHash<QString, QJsonObject> clientsByAddress;
        for (const QJsonValue &clientValue : clients.toArray())
        {
            if (!clientValue.isObject())
                continue;

            const QJsonObject client = clientValue.toObject();
            const QString address = client.value(QStringLiteral("address")).toString().trimmed();
            if (address.isEmpty())
                continue;

            clientsByAddress.insert(address, client);
            if (!m_windowOrder.contains(address))
                m_windowOrder.append(address);
        }

        m_windowOrder.removeIf([&clientsByAddress](const QString &address) {
            return !clientsByAddress.contains(address);
        });

        for (const QString &address : std::as_const(m_windowOrder))
        {
            const QJsonObject client = clientsByAddress.value(address);
            const int workspace = client.value(QStringLiteral("workspace")).toObject().value(QStringLiteral("id")).toInt(-1);
            if (workspace != m_currentWorkspace)
                continue;

            QString title = client.value(QStringLiteral("title")).toString().trimmed();
            if (title.isEmpty())
                title = client.value(QStringLiteral("initialTitle")).toString().trimmed();

            QString resolvedIconName = QStringLiteral("application-x-executable");
            QStringList iconCandidates;
            addWindowIconCandidates(&iconCandidates, client.value(QStringLiteral("class")).toString());
            addWindowIconCandidates(&iconCandidates, client.value(QStringLiteral("initialClass")).toString());
            const qint64 pid = client.value(QStringLiteral("pid")).toVariant().toLongLong();
            addWindowIconCandidates(&iconCandidates, processNameFromPid(pid));

            for (const QString &candidate : std::as_const(iconCandidates))
            {
                if (isUsableIconSource(candidate))
                {
                    resolvedIconName = candidate;
                    break;
                }
            }

            if (resolvedIconName == QLatin1String("application-x-executable"))
            {
                for (const QString &candidate : std::as_const(iconCandidates))
                {
                    const QString mappedIcon = lookupIconFromDesktopEntries(candidate);
                    if (mappedIcon.isEmpty())
                        continue;

                    if (isUsableIconSource(mappedIcon))
                    {
                        resolvedIconName = mappedIcon;
                        break;
                    }

                    if (resolvedIconName == QLatin1String("application-x-executable"))
                        resolvedIconName = mappedIcon;
                }
            }

            QVariantMap window;
            window.insert(QStringLiteral("address"), address);
            window.insert(QStringLiteral("title"), title);
            window.insert(QStringLiteral("iconName"), resolvedIconName);
            window.insert(QStringLiteral("focused"), address == activeAddress);
            windows.append(window);
        }
    }

    if (m_windowList != windows)
    {
        m_windowList = windows;
        Q_EMIT windowListChanged();
    }

    return true;
}

void ValenzBridge::focusWindow(const QString &address)
{
    const QString normalizedAddress = address.trimmed();
    if (normalizedAddress.isEmpty())
        return;

    runHyprctlDispatch(QStringList { QStringLiteral("dispatch"),
                                     QStringLiteral("focuswindow"),
                                     QStringLiteral("address:") + normalizedAddress });
}

bool ValenzBridge::refreshFocusedWindowState()
{
    QJsonValue activeWindow;

    if (!runHyprctlJson(QStringList { QStringLiteral("-j"), QStringLiteral("activewindow") }, &activeWindow))
    {
        setFocusedWindowTitle(QString());
        setFocusedWindowIconName(QStringLiteral("application-x-executable"));
        setFocusedWindowFullscreenInternal(kFullscreenModeNone);
        setFocusedWindowFullscreenClient(kFullscreenModeNone);
        refreshWindowList();
        return false;
    }

    if (!activeWindow.isObject())
    {
        setFocusedWindowTitle(QString());
        setFocusedWindowIconName(QStringLiteral("application-x-executable"));
        setFocusedWindowFullscreenInternal(kFullscreenModeNone);
        setFocusedWindowFullscreenClient(kFullscreenModeNone);
        refreshWindowList();
        return false;
    }

    const QJsonObject windowObject = activeWindow.toObject();

    const auto parseFullscreenMode = [](const QJsonValue &value) -> int
    {
        if (value.isBool())
            return value.toBool() ? kFullscreenModeFullscreen : kFullscreenModeNone;

        return qBound(kFullscreenModeNone, value.toInt(), kFullscreenModeMax);
    };

    const int fullscreenInternal = parseFullscreenMode(windowObject.value(QStringLiteral("fullscreen")));
    const int fullscreenClient = parseFullscreenMode(windowObject.value(QStringLiteral("fullscreenClient")));

    QString title = windowObject.value(QStringLiteral("title")).toString().trimmed();
    if (title.isEmpty())
        title = windowObject.value(QStringLiteral("initialTitle")).toString().trimmed();

    QString resolvedIconName = QStringLiteral("application-x-executable");

    QStringList iconCandidates;
    addWindowIconCandidates(&iconCandidates, windowObject.value(QStringLiteral("class")).toString());
    addWindowIconCandidates(&iconCandidates, windowObject.value(QStringLiteral("initialClass")).toString());

    const qint64 pid = windowObject.value(QStringLiteral("pid")).toVariant().toLongLong();
    addWindowIconCandidates(&iconCandidates, processNameFromPid(pid));

    for (const QString &candidate : std::as_const(iconCandidates))
    {
        if (!isUsableIconSource(candidate))
            continue;

        resolvedIconName = candidate;
        break;
    }

    if (resolvedIconName == QLatin1String("application-x-executable"))
    {
        for (const QString &candidate : std::as_const(iconCandidates))
        {
            const QString mappedIcon = lookupIconFromDesktopEntries(candidate);
            if (mappedIcon.isEmpty())
                continue;

            if (isUsableIconSource(mappedIcon))
            {
                resolvedIconName = mappedIcon;
                break;
            }

            if (resolvedIconName == QLatin1String("application-x-executable"))
                resolvedIconName = mappedIcon;
        }
    }

    setFocusedWindowTitle(title);
    setFocusedWindowIconName(resolvedIconName);
    setFocusedWindowFullscreenInternal(fullscreenInternal);
    setFocusedWindowFullscreenClient(fullscreenClient);
    refreshWindowList();
    return true;
}

void ValenzBridge::connectHyprlandEventSocket()
{
    const QString socketPath = hyprlandEventSocketPath();
    if (socketPath.isEmpty())
        return;

    if (!m_hyprlandEventSocket)
    {
        m_hyprlandEventSocket = new QLocalSocket(this);

        connect(m_hyprlandEventSocket, &QLocalSocket::connected, this, &ValenzBridge::refreshKeyboardLayouts);
        connect(m_hyprlandEventSocket, &QLocalSocket::readyRead, this, &ValenzBridge::handleHyprlandEventData);

        connect(m_hyprlandEventSocket, &QLocalSocket::disconnected, this,
                [this]()
        {
            m_hyprlandEventBuffer.clear();
            m_discardOversizedHyprlandEvent = false;
            scheduleHyprlandEventSocketReconnect();
        });

        connect(m_hyprlandEventSocket, &QLocalSocket::errorOccurred, this,
                [this](QLocalSocket::LocalSocketError)
        {
            scheduleHyprlandEventSocketReconnect();
        });
    }

    if (m_hyprlandEventSocket->state() == QLocalSocket::ConnectedState
        || m_hyprlandEventSocket->state() == QLocalSocket::ConnectingState)
    {
        return;
    }

    m_hyprlandEventBuffer.clear();
    m_discardOversizedHyprlandEvent = false;
    m_hyprlandEventSocket->abort();
    m_hyprlandEventSocket->connectToServer(socketPath, QIODevice::ReadOnly);
}

void ValenzBridge::scheduleHyprlandEventSocketReconnect()
{
    QTimer::singleShot(2000, this,
                       [this]()
    {
        connectHyprlandEventSocket();
    });
}

void ValenzBridge::handleHyprlandEventData()
{
    if (!m_hyprlandEventSocket)
        return;

    while (m_hyprlandEventSocket->bytesAvailable() > 0)
    {
        QByteArray chunk = m_hyprlandEventSocket->read(kHyprlandReadChunkBytes);
        if (chunk.isEmpty())
            break;

        if (m_discardOversizedHyprlandEvent)
        {
            const qsizetype newlineIndex = chunk.indexOf('\n');
            if (newlineIndex < 0)
                continue;

            chunk.remove(0, newlineIndex + 1);
            m_discardOversizedHyprlandEvent = false;
        }

        m_hyprlandEventBuffer += chunk;
        qsizetype newlineIndex = m_hyprlandEventBuffer.indexOf('\n');
        while (newlineIndex >= 0)
        {
            if (newlineIndex <= kMaximumHyprlandEventLineBytes)
            {
                const QByteArray lineBytes = m_hyprlandEventBuffer.left(newlineIndex).trimmed();
                if (!lineBytes.isEmpty())
                    handleHyprlandEventLine(QString::fromUtf8(lineBytes));
            }

            m_hyprlandEventBuffer.remove(0, newlineIndex + 1);
            newlineIndex = m_hyprlandEventBuffer.indexOf('\n');
        }

        if (m_hyprlandEventBuffer.size() > kMaximumHyprlandEventLineBytes)
        {
            m_hyprlandEventBuffer.clear();
            m_discardOversizedHyprlandEvent = true;
        }
    }
}

void ValenzBridge::handleHyprlandEventLine(const QString &line)
{
    const int separatorIndex = line.indexOf(QStringLiteral(">>"));
    if (separatorIndex <= 0)
        return;

    const QString eventName = line.left(separatorIndex).trimmed();

    if (eventName == QLatin1String("activelayout") || eventName == QLatin1String("configreloaded"))
        refreshKeyboardLayouts();

    if (isWorkspaceRelatedHyprlandEvent(eventName))
        scheduleWorkspaceStateRefresh(50);

    if (isFocusedWindowRelatedHyprlandEvent(eventName))
        scheduleFocusedWindowStateRefresh(50);
}

