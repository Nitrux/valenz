// SPDX-License-Identifier: BSD-3-Clause
#pragma once
#include <QObject>
#include <QVariantList>

class InputMethodsClient : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QVariantList methods READ methods NOTIFY methodsChanged)
    Q_PROPERTY(QString current READ current NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    explicit InputMethodsClient(QObject *parent = nullptr);
    bool available() const { return m_available; }
    QVariantList methods() const { return m_methods; }
    QString current() const { return m_current; }
    QString error() const { return m_error; }
    Q_INVOKABLE void select(const QString &id);
public Q_SLOTS:
    void refresh();
Q_SIGNALS:
    void changed();
    void methodsChanged();
private:
    bool m_available = false;
    bool m_pending = false;
    bool m_refreshAgain = false;
    QVariantList m_methods;
    QString m_current;
    QString m_error;
};
