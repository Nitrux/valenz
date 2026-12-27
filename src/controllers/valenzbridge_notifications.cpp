// SPDX-License-Identifier: BSD-3-Clause
// Copyright 2026 Nitrux Latinoamericana S.C. <hello@nxos.org>

#include "valenzbridge_notifications.h"
#include "valenzbridge_p.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QFileInfo>
#include <QHash>
#include <QImageReader>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <QtGlobal>

#include <KLocalizedString>

#include <algorithm>

namespace
{
constexpr auto kNotificationService = "org.freedesktop.Notifications";
constexpr auto kNotificationPath = "/org/freedesktop/Notifications";
constexpr auto kFallbackIcon = "notifications";

constexpr uint kCloseReasonExpired = 1;
constexpr uint kCloseReasonDismissedByUser = 2;
constexpr uint kCloseReasonClosedByCall = 3;
constexpr int kMaximumNotifications = 200;
constexpr int kMaximumSourceLength = 256;
constexpr int kMaximumMessageLength = 8192;
constexpr int kMaximumIconLength = 2048;
constexpr int kMaximumActions = 16;
constexpr int kMaximumActionFieldLength = 256;
constexpr int kMaximumReplyLength = 4096;
constexpr qint64 kMaximumLocalIconBytes = 5 * 1024 * 1024;
constexpr int kMaximumIconDimension = 4096;
constexpr qint64 kMaximumIconPixels = 16 * 1024 * 1024;

void emitNotificationsSignal(const QString &member, const QVariantList &arguments)
{
    QDBusMessage message = QDBusMessage::createSignal(QString::fromLatin1(kNotificationPath),
                                                      QString::fromLatin1(kNotificationService),
                                                      member);
    message.setArguments(arguments);
    QDBusConnection::sessionBus().send(message);
}

QString normalizeNotificationText(const QString &text)
{
    QString normalized = text;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    normalized.replace(QStringLiteral("\r"), QStringLiteral("\n"));

    const QStringList lines = normalized.split(QStringLiteral("\n"));
    QStringList paragraphs;
    QStringList paragraphLines;

    for (const QString &line : lines)
    {
        const QString compactLine = line.simplified();
        if (compactLine.isEmpty())
        {
            if (!paragraphLines.isEmpty())
            {
                paragraphs.push_back(paragraphLines.join(QStringLiteral(" ")));
                paragraphLines.clear();
            }
            continue;
        }

        paragraphLines.push_back(compactLine);
    }

    if (!paragraphLines.isEmpty())
        paragraphs.push_back(paragraphLines.join(QStringLiteral(" ")));

    return paragraphs.join(QStringLiteral("\n\n")).trimmed();
}

QString boundedNotificationText(const QString &text, int maximumLength)
{
    return normalizeNotificationText(text.left(maximumLength)).left(maximumLength);
}

bool localNotificationIconIsSafe(const QString &path)
{
    const QFileInfo fileInfo(path);
    if (!fileInfo.isFile() || !fileInfo.isReadable()
        || fileInfo.size() <= 0 || fileInfo.size() > kMaximumLocalIconBytes)
    {
        return false;
    }

    QImageReader reader(fileInfo.absoluteFilePath());
    reader.setDecideFormatFromContent(true);
    if (!reader.canRead())
        return false;

    const QSize size = reader.size();
    return size.isValid()
        && size.width() > 0
        && size.height() > 0
        && size.width() <= kMaximumIconDimension
        && size.height() <= kMaximumIconDimension
        && static_cast<qint64>(size.width()) * size.height() <= kMaximumIconPixels;
}

QString safeNotificationIconSource(const QString &value)
{
    const QString candidate = value.left(kMaximumIconLength).trimmed();
    if (candidate.isEmpty())
        return {};

    QUrl url(candidate);
    if (url.scheme().isEmpty() && QFileInfo(candidate).isAbsolute())
        url = QUrl::fromLocalFile(candidate);

    if (url.isLocalFile()
        && (url.host().isEmpty() || url.host().compare(QStringLiteral("localhost"), Qt::CaseInsensitive) == 0))
    {
        const QString path = url.toLocalFile();
        return localNotificationIconIsSafe(path)
            ? QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath()).toString()
            : QString();
    }

