// SPDX-License-Identifier: BSD-3-Clause
#include "inputmethodsclient.h"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QTimer>
#include <KLocalizedString>

namespace {
QDBusMessage request(const QString &method, const QVariantList &arguments = {})
{
    auto message = QDBusMessage::createMethodCall(QStringLiteral("org.maui.Settings.InputMethods"),
        QStringLiteral("/InputMethods"), QStringLiteral("org.maui.Settings.InputMethods1"), method);
    message.setArguments(arguments);
    return message;
}
QVariant decode(const QVariant &value)
{
    if (value.metaType() == QMetaType::fromType<QDBusVariant>())
        return decode(value.value<QDBusVariant>().variant());
    if (value.metaType() == QMetaType::fromType<QDBusArgument>()) {
        const auto argument = value.value<QDBusArgument>();
        if (argument.currentSignature() == QStringLiteral("a{sv}"))
            return decode(qdbus_cast<QVariantMap>(argument));
        if (argument.currentSignature() == QStringLiteral("av"))
            return decode(qdbus_cast<QVariantList>(argument));
    }
    if (value.metaType() == QMetaType::fromType<QVariantMap>()) {
        auto map = value.toMap();
        for (auto it = map.begin(); it != map.end(); ++it) it.value() = decode(it.value());
        return map;
    }
    if (value.metaType() == QMetaType::fromType<QVariantList>()) {
        QVariantList list;
        for (const auto &item : value.toList()) list.append(decode(item));
        return list;
    }
    return value;
}
}

InputMethodsClient::InputMethodsClient(QObject *parent) : QObject(parent)
{
    auto bus = QDBusConnection::sessionBus();
    bus.connect(QStringLiteral("org.maui.Settings.InputMethods"), QStringLiteral("/InputMethods"),
        QStringLiteral("org.maui.Settings.InputMethods1"), QStringLiteral("Changed"), this, SLOT(refresh()));
    auto *watcher = new QDBusServiceWatcher(QStringLiteral("org.maui.Settings.InputMethods"), bus,
        QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, &InputMethodsClient::refresh);
    // Retry activation after a missing or restarted backend without blocking the panel.
    auto *timer = new QTimer(this);
    timer->setInterval(5000);
    connect(timer, &QTimer::timeout, this, &InputMethodsClient::refresh);
    timer->start();
    refresh();
}

void InputMethodsClient::refresh()
{
    if (m_pending) { m_refreshAgain = true; return; }
    m_pending = true;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(request(QStringLiteral("State"))), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        const QDBusPendingReply<QVariantMap> reply = *watcher;
        m_pending = false;
        const auto state = reply.isError() ? QVariantMap() : decode(reply.value()).toMap();
        const bool available = state.value(QStringLiteral("available")).toBool();
        const QString current = state.value(QStringLiteral("current")).toString();
        const QVariantList methods = state.value(QStringLiteral("methods")).toList();
        const QString error = reply.isError() ? reply.error().message() : state.value(QStringLiteral("error")).toString();
        if (m_available != available || m_current != current || m_methods != methods || m_error != error) {
            m_available = available;
            m_current = current;
            if (m_methods != methods) {
                m_methods = methods;
                Q_EMIT methodsChanged();
            }
            m_error = error;
            Q_EMIT changed();
        }
        if (m_refreshAgain) {
            m_refreshAgain = false;
            QTimer::singleShot(0, this, &InputMethodsClient::refresh);
        }
        watcher->deleteLater();
    });
}

void InputMethodsClient::select(const QString &id)
{
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(request(QStringLiteral("Select"), {id})), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        const QDBusPendingReply<bool> reply = *watcher;
        if (reply.isError() || !reply.value()) {
            m_error = reply.isError() ? reply.error().message() : i18n("Input method selection failed");
            Q_EMIT changed();
        } else refresh();
        watcher->deleteLater();
    });
}
