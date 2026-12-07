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

#include "update/updater.h"

#include "version.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QUrl>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QtConcurrentRun>
#include <QFutureWatcher>

#include <algorithm>
#include <utility>

// --- Version ------------------------------------------------------------
// updater.cpp 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release: the update function; the install kind and PackageKit are asked without waiting

namespace chrono_compare {

namespace {

const QString lastAnsweredKey = QStringLiteral("updates/last-answered");
const QString skippedKey = QStringLiteral("updates/skipped");
constexpr qint64 largestAnswerBytes = 4 * 1024 * 1024;
constexpr int hourMilliseconds = 60 * 60 * 1000;
constexpr int firstCheckMilliseconds = 10 * 1000;
constexpr int waitMilliseconds = 30 * 1000;
constexpr int rpmQueryMilliseconds = 5000;
constexpr uint packageKitSuccess = 1;

const QString packageKit = QStringLiteral("org.freedesktop.PackageKit");
const QString programFolder = QStringLiteral("/opt/chrono-compare");
const QString programFile = programFolder + QStringLiteral("/chrono-compare");

// After the update: wait until this program has ended (at most two minutes), then start the new version; a second
// copy started earlier would only bring this one to the front.
const QString restartScript = QStringLiteral(
    "i=0; while kill -0 \"$1\" 2>/dev/null; do i=$((i+1)); [ \"$i\" -gt 600 ] && exit 0; sleep 0.2; done; exec \"$2\"");

QNetworkRequest githubRequest(const QUrl& address)
{
    QNetworkRequest request(address);
    // Nothing about the person: the program's name and version only.
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Chrono-Compare/%1").arg(programVersion()));
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setTransferTimeout(waitMilliseconds);
    return request;
}

CheckFrequency frequencyIn(const QSettings& settings)
{
    const int kept = settings.value(update_settings::frequency, static_cast<int>(update_settings::defaultFrequency)).toInt();
    return static_cast<CheckFrequency>(std::clamp(kept, static_cast<int>(CheckFrequency::Daily),
                                                  static_cast<int>(CheckFrequency::Never)));
}

} // namespace

Updater::Updater(QSettings& settings, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
{
    // How this copy was installed is looked up off the thread that draws the window (rpm may take a while); a check
    // asked for meanwhile waits for the answer.
    m_detecting = true;
    auto* detecting = new QFutureWatcher<InstallKind>(this);
    connect(detecting, &QFutureWatcher<InstallKind>::finished, this, [this, detecting] {
        const InstallKind found = detecting->result();
        detecting->deleteLater();
        m_detecting = false;
        if (!m_kindSetByTests) {
            m_kind = found;
        }
        if (m_checkWaiting) {
            m_checkWaiting = false;
            check(std::exchange(m_waitingByHand, false));
        }
    });
    detecting->setFuture(QtConcurrent::run(&Updater::detectInstallKind));
    m_hourly.setInterval(hourMilliseconds);
    connect(&m_hourly, &QTimer::timeout, this, [this] { check(false); });
    if (QCoreApplication::instance() != nullptr) {
        connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, &Updater::afterQuit);
    }
}

Updater::~Updater()
{
    if (m_reply) {
        m_reply->abort();
    }
}

QString Updater::newVersion() const
{
    return m_offer ? versionText(m_offer->release.version) : QString();
}

QString Updater::releasePage() const
{
    const QString page = m_offer ? m_offer->release.page : QString();
    return page.startsWith(releasePagesStart) ? page : QString();
}

QString Updater::downloadFolder() const
{
    return m_downloadedPath.isEmpty() ? QString() : QDir::toNativeSeparators(QFileInfo(m_downloadedPath).absolutePath());
}

void Updater::startAutomaticChecks()
{
    QTimer::singleShot(firstCheckMilliseconds, this, [this] { check(false); });
    m_hourly.start();
}

void Updater::checkNow()
{
    check(true);
}

Updater::Text Updater::availableText() const
{
    return [this] { return tr("Chrono Compare %1 is available. You have version %2.").arg(newVersion(), programVersion()); };
}

Updater::Text Updater::downloadedText() const
{
    return [this] {
        return tr("The update to Chrono Compare %1 was downloaded and checked: it is complete and unchanged.")
            .arg(newVersion());
    };
}

void Updater::setState(State state, const Text& message, const Text& problem)
{
    m_state = state;
    m_message = message;
    m_problem = problem;
    emit stateChanged();
}

void Updater::check(bool byHand)
{
    if (m_detecting) {
        m_checkWaiting = true;
        m_waitingByHand = m_waitingByHand || byHand;
        return;
    }
    if (m_state == State::Checking) {
        // An automatic check is under way: asked for by hand, its answer is shown as a check by hand.
        if (byHand && !m_checkByHand) {
            m_checkByHand = true;
            setState(State::Checking, [] { return tr("Looking for a newer version…"); });
        }
        return;
    }
    if (m_state == State::Available || m_state == State::Downloading || m_state == State::Downloaded
        || m_state == State::Installing || m_state == State::Installed) {
        // An update found earlier waits: asked for by hand, it comes forward again.
        if (byHand) {
            emit offered(true);
        }
        return;
    }
    if (m_kind == InstallKind::None) {
        // never updated this way, and it says so when asked.
        if (byHand) {
            setState(State::NotInstalled, [] {
                return tr("This copy of Chrono Compare was not installed from a package, so it cannot update itself. "
                          "It is version %1.")
                    .arg(programVersion());
            });
        }
        return;
    }
    if (!byHand
        && !isCheckDue(frequencyIn(m_settings), m_settings.value(lastAnsweredKey).toDateTime(),
                       QDateTime::currentDateTimeUtc())) {
        return;
    }
    m_checkByHand = byHand;
    setState(State::Checking, byHand ? Text([] { return tr("Looking for a newer version…"); }) : Text());
    QNetworkReply* answer = m_network.get(githubRequest(releasesQuestion));
    m_reply = answer;
    connect(answer, &QNetworkReply::finished, this, [this, answer] {
        answer->deleteLater();
        const bool asked = m_checkByHand;
        const QByteArray body = answer->read(largestAnswerBytes + 1);
        const int status = answer->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        // Not GitHub's list of releases (a network's sign-in page, for one) counts as not reached.
        const bool list = QJsonDocument::fromJson(body).isArray();
        if (answer->error() != QNetworkReply::NoError || body.size() > largestAnswerBytes || !list) {
            // An automatic check says nothing and is tried again later.
            const Text why = [status] {
                return status >= 400 ? tr("GitHub did not answer the question (error %1). Try again later.").arg(status)
                       : status > 0  ? tr("GitHub could not be reached: the answer was not GitHub's. Try again later.")
                                     : tr("GitHub could not be reached. Is this computer connected to the internet?");
            };
            setState(asked ? State::Unreachable : State::Idle, asked ? why : Text());
            return;
        }
        answered(body, asked);
    });
}

void Updater::answered(const QByteArray& body, bool byHand)
{
    m_settings.setValue(lastAnsweredKey, QDateTime::currentDateTimeUtc());
    const Version running = parseVersion(programVersion()).value_or(Version{0, 0, 0});
    const Version skipped = parseVersion(m_settings.value(skippedKey).toString()).value_or(Version{});
    // A skipped version is only kept from the automatic check.
    m_offer = newestUpdate(parseReleases(body), m_kind, running, byHand ? Version{} : skipped);
    if (m_offer) {
        setState(State::Available, availableText());
        emit offered(byHand);
    } else {
        setState(byHand ? State::Current : State::Idle,
                 byHand ? Text([] { return tr("You have the newest version, %1.").arg(programVersion()); }) : Text());
    }
}

void Updater::answerForTests(const QByteArray& releasesJson, bool byHand)
{
    answered(releasesJson, byHand);
}

void Updater::skipThisVersion()
{
    if (m_offer) {
        m_settings.setValue(skippedKey, newVersion());
    }
    putAside();
}

void Updater::putAside()
{
    if (m_state == State::Installing || m_state == State::Installed) {
        return;
    }
    stopDownload();
    m_offer.reset();
    setState(State::Idle, {});
}

void Updater::download()
{
    if (!m_offer || (m_state != State::Available && m_state != State::Downloaded)) {
        return;
    }
    QString folder = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (folder.isEmpty()) {
        folder = QDir::homePath();
    }
    QDir().mkpath(folder);
    m_downloadedPath = QDir(folder).filePath(m_offer->file.name);
    m_partFile.setFileName(m_downloadedPath + QStringLiteral(".part"));
    if (!m_partFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        const QString shown = QDir::toNativeSeparators(folder);
        setState(State::Available, m_message,
                 [shown] { return tr("The update could not be saved in %1. Choose Download to try again.").arg(shown); });
        return;
    }
    m_hasher.reset();
    m_brokenOff = false;
    m_progress = 0;
    emit progressChanged();
    setState(State::Downloading, [this] { return tr("Downloading Chrono Compare %1…").arg(newVersion()); });

    QNetworkReply* file = m_network.get(githubRequest(QUrl(m_offer->file.address)));
    m_reply = file;
    connect(file, &QNetworkReply::readyRead, this, [this, file] {
        if (!m_offer) {
            return; // put aside (Cancel) while the download ran
        }
        const QByteArray chunk = file->readAll();
        if (m_partFile.pos() + chunk.size() > m_offer->file.size || m_partFile.write(chunk) != chunk.size()) {
            m_brokenOff = true; // larger than GitHub said, or the disk is full
            file->abort();
            return;
        }
        m_hasher.addData(chunk);
        m_progress = static_cast<double>(m_partFile.pos()) / static_cast<double>(m_offer->file.size);
        emit progressChanged();
    });
    connect(file, &QNetworkReply::finished, this, &Updater::finishDownload);
}

void Updater::stopDownload()
{
    if (m_reply && m_state == State::Downloading) {
        m_reply->abort();
    }
}

void Updater::finishDownload()
{
    auto* file = qobject_cast<QNetworkReply*>(sender());
    if (file == nullptr) {
        return;
    }
    file->deleteLater();
    if (!m_offer) {
        m_partFile.close();
        QFile::remove(m_partFile.fileName());
        return; // put aside (Cancel) while the download ran
    }
    const bool stopped = file->error() == QNetworkReply::OperationCanceledError && !m_brokenOff;
    const bool complete = file->error() == QNetworkReply::NoError && m_partFile.pos() == m_offer->file.size;
    m_partFile.close();
    const Text offered = availableText();
    if (!complete) {
        QFile::remove(m_partFile.fileName());
        // The offer stays: Download can be tried again.
        const Text problem = [stopped, brokenOff = m_brokenOff] {
            return stopped     ? tr("The download was stopped. Nothing was installed.")
                   : brokenOff ? tr("The download did not complete: the update could not be written, so check the free "
                                    "space in your Downloads folder. Nothing was installed. Choose Download to try again.")
                               : tr("The download did not complete. Nothing was installed. Choose Download to try again.");
        };
        setState(State::Available, offered, problem);
        return;
    }
    // A file that does not match is never kept or installed.
    if (QString::fromLatin1(m_hasher.result().toHex()) != m_offer->file.sha256) {
        QFile::remove(m_partFile.fileName());
        setState(State::Available, offered, [] {
            return tr("The downloaded file does not match GitHub's fingerprint, so it was not kept and nothing was "
                      "installed. Choose Download to try again.");
        });
        return;
    }
    QFile::remove(m_downloadedPath);
    if (!QFile::rename(m_partFile.fileName(), m_downloadedPath)) {
        QFile::remove(m_partFile.fileName());
        setState(State::Available, offered,
                 [] { return tr("The update could not be saved. Nothing was installed. Choose Download to try again."); });
        return;
    }
    m_progress = 1;
    emit progressChanged();
    setState(State::Downloaded, downloadedText());
}

void Updater::downloadedForTests(const QString& path)
{
    m_downloadedPath = path;
    setState(State::Downloaded, {});
}

void Updater::install()
{
    if (m_state != State::Downloaded || !m_offer || m_verifying) {
        return;
    }
    // Still exactly the file that was checked; a large file is read off the thread that draws the window.
    m_verifying = true;
    auto* reading = new QFutureWatcher<QString>(this);
    connect(reading, &QFutureWatcher<QString>::finished, this, [this, reading] {
        const QString fingerprint = reading->result();
        reading->deleteLater();
        m_verifying = false;
        if (m_state != State::Downloaded || !m_offer) {
            return; // put aside while the file was read
        }
        if (fingerprint != m_offer->file.sha256) {
            setState(State::Available, availableText(), [] {
                return tr("The update has changed since it was checked, so it was not installed. Choose Download to "
                          "download it again.");
            });
            return;
        }
        startInstall();
    });
    reading->setFuture(QtConcurrent::run(&Updater::fingerprintOf, m_downloadedPath));
}

void Updater::startInstall()
{
    m_packageKitDetails.clear();
    setState(State::Installing, [] { return tr("Installing the update… your system may ask for its password."); });
    // Every call is asked without waiting, so the window stays alive while the system's installer answers.
    QDBusConnection bus = QDBusConnection::systemBus();
    const QDBusMessage create = QDBusMessage::createMethodCall(packageKit, QStringLiteral("/org/freedesktop/PackageKit"),
                                                               packageKit, QStringLiteral("CreateTransaction"));
    auto* creating = new QDBusPendingCallWatcher(bus.asyncCall(create), this);
    connect(creating, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher* answer) {
        answer->deleteLater();
        const QDBusPendingReply<QDBusObjectPath> transaction = *answer;
        if (m_state != State::Installing) {
            return;
        }
        if (transaction.isError()) {
            // The checked file stays: Install can be tried again without a new download.
            setState(State::Downloaded, downloadedText(), [error = transaction.error().message()] {
                return tr("This system's software installer could not be reached: %1. Choose Install to try again.")
                    .arg(error);
            });
            return;
        }
        const QString path = transaction.value().path();
        watchPackageKit(path);
        QDBusConnection system = QDBusConnection::systemBus();
        const QString interface = packageKit + QStringLiteral(".Transaction");
        QDBusMessage hints = QDBusMessage::createMethodCall(packageKit, path, interface, QStringLiteral("SetHints"));
        hints << QStringList{QStringLiteral("interactive=true")};
        system.asyncCall(hints);
        // The installer reports the outcome with its Finished signal; a request it refuses outright is answered with
        // an error instead, which ends it too.
        QDBusMessage install = QDBusMessage::createMethodCall(packageKit, path, interface, QStringLiteral("InstallFiles"));
        install << quint64(0) << QStringList{m_downloadedPath};
        auto* call = new QDBusPendingCallWatcher(system.asyncCall(install), this);
        connect(call, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher* reply) {
            reply->deleteLater();
            const QDBusPendingReply<> result = *reply;
            if (result.isError()) {
                installed(false, result.error().message());
            }
        });
    });
}