    if (url.scheme().compare(QStringLiteral("qrc"), Qt::CaseInsensitive) == 0
        || candidate.startsWith(QStringLiteral(":/")))
    {
        return candidate;
    }

    if (!url.scheme().isEmpty())
        return {};

    return candidate;
}
}

NotificationsController::NotificationsController(QObject *parent)
    : QAbstractListModel(parent)
{
    QDBusConnection bus = QDBusConnection::sessionBus();

    const bool objectRegistered = bus.registerObject(QString::fromLatin1(kNotificationPath),
                                                     QStringLiteral("org.freedesktop.Notifications"),
                                                     this,
                                                     QDBusConnection::ExportScriptableSlots);

    const bool serviceRegistered = bus.registerService(QString::fromLatin1(kNotificationService));
    setAvailable(objectRegistered && serviceRegistered);

    auto *timestampTimer = new QTimer(this);
    timestampTimer->setTimerType(Qt::CoarseTimer);
    timestampTimer->setInterval(15000);
    connect(timestampTimer, &QTimer::timeout, this, &NotificationsController::refreshTimestamps);
    timestampTimer->start();
}

int NotificationsController::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;

    return m_entries.size();
}

QVariant NotificationsController::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size())
        return QVariant();

    const NotificationEntry &entry = m_entries.at(index.row());
    switch (role)
    {
    case IdRole:
        return entry.id;
    case SourceNameRole:
        return entry.sourceName;
    case MessageTextRole:
        return entry.messageText;
    case TimestampTextRole:
        return relativeTimestamp(entry.createdAt);
    case IconNameRole:
        return entry.iconName;
    case UrgencyLevelRole:
        return entry.urgencyLevel;
    case ActionTextRole:
        return entry.actionText;
    case ActionKeyRole:
        return entry.actionKey;
    case ActionsRole:
        return actionsToVariantList(entry.actions);
    case ReplyPlaceholderTextRole:
        return entry.replyPlaceholderText;
    case ReplySubmitButtonTextRole:
        return entry.replySubmitButtonText;
    case TimeoutRole:
        return entry.timeout;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> NotificationsController::roleNames() const
{
    return {
        {IdRole, "notificationId"},
        {SourceNameRole, "sourceName"},
        {MessageTextRole, "messageText"},
        {TimestampTextRole, "timestampText"},
        {IconNameRole, "iconName"},
        {UrgencyLevelRole, "urgencyLevel"},
        {ActionTextRole, "actionText"},
        {ActionKeyRole, "actionKey"},
        {ActionsRole, "actions"},
        {ReplyPlaceholderTextRole, "replyPlaceholderText"},
        {ReplySubmitButtonTextRole, "replySubmitButtonText"},
        {TimeoutRole, "timeout"}
    };
}

int NotificationsController::count() const
{
    return m_entries.size();
}

bool NotificationsController::dndEnabled() const
{
    return m_dndEnabled;
}

bool NotificationsController::available() const
{
    return m_available;
}

QVariantList NotificationsController::groupedNotifications() const
{
    struct GroupData
    {
        QString key;
        QString sourceName;
        QVector<NotificationEntry> entries;
    };

    QVector<GroupData> groups;
    groups.reserve(m_entries.size());
    QHash<QString, int> groupIndexes;

    for (const NotificationEntry &entry : m_entries)
    {
        const QString key = normalizedGroupKey(entry.sourceName);
        const int groupIndex = groupIndexes.value(key, -1);

        if (groupIndex < 0)
        {
            GroupData group;
            group.key = key;
            group.sourceName = entry.sourceName;
            group.entries.push_back(entry);
            groups.push_back(group);
            groupIndexes.insert(key, groups.size() - 1);
            continue;
        }

        groups[groupIndex].entries.push_back(entry);
    }

    QVariantList result;
    result.reserve(groups.size());

    for (const GroupData &group : std::as_const(groups))
    {
        QVariantMap groupMap;
        groupMap.insert(QStringLiteral("key"), group.key);
        groupMap.insert(QStringLiteral("sourceName"), group.sourceName);
        groupMap.insert(QStringLiteral("count"), static_cast<int>(group.entries.size()));

        if (!group.entries.isEmpty())
        {
            const NotificationEntry &latest = group.entries.first();
            groupMap.insert(QStringLiteral("latestId"), static_cast<int>(latest.id));
            groupMap.insert(QStringLiteral("latestMessageText"), latest.messageText);
            groupMap.insert(QStringLiteral("latestTimestampText"), relativeTimestamp(latest.createdAt));
            groupMap.insert(QStringLiteral("latestIconName"), latest.iconName);
            groupMap.insert(QStringLiteral("latestUrgencyLevel"), latest.urgencyLevel);
            groupMap.insert(QStringLiteral("latestActionText"), latest.actionText);
            groupMap.insert(QStringLiteral("latestActionKey"), latest.actionKey);
            groupMap.insert(QStringLiteral("latestActions"), actionsToVariantList(latest.actions));
            groupMap.insert(QStringLiteral("latestReplyPlaceholderText"), latest.replyPlaceholderText);
            groupMap.insert(QStringLiteral("latestReplySubmitButtonText"), latest.replySubmitButtonText);
        }
        else
        {
            groupMap.insert(QStringLiteral("latestId"), 0);
            groupMap.insert(QStringLiteral("latestMessageText"), QString());
            groupMap.insert(QStringLiteral("latestTimestampText"), i18n("Now"));
            groupMap.insert(QStringLiteral("latestIconName"), QString::fromLatin1(kFallbackIcon));
            groupMap.insert(QStringLiteral("latestUrgencyLevel"), 0);
            groupMap.insert(QStringLiteral("latestActionText"), QString());
            groupMap.insert(QStringLiteral("latestActionKey"), QString());
            groupMap.insert(QStringLiteral("latestActions"), QVariantList());
            groupMap.insert(QStringLiteral("latestReplyPlaceholderText"), QString());
            groupMap.insert(QStringLiteral("latestReplySubmitButtonText"), QString());
        }

        QVariantList notifications;
        notifications.reserve(group.entries.size());
        for (const NotificationEntry &entry : group.entries)
            notifications.push_back(notificationEntryToMap(entry));
        groupMap.insert(QStringLiteral("notifications"), notifications);

        result.push_back(groupMap);
    }

    return result;
}

void NotificationsController::clearAllNotifications()
{
    if (m_entries.isEmpty())
        return;

    QVector<uint> ids;
    ids.reserve(m_entries.size());
    for (const NotificationEntry &entry : m_entries)
        ids.push_back(entry.id);

    beginResetModel();
    m_entries.clear();
    endResetModel();
    Q_EMIT countChanged(0);
    Q_EMIT notificationsChanged();

    for (uint id : ids)
    {
        Q_EMIT notificationClosed(id, kCloseReasonClosedByCall);
        emitNotificationsSignal(QStringLiteral("NotificationClosed"),
                                {QVariant::fromValue(id), QVariant::fromValue(kCloseReasonClosedByCall)});
    }
}

void NotificationsController::dismiss(int index)
{
    if (index < 0 || index >= m_entries.size())
        return;

    removeByIndex(index, kCloseReasonDismissedByUser);
}

QString NotificationsController::waydroidAppId(uint id) const
{
    const auto *entry = entryById(id);
    return entry ? entry->waydroidAppId : QString();
}

void NotificationsController::dismissById(uint id)
{
    removeById(id, kCloseReasonDismissedByUser);
}

void NotificationsController::dismissGroup(const QString &sourceName)
{
    const QString groupKey = normalizedGroupKey(sourceName);
    bool removedAny = false;

    for (int row = m_entries.size() - 1; row >= 0; --row)
    {
        if (normalizedGroupKey(m_entries.at(row).sourceName) != groupKey)
            continue;

        removeByIndex(row, kCloseReasonDismissedByUser);
        removedAny = true;
    }

    if (removedAny)
        Q_EMIT notificationsChanged();
}

void NotificationsController::invokeAction(int index)
{
    if (index < 0 || index >= m_entries.size())
        return;

    const NotificationEntry &entry = m_entries.at(index);
    if (entry.actionKey.isEmpty())
        return;

    Q_EMIT ActionInvoked(entry.id, entry.actionKey);
    emitNotificationsSignal(QStringLiteral("ActionInvoked"),
                            {QVariant::fromValue(entry.id), QVariant::fromValue(entry.actionKey)});

    removeByIndex(index, kCloseReasonDismissedByUser);
}

void NotificationsController::invokeActionById(uint id)
{
    const NotificationEntry *entry = entryById(id);
    if (entry && !entry->actionKey.isEmpty())
        invokeActionByIdAndKey(id, entry->actionKey);
}

void NotificationsController::invokeActionByIdAndKey(uint id, const QString &actionKey)
{
    const NotificationEntry *notification = entryById(id);
    if (!notification)
        return;

    const QString requestedKey = actionKey.trimmed();
    const NotificationEntry &entry = *notification;
    const auto action = std::find_if(entry.actions.cbegin(), entry.actions.cend(),
                                     [&requestedKey](const NotificationAction &candidate) {
                                         return candidate.key == requestedKey;
                                     });
    if (action == entry.actions.cend())
        return;

    const bool resident = entry.resident;
    Q_EMIT ActionInvoked(entry.id, requestedKey);
    emitNotificationsSignal(QStringLiteral("ActionInvoked"),
                            {QVariant::fromValue(entry.id), QVariant::fromValue(requestedKey)});

    if (!resident)
        removeById(id, kCloseReasonDismissedByUser);
}

void NotificationsController::replyById(uint id, const QString &text)
{
    const NotificationEntry *notification = entryById(id);
    if (!notification)
        return;

    const QString replyText = text.trimmed().left(kMaximumReplyLength);
    if (replyText.isEmpty())
        return;

    const NotificationEntry &entry = *notification;
    const bool hasReplyAction = std::any_of(entry.actions.cbegin(), entry.actions.cend(),
                                            [](const NotificationAction &action) {
                                                return action.key == QLatin1String("inline-reply");
                                            });
    if (!hasReplyAction)
        return;

    Q_EMIT NotificationReplied(entry.id, replyText);
    emitNotificationsSignal(QStringLiteral("NotificationReplied"),
                            {QVariant::fromValue(entry.id), QVariant::fromValue(replyText)});

    removeById(id, kCloseReasonDismissedByUser);
}

void NotificationsController::refreshTimestamps()
{
    if (m_entries.isEmpty())
        return;

    Q_EMIT dataChanged(this->index(0, 0), this->index(m_entries.size() - 1, 0), {TimestampTextRole});
    Q_EMIT notificationsChanged();
}

void NotificationsController::setDndEnabled(bool enabled)
{
    if (m_dndEnabled == enabled)
    {
        return;
    }
    m_dndEnabled = enabled;
    Q_EMIT dndEnabledChanged(m_dndEnabled);
}

void NotificationsController::toggleDnd()
{
    setDndEnabled(!m_dndEnabled);
}

uint NotificationsController::Notify(const QString &appName,
                                     uint replacesId,
                                     const QString &appIcon,
                                     const QString &summary,
                                     const QString &body,
                                     const QStringList &actions,
                                     const QVariantMap &hints,
                                     int timeout)
{
    const int replaceRow = replacesId > 0 ? indexOfId(replacesId) : -1;

    NotificationEntry entry;
    entry.id = replaceRow >= 0 || m_criticalEntries.contains(replacesId) ? replacesId : m_nextId++;
    entry.sourceName = boundedNotificationText(appName, kMaximumSourceLength);
    if (entry.sourceName.isEmpty())
        entry.sourceName = QStringLiteral("System");
    entry.messageText = boundedNotificationText(body, kMaximumMessageLength);
    if (entry.messageText.isEmpty())
        entry.messageText = boundedNotificationText(summary, kMaximumMessageLength);
    entry.createdAt = QDateTime::currentDateTime();
    entry.iconName = normalizeIconName(appIcon, appName, hints);
    entry.urgencyLevel = parseUrgency(hints);
    entry.actions = parseActions(actions);
    const QString desktopEntry = hints.value(QStringLiteral("desktop-entry")).toString();
    static const QRegularExpression waydroidEntry(QStringLiteral(R"(^waydroid\.[A-Za-z0-9_.]+$)"));
    if (waydroidEntry.match(desktopEntry).hasMatch())
    {
        entry.waydroidAppId = desktopEntry;
        // Waydroid also forwards Android reply actions with opaque IDs and localized labels.
        entry.actions.removeIf([](const NotificationAction &action) {
            static const QRegularExpression replyLabel(
                QStringLiteral(R"(^(?:Reply|Respond|Responder|Antworten|Répondre|Rispondi|回复)(?:…|\.\.\.)?$)"),
                QRegularExpression::CaseInsensitiveOption);
            return action.key == QLatin1String("inline-reply")
                || action.key == QLatin1String("reply")
                || (action.key != QLatin1String("default") && replyLabel.match(action.text.trimmed()).hasMatch());
        });
        entry.resident = hints.value(QStringLiteral("resident")).toBool();
        const QString title = boundedNotificationText(summary, kMaximumSourceLength);
        if (!title.isEmpty() && title != entry.sourceName && title != entry.messageText)
            entry.messageText = (title + QStringLiteral("\n") + entry.messageText).left(kMaximumMessageLength);

        // Waydroid sends an empty label for the action that opens the app.
        if (entry.actions.isEmpty() && actions.value(0) == QLatin1String("default"))
            entry.actions.push_back({QStringLiteral("default"), entry.sourceName});

        // Apps installed after Valenz started are absent from the desktop icon cache.
        const QString path = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, desktopEntry + QStringLiteral(".desktop"));
        if (!path.isEmpty() && appIcon.isEmpty())
        {
            const QSettings desktop(path, QSettings::IniFormat);
            const QString icon = safeNotificationIconSource(desktop.value(QStringLiteral("Desktop Entry/Icon")).toString());
            if (!icon.isEmpty() && (icon.startsWith(QStringLiteral("file:")) || isUsableIconSource(icon)))
                entry.iconName = icon;
        }
    }
    const QString groupSwitchPrefix = QStringLiteral("Switched group to ");
    if (appName == QLatin1String("Input Method") && summary == QLatin1String("Switch group")
        && body.startsWith(groupSwitchPrefix))
    {
        entry.sourceName = i18n("Input Method");
        entry.messageText = boundedNotificationText(i18n("Switched group to %1", body.mid(groupSwitchPrefix.size())), kMaximumMessageLength);
        for (auto &action : entry.actions)
            if (action.key == QLatin1String("dont-show") && action.text == QLatin1String("Do not show again"))
                action.text = i18n("Do not show again");
    }
    const NotificationAction primaryAction = preferredAction(entry.actions);
    entry.actionText = primaryAction.text;
    entry.actionKey = primaryAction.key;
    entry.replyPlaceholderText = boundedNotificationText(hints.value(QStringLiteral("x-kde-reply-placeholder-text")).toString(), kMaximumActionFieldLength);
    entry.replySubmitButtonText = boundedNotificationText(hints.value(QStringLiteral("x-kde-reply-submit-button-text")).toString(), kMaximumActionFieldLength);
    entry.timeout = qBound(-1, timeout, 60 * 60 * 1000);
    const bool critical = entry.urgencyLevel >= 2;
    const bool suppressTransient = m_dndEnabled && !critical;

    if (critical)
    {
        entry.timeout = 0;
        if (replaceRow >= 0)
        {
            beginRemoveRows(QModelIndex(), replaceRow, replaceRow);
            m_entries.removeAt(replaceRow);
            endRemoveRows();
            Q_EMIT countChanged(m_entries.size());
            Q_EMIT notificationsChanged();
        }
        m_criticalEntries.insert(entry.id, entry);
        Q_EMIT transientNotification(entry.id, entry.sourceName, entry.messageText, relativeTimestamp(entry.createdAt), entry.iconName, entry.urgencyLevel, entry.actionText, entry.actionKey, actionsToVariantList(entry.actions), entry.replyPlaceholderText, entry.replySubmitButtonText, entry.timeout);
        return entry.id;
    }

    const bool replacedCritical = m_criticalEntries.remove(entry.id) > 0;

    if (replaceRow >= 0)
    {
        m_entries[replaceRow] = entry;
        Q_EMIT dataChanged(index(replaceRow, 0), index(replaceRow, 0));
        Q_EMIT notificationsChanged();
        if (!suppressTransient)
            Q_EMIT transientNotification(entry.id, entry.sourceName, entry.messageText, relativeTimestamp(entry.createdAt), entry.iconName, entry.urgencyLevel, entry.actionText, entry.actionKey, actionsToVariantList(entry.actions), entry.replyPlaceholderText, entry.replySubmitButtonText, entry.timeout);
        return entry.id;
    }

    if (m_entries.size() >= kMaximumNotifications)
        removeByIndex(m_entries.size() - 1, kCloseReasonExpired);

    const int insertRow = 0;
    beginInsertRows(QModelIndex(), insertRow, insertRow);
    m_entries.prepend(entry);
    endInsertRows();
    Q_EMIT countChanged(m_entries.size());
    Q_EMIT notificationsChanged();
    if (!suppressTransient || replacedCritical)
        Q_EMIT transientNotification(entry.id, entry.sourceName, entry.messageText, relativeTimestamp(entry.createdAt), entry.iconName, entry.urgencyLevel, entry.actionText, entry.actionKey, actionsToVariantList(entry.actions), entry.replyPlaceholderText, entry.replySubmitButtonText, entry.timeout);
    return entry.id;
}

