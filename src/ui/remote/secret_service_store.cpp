// SPDX-License-Identifier: AGPL-3.0-only
//
// Chrono Compare, a program that compares and merges files and folders.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>
//
// This program is free software: you can redistribute it and/or modify it
// under the terms of the GNU Affero General Public License version 3 as
// published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero
// General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License
// along with this program. If not, see <https://www.gnu.org/licenses/>.

#include "remote/secret_service_store.h"

#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QEventLoop>
#include <QTimer>

// --- Version ------------------------------------------------------------
// secret_service_store.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

// As org.freedesktop.Secret has it: the session, parameters, the value, what it is.
struct DesktopSecret
{
    QDBusObjectPath session;
    QByteArray parameters;
    QByteArray value;
    QString type;
};
Q_DECLARE_METATYPE(DesktopSecret)

static QDBusArgument& operator<<(QDBusArgument& argument, const DesktopSecret& secret)
{
    argument.beginStructure();
    argument << secret.session << secret.parameters << secret.value << secret.type;
    argument.endStructure();
    return argument;
}

static const QDBusArgument& operator>>(const QDBusArgument& argument, DesktopSecret& secret)
{
    argument.beginStructure();
    argument >> secret.session >> secret.parameters >> secret.value >> secret.type;
    argument.endStructure();
    return argument;
}

namespace chrono_compare {

namespace {

using Attributes = QMap<QString, QString>;

constexpr int answerTime = 10'000; // milliseconds
constexpr int personTime = 120'000; // the person may have to unlock it
constexpr int pollTime = 200;

const QString secretsService = QStringLiteral("org.freedesktop.secrets");
const QString secretsPath = QStringLiteral("/org/freedesktop/secrets");
const QString serviceInterface = QStringLiteral("org.freedesktop.Secret.Service");
const QString collectionInterface = QStringLiteral("org.freedesktop.Secret.Collection");
const QString itemInterface = QStringLiteral("org.freedesktop.Secret.Item");
const QString promptInterface = QStringLiteral("org.freedesktop.Secret.Prompt");
const QString walletService = QStringLiteral("org.kde.kwalletd6");
const QString walletPath = QStringLiteral("/modules/kwalletd6");
const QString walletInterface = QStringLiteral("org.kde.KWallet");
const QString application = QStringLiteral("chrono-compare");
const QString walletFolder = QStringLiteral("Chrono Compare");

class PromptWatcher : public QObject
{
    Q_OBJECT

public:
    bool isDone = false;
    bool isDismissed = true;

public slots:
    void completed(bool dismissed, const QDBusVariant&)
    {
        isDone = true;
        isDismissed = dismissed;
    }
};

// One use of org.freedesktop.secrets.
class Secrets
{
public:
    Secrets(QDBusConnection bus, places::StopRequested stop)
        : m_bus(std::move(bus))
        , m_stop(std::move(stop))
    {
        const QDBusMessage reply = call(secretsPath, serviceInterface, QStringLiteral("OpenSession"),
                                        {QStringLiteral("plain"), QVariant::fromValue(QDBusVariant(QString()))});
        if (reply.type() == QDBusMessage::ReplyMessage && reply.arguments().size() == 2) {
            m_session = reply.arguments().at(1).value<QDBusObjectPath>();
        }
    }
    Secrets(const Secrets&) = delete;
    Secrets& operator=(const Secrets&) = delete;
    ~Secrets()
    {
        if (isThere()) {
            call(m_session.path(), QStringLiteral("org.freedesktop.Secret.Session"), QStringLiteral("Close"), {});
        }
    }

    bool isThere() const { return !m_session.path().isEmpty(); }

    QDBusMessage call(const QString& path, const QString& interface, const QString& method,
                      const QVariantList& arguments, int time = answerTime)
    {
        QDBusMessage message = QDBusMessage::createMethodCall(secretsService, path, interface, method);
        message.setArguments(arguments);
        return m_bus.call(message, QDBus::Block, time);
    }

