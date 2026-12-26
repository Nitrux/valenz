// SPDX-License-Identifier: BSD-3-Clause
// Copyright 2026 Nitrux Latinoamericana S.C. <hello@nxos.org>

#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QHash>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

class NotificationsController : public QAbstractListModel
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")

    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    Q_PROPERTY(bool dndEnabled READ dndEnabled WRITE setDndEnabled NOTIFY dndEnabledChanged FINAL)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged FINAL)
    Q_PROPERTY(QVariantList groupedNotifications READ groupedNotifications NOTIFY notificationsChanged FINAL)

public:
    enum Role
    {
        IdRole = Qt::UserRole + 1,
        SourceNameRole,
        MessageTextRole,
        TimestampTextRole,
        IconNameRole,
        UrgencyLevelRole,
        ActionTextRole,
        ActionKeyRole,
        ActionsRole,
        ReplyPlaceholderTextRole,
        ReplySubmitButtonTextRole,
        TimeoutRole,
    };

    explicit NotificationsController(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const;
    bool dndEnabled() const;
    bool available() const;
    QVariantList groupedNotifications() const;

    Q_INVOKABLE void clearAllNotifications();
    Q_INVOKABLE void dismiss(int index);
    Q_INVOKABLE QString waydroidAppId(uint id) const;
    Q_INVOKABLE void dismissById(uint id);
    Q_INVOKABLE void dismissGroup(const QString &sourceName);
    Q_INVOKABLE void invokeAction(int index);
    Q_INVOKABLE void invokeActionById(uint id);
    Q_INVOKABLE void invokeActionByIdAndKey(uint id, const QString &actionKey);
    Q_INVOKABLE void replyById(uint id, const QString &text);
    Q_INVOKABLE void refreshTimestamps();

public Q_SLOTS:
    void setDndEnabled(bool enabled);
    void toggleDnd();

    Q_SCRIPTABLE uint Notify(const QString &appName,
                uint replacesId,
                const QString &appIcon,
                const QString &summary,
                const QString &body,
                const QStringList &actions,
                const QVariantMap &hints,
                int timeout);
    Q_SCRIPTABLE void CloseNotification(uint id);
    Q_SCRIPTABLE QStringList GetCapabilities() const;
    Q_SCRIPTABLE QString GetServerInformation(QString &vendor, QString &version, QString &specVersion) const;

Q_SIGNALS:
    void countChanged(int count);
    void dndEnabledChanged(bool enabled);
    void availableChanged(bool available);
    void notificationsChanged();
    void transientNotification(uint id,
                               const QString &sourceName,
                               const QString &messageText,
                               const QString &timestampText,
                               const QString &iconName,
                               int urgencyLevel,
                               const QString &actionText,
                               const QString &actionKey,
                               const QVariantList &actions,
                               const QString &replyPlaceholderText,
                               const QString &replySubmitButtonText,
                               int timeout);

    void notificationClosed(uint id, uint reason);
    void ActionInvoked(uint id, const QString &actionKey);
    void NotificationReplied(uint id, const QString &text);

private:
    struct NotificationAction
    {
        QString key;
        QString text;
    };

    struct NotificationEntry
    {
        uint id = 0;
        QString sourceName;
        QString messageText;
        QDateTime createdAt;
        QString iconName;
        int urgencyLevel = 0;
        QString actionText;
        QString actionKey;
        QVector<NotificationAction> actions;
        QString replyPlaceholderText;
        QString replySubmitButtonText;
        QString waydroidAppId;
        bool resident = false;
        int timeout = 0;
    };

    const NotificationEntry *entryById(uint id) const;
    void removeById(uint id, uint closeReason);
    int indexOfId(uint id) const;
    QString relativeTimestamp(const QDateTime &createdAt) const;
    static QString normalizedGroupKey(const QString &sourceName);
    static int parseUrgency(const QVariantMap &hints);
    static QVector<NotificationAction> parseActions(const QStringList &actions);
    static NotificationAction preferredAction(const QVector<NotificationAction> &actions);
    static QVariantList actionsToVariantList(const QVector<NotificationAction> &actions);
    static QString normalizeIconName(const QString &iconName, const QString &appName, const QVariantMap &hints);
    QVariantMap notificationEntryToMap(const NotificationEntry &entry) const;

    void removeByIndex(int row, uint closeReason);
    void setAvailable(bool available);

    QVector<NotificationEntry> m_entries;
    QHash<uint, NotificationEntry> m_criticalEntries;
    uint m_nextId = 1;
    bool m_dndEnabled = false;
    bool m_available = false;
};