void NotificationsController::CloseNotification(uint id)
{
    removeById(id, kCloseReasonClosedByCall);
}

QStringList NotificationsController::GetCapabilities() const
{
    return {
        QStringLiteral("body"),
        QStringLiteral("actions"),
        QStringLiteral("inline-reply"),
        QStringLiteral("persistence"),
        QStringLiteral("icon-static")
    };
}

QString NotificationsController::GetServerInformation(QString &vendor, QString &version, QString &specVersion) const
{
    vendor = QStringLiteral("Nitrux");
    version = QStringLiteral("0.1");
    specVersion = QStringLiteral("1.2");
    return QStringLiteral("Valenz");
}

const NotificationsController::NotificationEntry *NotificationsController::entryById(uint id) const
{
    const auto critical = m_criticalEntries.constFind(id);
    if (critical != m_criticalEntries.cend())
        return &critical.value();

    const int row = indexOfId(id);
    return row >= 0 ? &m_entries.at(row) : nullptr;
}

void NotificationsController::removeById(uint id, uint closeReason)
{
    if (m_criticalEntries.remove(id) > 0)
    {
        Q_EMIT notificationClosed(id, closeReason);
        emitNotificationsSignal(QStringLiteral("NotificationClosed"),
                                {QVariant::fromValue(id), QVariant::fromValue(closeReason)});
        return;
    }

    removeByIndex(indexOfId(id), closeReason);
}