    std::optional<QDBusObjectPath> find(const QString& key)
    {
        const QDBusMessage reply = call(secretsPath, serviceInterface, QStringLiteral("SearchItems"),
                                        {QVariant::fromValue(attributesOf(key))});
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().size() != 2) {
            return std::nullopt;
        }
        const auto open = qdbus_cast<QList<QDBusObjectPath>>(reply.arguments().at(0));
        const auto locked = qdbus_cast<QList<QDBusObjectPath>>(reply.arguments().at(1));
        if (!open.isEmpty()) {
            return open.first();
        }
        return !locked.isEmpty() && unlock(locked.first()) ? std::optional(locked.first()) : std::nullopt;
    }

    bool unlock(const QDBusObjectPath& object)
    {
        const QDBusMessage reply = call(secretsPath, serviceInterface, QStringLiteral("Unlock"),
                                        {QVariant::fromValue(QList<QDBusObjectPath>{object})}, personTime);
        return reply.type() == QDBusMessage::ReplyMessage && reply.arguments().size() == 2
            && prompt(reply.arguments().at(1).value<QDBusObjectPath>());
    }

    // Where the desktop asks the person; "/" when it does not.
    bool prompt(const QDBusObjectPath& path)
    {
        if (path.path().size() <= 1) {
            return true;
        }
        PromptWatcher watcher;
        m_bus.connect(secretsService, path.path(), promptInterface, QStringLiteral("Completed"), &watcher,
                      SLOT(completed(bool, QDBusVariant)));
        call(path.path(), promptInterface, QStringLiteral("Prompt"), {QString()});
        QEventLoop loop;
        QTimer timer;
        int waited = 0;
        QObject::connect(&timer, &QTimer::timeout, &loop, [&] {
            waited += pollTime;
            if (watcher.isDone || waited >= personTime || (m_stop && m_stop())) {
                loop.quit();
            }
        });
        timer.start(pollTime);
        loop.exec();
        if (!watcher.isDone) {
            call(path.path(), promptInterface, QStringLiteral("Dismiss"), {});
        }
        return watcher.isDone && !watcher.isDismissed;
    }

    std::optional<QString> secretOf(const QDBusObjectPath& item)
    {
        const QDBusMessage reply = call(item.path(), itemInterface, QStringLiteral("GetSecret"),
                                        {QVariant::fromValue(m_session)});
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
            return std::nullopt;
        }
        return QString::fromUtf8(qdbus_cast<DesktopSecret>(reply.arguments().first()).value);
    }

    bool store(const QString& key, const QString& label, const QString& secret)
    {
        const QDBusMessage alias = call(secretsPath, serviceInterface, QStringLiteral("ReadAlias"),
                                        {QStringLiteral("default")});
        if (alias.type() != QDBusMessage::ReplyMessage || alias.arguments().isEmpty()) {
            return false;
        }
        const auto collection = alias.arguments().first().value<QDBusObjectPath>();
        if (collection.path().size() <= 1 || !unlock(collection)) {
            return false;
        }
        const QVariantMap properties{{QStringLiteral("org.freedesktop.Secret.Item.Label"), label},
                                     {QStringLiteral("org.freedesktop.Secret.Item.Attributes"),
                                      QVariant::fromValue(attributesOf(key))}};
        const DesktopSecret value{m_session, {}, secret.toUtf8(), QStringLiteral("text/plain; charset=utf8")};
        const QDBusMessage reply = call(collection.path(), collectionInterface, QStringLiteral("CreateItem"),
                                        {properties, QVariant::fromValue(value), true}, personTime);
        return reply.type() == QDBusMessage::ReplyMessage && reply.arguments().size() == 2
            && prompt(reply.arguments().at(1).value<QDBusObjectPath>());
    }

    void remove(const QDBusObjectPath& item)
    {
        const QDBusMessage reply
            = call(item.path(), itemInterface, QStringLiteral("Delete"), {}, personTime);
        if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()) {
            prompt(reply.arguments().first().value<QDBusObjectPath>());
        }
    }