void Updater::watchPackageKit(const QString& transactionPath)
{
    const QString interface = packageKit + QStringLiteral(".Transaction");
    QDBusConnection::systemBus().connect(packageKit, transactionPath, interface, QStringLiteral("Finished"), this,
                                         SLOT(packageKitFinished(uint, uint)));
    QDBusConnection::systemBus().connect(packageKit, transactionPath, interface, QStringLiteral("ErrorCode"), this,
                                         SLOT(packageKitError(uint, QString)));
}

void Updater::packageKitError(uint code, const QString& details)
{
    Q_UNUSED(code);
    m_packageKitDetails = details;
}

void Updater::packageKitFinished(uint exit, uint runtime)
{
    Q_UNUSED(runtime);
    installed(exit == packageKitSuccess, m_packageKitDetails);
}

void Updater::installAnsweredForTests(bool succeeded, const QString& details)
{
    m_state = State::Installing;
    installed(succeeded, details);
}

void Updater::installed(bool succeeded, const QString& details)
{
    if (m_state != State::Installing) {
        return;
    }
    if (!succeeded) {
        // A cancelled password prompt is a normal event: the checked file stays, and Install can be tried again.
        setState(State::Downloaded, downloadedText(), [details] {
            return details.isEmpty()
                       ? tr("The update was not installed. It is still in its folder; choose Install to try again.")
                       : tr("The update was not installed: %1. It is still in its folder; choose Install to try again.")
                             .arg(details);
        });
        return;
    }
    setState(State::Installed,
             [this] { return tr("Chrono Compare was updated to %1. Restart it to use the new version.").arg(newVersion()); });
}