int NotificationsController::indexOfId(uint id) const
{
    for (int i = 0; i < m_entries.size(); ++i)
    {
        if (m_entries.at(i).id == id)
            return i;
    }

    return -1;
}

QString NotificationsController::relativeTimestamp(const QDateTime &createdAt) const
{
    if (!createdAt.isValid())
        return i18n("Now");

    const qint64 seconds = createdAt.secsTo(QDateTime::currentDateTime());
    if (seconds < 60)
        return i18n("Now");

    const qint64 minutes = seconds / 60;
    if (minutes < 60)
        return i18n("%1 min ago", minutes);

    const qint64 hours = minutes / 60;
    if (hours < 24)
        return i18n("%1 h ago", hours);

    const qint64 days = hours / 24;
    return i18n("%1 d ago", days);
}

QString NotificationsController::normalizedGroupKey(const QString &sourceName)
{
    QString normalized = sourceName.simplified().trimmed().toLower();
    if (normalized.isEmpty())
        normalized = QStringLiteral("notification");

    return normalized;
}

int NotificationsController::parseUrgency(const QVariantMap &hints)
{
    const QVariant urgency = hints.value(QStringLiteral("urgency"));
    bool ok = false;
    int parsed = urgency.toInt(&ok);
    if (!ok)
        return 0;

    return qBound(0, parsed, 2);
}