private:
    static Attributes attributesOf(const QString& key)
    {
        return {{QStringLiteral("application"), application}, {QStringLiteral("key"), key}};
    }

    QDBusConnection m_bus;
    places::StopRequested m_stop;
    QDBusObjectPath m_session;
};

// One use of KWallet itself.
class Wallet
{
public:
    explicit Wallet(const QDBusConnection& bus) : m_bus(bus)
    {
        const QDBusMessage name = call(QStringLiteral("networkWallet"), {});
        if (name.type() != QDBusMessage::ReplyMessage || name.arguments().isEmpty()) {
            return;
        }
        const QDBusMessage opened = call(
            QStringLiteral("open"), {name.arguments().first(), QVariant::fromValue(qlonglong(0)), application},
            personTime);
        if (opened.type() == QDBusMessage::ReplyMessage && !opened.arguments().isEmpty()) {
            m_handle = opened.arguments().first().toInt();
        }
    }
    Wallet(const Wallet&) = delete;
    Wallet& operator=(const Wallet&) = delete;
    ~Wallet()
    {
        if (isThere()) {
            call(QStringLiteral("close"), {m_handle, false, application});
        }
    }

    bool isThere() const { return m_handle >= 0; }

    QDBusMessage call(const QString& method, const QVariantList& arguments, int time = answerTime)
    {
        QDBusMessage message = QDBusMessage::createMethodCall(walletService, walletPath, walletInterface, method);
        message.setArguments(arguments);
        return m_bus.call(message, QDBus::Block, time);
    }

    QVariant value(const QString& method, const QVariantList& arguments)
    {
        const QDBusMessage reply = call(method, arguments);
        return reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty() ? reply.arguments().first()
                                                                                         : QVariant();
    }

    std::optional<QString> read(const QString& key)
    {
        if (!value(QStringLiteral("hasEntry"), {m_handle, walletFolder, key, application}).toBool()) {
            return std::nullopt;
        }
        return value(QStringLiteral("readPassword"), {m_handle, walletFolder, key, application}).toString();
    }

    bool write(const QString& key, const QString& secret)
    {
        value(QStringLiteral("createFolder"), {m_handle, walletFolder, application});
        const QVariant result
            = value(QStringLiteral("writePassword"), {m_handle, walletFolder, key, secret, application});
        return result.isValid() && result.toInt() == 0;
    }

    void remove(const QString& key)
    {
        value(QStringLiteral("removeEntry"), {m_handle, walletFolder, key, application});
    }

private:
    QDBusConnection m_bus;
    int m_handle = -1;
};

} // namespace

SecretServiceStore::SecretServiceStore(const QDBusConnection& bus) : m_bus(bus)
{
    qDBusRegisterMetaType<DesktopSecret>();
    qDBusRegisterMetaType<Attributes>();
}

std::optional<QString> SecretServiceStore::read(const QString& key, const places::StopRequested& stop)
{
    {
        Secrets secrets(m_bus, stop);
        if (secrets.isThere()) {
            const std::optional<QDBusObjectPath> item = secrets.find(key);
            return item ? secrets.secretOf(*item) : std::nullopt;
        }
    }
    Wallet wallet(m_bus);
    return wallet.isThere() ? wallet.read(key) : std::nullopt;
}

bool SecretServiceStore::write(const QString& key, const QString& label, const QString& secret,
                               const places::StopRequested& stop)
{
    {
        Secrets secrets(m_bus, stop);
        if (secrets.isThere()) {
            return secrets.store(key, label, secret);
        }
    }
    Wallet wallet(m_bus);
    return wallet.isThere() && wallet.write(key, secret);
}

void SecretServiceStore::remove(const QString& key, const places::StopRequested& stop)
{
    {
        Secrets secrets(m_bus, stop);
        if (secrets.isThere()) {
            if (const std::optional<QDBusObjectPath> item = secrets.find(key)) {
                secrets.remove(*item);
            }
            return;
        }
    }
    Wallet wallet(m_bus);
    if (wallet.isThere()) {
        wallet.remove(key);
    }
}

} // namespace chrono_compare

#include "secret_service_store.moc"