void Updater::restart()
{
    if (m_state != State::Installed) {
        return;
    }
    m_restartAfterQuit = true;
    emit quitRequested();
}

void Updater::cancelRestart()
{
    m_restartAfterQuit = false;
}

void Updater::afterQuit()
{
    if (m_restartAfterQuit) {
        QProcess::startDetached(QStringLiteral("/bin/sh"),
                                {QStringLiteral("-c"), restartScript, QStringLiteral("chrono-compare-restart"),
                                 QString::number(QCoreApplication::applicationPid()), programFile});
    }
}

InstallKind Updater::installKindFrom(const QString& folder, bool debRecordExists, bool rpmRecordExists)
{
    // Only the packaged program, never a build in a project folder.
    if (QDir::cleanPath(folder) != programFolder) {
        return InstallKind::None;
    }
    if (debRecordExists) {
        return InstallKind::Deb;
    }
    return rpmRecordExists ? InstallKind::Rpm : InstallKind::None;
}

InstallKind Updater::detectInstallKind()
{
    const QString folder = QCoreApplication::applicationDirPath();
    if (QDir::cleanPath(folder) != programFolder) {
        return InstallKind::None;
    }
    const bool deb = QFileInfo::exists(QStringLiteral("/var/lib/dpkg/info/chrono-compare.list"));
    bool rpm = false;
    if (!deb) {
        QProcess query;
        query.start(QStringLiteral("rpm"), {QStringLiteral("-q"), QStringLiteral("--quiet"), QStringLiteral("chrono-compare")});
        rpm = query.waitForFinished(rpmQueryMilliseconds) && query.exitStatus() == QProcess::NormalExit
              && query.exitCode() == 0;
    }
    return installKindFrom(folder, deb, rpm);
}

QString Updater::fingerprintOf(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file)) {
        return {};
    }
    return QString::fromLatin1(hash.result().toHex());
}

} // namespace chrono_compare