QVector<NotificationsController::NotificationAction> NotificationsController::parseActions(const QStringList &actions)
{
    QVector<NotificationAction> result;
    result.reserve(qMin(kMaximumActions, actions.size() / 2));

    for (int index = 0; index + 1 < actions.size() && result.size() < kMaximumActions; index += 2)
    {
        NotificationAction action;
        action.key = boundedNotificationText(actions.at(index), kMaximumActionFieldLength);
        action.text = boundedNotificationText(actions.at(index + 1), kMaximumActionFieldLength);
        if (!action.key.isEmpty() && !action.text.isEmpty())
            result.push_back(action);
    }

    return result;
}

NotificationsController::NotificationAction NotificationsController::preferredAction(const QVector<NotificationAction> &actions)
{
    for (const NotificationAction &action : actions)
    {
        if (action.key != QLatin1String("default"))
            return action;
    }

    return actions.isEmpty() ? NotificationAction() : actions.first();
}

QVariantList NotificationsController::actionsToVariantList(const QVector<NotificationAction> &actions)
{
    QVariantList result;
    result.reserve(actions.size());

    for (const NotificationAction &action : actions)
    {
        QVariantMap actionMap;
        actionMap.insert(QStringLiteral("key"), action.key);
        actionMap.insert(QStringLiteral("text"), action.text);
        result.push_back(actionMap);
    }

    return result;
}

