// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "valenzbridge_notifications.h"

#include <BluezQt/Agent>
#include <BluezQt/Device>
#include <BluezQt/InitManagerJob>
#include <BluezQt/Manager>
#include <BluezQt/PendingCall>
#include <KLocalizedString>
#include <QDBusObjectPath>
#include <QDebug>
#include <QTimer>
#include <QUuid>
#include <utility>

class BluetoothAgent final : public BluezQt::Agent
{
public:
    BluetoothAgent(NotificationsController &notifications, BluezQt::Manager &manager)
        : m_notifications(notifications)
        , m_manager(manager)
    {
        connect(&notifications, &NotificationsController::ActionInvoked, this, [this](uint id, const QString &key) {
            if (m_id && id == m_id)
                respond(key == m_allowKey);
        });
        connect(&notifications, &NotificationsController::notificationClosed, this, [this](uint id, uint) {
            if (m_id && id == m_id)
                respond(false);
        });
        auto *registration = m_manager.registerAgent(this);
        connect(registration, &BluezQt::PendingCall::finished, this, [this](BluezQt::PendingCall *call) {
            if (call->error()) {
                qWarning() << "Bluetooth agent registration failed" << call->errorText();
                return;
            }
            auto *selection = m_manager.requestDefaultAgent(this);
            connect(selection, &BluezQt::PendingCall::finished, this, [](BluezQt::PendingCall *result) {
                if (result->error())
                    qWarning() << "Bluetooth default agent request failed" << result->errorText();
            });
        });
    }

    ~BluetoothAgent() override { cancel(); }

    QDBusObjectPath objectPath() const override
    {
        return QDBusObjectPath(QStringLiteral("/org/nitrux/valenz/bluetooth"));
    }

    void requestConfirmation(BluezQt::DevicePtr device, const QString &code, const BluezQt::Request<> &request) override
    {
        prompt(i18n("Pair with %1? Confirm that both devices show %2.", device->address(), code), request);
    }

    void requestAuthorization(BluezQt::DevicePtr device, const BluezQt::Request<> &request) override
    {
        prompt(i18n("Allow %1 to pair with this computer?", device->address()), request);
    }

    void authorizeService(BluezQt::DevicePtr device, const QString &uuid, const BluezQt::Request<> &request) override
    {
        if (device->isTrusted())
            request.accept();
        else
            prompt(i18n("Allow %1 to use Bluetooth service %2?", device->address(), uuid), request);
    }

    void cancel() override
    {
        if (m_id)
            m_notifications.CloseNotification(std::exchange(m_id, 0u));
    }

    void release() override { cancel(); }

private:
    void prompt(const QString &text, const BluezQt::Request<> &request)
    {
        if (m_id) {
            request.reject();
            return;
        }
        m_request = request;
        m_allowKey = QUuid::createUuid().toString(QUuid::WithoutBraces);
        m_id = m_notifications.Notify(i18n("Bluetooth"), 0, QStringLiteral("bluetooth"), {}, text,
                                      {QStringLiteral("deny"), i18n("Deny"), m_allowKey, i18n("Allow")},
                                      {{QStringLiteral("urgency"), 2}}, 0);
        QTimer::singleShot(55000, this, [this, id = m_id] {
            if (m_id && m_id == id)
                m_notifications.CloseNotification(id);
        });
    }

    void respond(bool allowed)
    {
        m_id = 0;
        if (allowed)
            m_request.accept();
        else
            m_request.reject();
    }

    NotificationsController &m_notifications;
    BluezQt::Manager &m_manager;
    BluezQt::Request<> m_request;
    QString m_allowKey;
    uint m_id = 0;
};