QString NotificationsController::normalizeIconName(const QString &iconName, const QString &appName, const QVariantMap &hints)
{
    const QString hintedIcon = safeNotificationIconSource(hints.value(QStringLiteral("image-path")).toString());
    if (!hintedIcon.isEmpty())
        return hintedIcon;

    const QString hintedIconAlt = safeNotificationIconSource(hints.value(QStringLiteral("image_path")).toString());
    if (!hintedIconAlt.isEmpty())
        return hintedIconAlt;

    QStringList iconCandidates;
    addWindowIconCandidates(&iconCandidates, iconName.left(kMaximumIconLength));
    addWindowIconCandidates(&iconCandidates, appName.left(kMaximumSourceLength));
    addWindowIconCandidates(&iconCandidates, hints.value(QStringLiteral("desktop-entry")).toString().left(kMaximumSourceLength));
    addWindowIconCandidates(&iconCandidates, hints.value(QStringLiteral("desktop_entry")).toString().left(kMaximumSourceLength));

    for (const QString &candidate : std::as_const(iconCandidates))
    {
        if (isUsableIconSource(candidate))
            return candidate.trimmed();
    }

    for (const QString &candidate : std::as_const(iconCandidates))
    {
        const QString mappedIcon = safeNotificationIconSource(lookupIconFromDesktopEntries(candidate));
        if (mappedIcon.isEmpty())
            continue;

        if (isUsableIconSource(mappedIcon)
            || mappedIcon.startsWith(QStringLiteral("file:"))
            || mappedIcon.startsWith(QStringLiteral("qrc:"))
            || mappedIcon.startsWith(QStringLiteral(":")))
        {
            return mappedIcon;
        }
    }

    const QString explicitIcon = safeNotificationIconSource(iconName);
    if (!explicitIcon.isEmpty())
        return explicitIcon;

    return QString::fromLatin1(kFallbackIcon);
}

QVariantMap NotificationsController::notificationEntryToMap(const NotificationEntry &entry) const
{
    QVariantMap map;
    map.insert(QStringLiteral("notificationId"), entry.id);
    map.insert(QStringLiteral("sourceName"), entry.sourceName);
    map.insert(QStringLiteral("messageText"), entry.messageText);
    map.insert(QStringLiteral("timestampText"), relativeTimestamp(entry.createdAt));
    map.insert(QStringLiteral("iconName"), entry.iconName);
    map.insert(QStringLiteral("urgencyLevel"), entry.urgencyLevel);
    map.insert(QStringLiteral("actionText"), entry.actionText);
    map.insert(QStringLiteral("actionKey"), entry.actionKey);
    map.insert(QStringLiteral("actions"), actionsToVariantList(entry.actions));
    map.insert(QStringLiteral("replyPlaceholderText"), entry.replyPlaceholderText);
    map.insert(QStringLiteral("replySubmitButtonText"), entry.replySubmitButtonText);
    map.insert(QStringLiteral("timeout"), entry.timeout);
    return map;
}

void NotificationsController::removeByIndex(int row, uint closeReason)
{
    if (row < 0 || row >= m_entries.size())
        return;

    const uint id = m_entries.at(row).id;

    beginRemoveRows(QModelIndex(), row, row);
    m_entries.removeAt(row);
    endRemoveRows();

    Q_EMIT countChanged(m_entries.size());
    Q_EMIT notificationsChanged();
    Q_EMIT notificationClosed(id, closeReason);
    emitNotificationsSignal(QStringLiteral("NotificationClosed"),
                            {QVariant::fromValue(id), QVariant::fromValue(closeReason)});
}

void NotificationsController::setAvailable(bool available)
{
    if (m_available == available)
        return;

    m_available = available;
    Q_EMIT availableChanged(m_available);
}
