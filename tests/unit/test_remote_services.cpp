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

#include "../own_folders.h"
#include "small_ftp_server.h"

#include "files/atomic_file_writer.h"
#include "operations/disk_item.h"
#include "operations/item_transfer.h"
#include "places/places.h"
#include "remote/cloud_sign_in.h"
#include "remote/credentials.h"
#include "remote/ftp_listing.h"
#include "remote/key_maker.h"
#include "remote/remote_address.h"
#include "remote/remote_places.h"
#include "remote/remote_profile.h"
#include "remote/s3_credentials.h"
#include "remote/s3_signature.h"
#include "remote/svn_client.h"
#include "remote/trust.h"
#include "remote/webdav_client.h"

#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

#include <atomic>
#include <thread>

// --- Version ------------------------------------------------------------
// test_remote_services.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

using namespace chrono_compare;
using namespace chrono_compare::remote;

class Store : public credentials::SecretStore
{
public:
    std::optional<QString> read(const QString& key, const places::StopRequested&) override
    {
        return secrets.contains(key) ? std::optional(secrets.value(key)) : std::nullopt;
    }
    bool write(const QString& key, const QString&, const QString& secret, const places::StopRequested&) override
    {
        secrets.insert(key, secret);
        return true;
    }
    void remove(const QString& key, const places::StopRequested&) override { secrets.remove(key); }
    QHash<QString, QString> secrets;
};

class TestRemoteServices : public QObject
{
    Q_OBJECT

    const OwnFolders m_ownFolders{};

private slots:
    void initTestCase() { registerServices(); }
    void cleanup()
    {
        closeConnections();
        credentials::setAsker({});
        credentials::setStore({});
        trust::setAsker({});
        ProfileSet::setCurrent({});
    }

    void addresses_are_taken_apart_and_put_together();
    void a_password_in_an_address_is_never_kept_in_it();
    void profiles_come_back_from_their_file();
    void listings_of_servers_are_read();
    void requests_to_s3_are_signed();
    void answers_of_webdav_and_subversion_are_read();
    void a_changed_host_key_is_told();
    void a_stored_password_is_used_and_a_wrong_one_asked_again();
    void a_renamed_profile_keeps_its_password();
    void names_that_differ_in_capitals_are_two_files();
    void files_go_to_a_server_and_back();
    void an_upload_that_breaks_off_keeps_the_old_file();
    void a_server_that_cannot_replace_keeps_the_old_file_until_the_new_one_is_there();
    void a_server_that_does_not_answer_can_be_cancelled();
    void what_is_not_available_says_so();
    void only_the_right_answer_signs_in();
    void keys_are_never_written_over();
    void half_a_pair_of_keys_does_not_stay();
    void the_certificate_to_give_away_holds_no_key();
    void a_name_with_an_at_is_no_revision();
    void an_unknown_ssh_host_of_subversion_is_told();

private:
    QString urlOf(const SmallFtpServer& server) const
    {
        return QStringLiteral("ftp://me@127.0.0.1:%1").arg(server.port());
    }
    static void know(const QString& url) { credentials::remember(url, QStringLiteral("me"), QStringLiteral("right")); }
    static QByteArray contentOf(const QString& path)
    {
        const FileResult<places::LocalCopy> copy = places::fetch(*places::find(path));
        QFile file(copy.ok() ? copy.value->path : QString());
        return file.open(QIODevice::ReadOnly) ? file.readAll() : copy.error.reason.toUtf8();
    }
    static QString write(const QString& path, const QByteArray& content)
    {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(content) == content.size() ? path : QString();
    }
};

void TestRemoteServices::addresses_are_taken_apart_and_put_together()
{
    QCOMPARE(splitRemotePath("ftp://me@host:21/a/b")->container, "ftp://me@host:21");
    QCOMPARE(splitRemotePath("ftp://host//etc")->inside, "/etc");
    QCOMPARE(splitRemotePath("profile:My Server?a/b")->inside, "a/b");
    QCOMPARE(absolutePath("profile:My Server?a/../b/"), "profile:My Server?/b");
    QCOMPARE(absolutePath("SFTP://me@Host/../../x"), "sftp://me@host/x");
    QCOMPARE(parentOf("profile:My Server?/b"), "profile:My Server?");
    QCOMPARE(parentOf("sftp://me@host"), "sftp://me@host");
    QCOMPARE(parentOf("ftp://host//etc/x"), "ftp://host//etc");
    QVERIFY(!isRemotePath("/home/me/ftp://x"));
    QVERIFY(!isRemotePath("https://host/x"));
    QCOMPARE(absolutePath("a/../b.txt", "/home/me"), "/home/me/b.txt");
    QVERIFY(!remoteHostOf("ftp://host:99999"));
    QVERIFY(!remoteHostOf("sftp://-oProxyCommand=x"));
}

void TestRemoteServices::a_password_in_an_address_is_never_kept_in_it()
{
    QCOMPARE(absolutePath("ftp://me:se%40cret@host/x"), "ftp://me@host/x");
    QCOMPARE(credentials::remembered("ftp://me@host")->password, "se@cret");
}

void TestRemoteServices::profiles_come_back_from_their_file()
{
    ProfileSet set;
    set.global.asciiTypes = {"txt"};
    set.defaults.connections = 7;
    Profile profile;
    profile.name = "Work";
    profile.host = "ftp.example.test";
    profile.protocol = FtpProtocol::Sftp;
    set.profiles.append(profile);
    profile.name = "a/b"; // no name a path can have
    set.profiles.append(profile);
    const ProfileSet read = ProfileSet::fromJson(set.toJson());
    QCOMPARE(read.profiles.size(), 1);
    QCOMPARE(read.profiles.first(), set.profiles.first());
    QCOMPARE(read.defaults, set.defaults);
    QCOMPARE(read.global, set.global);

    ProfileSet::setCurrent(read);
    const ResolvedProfile resolved = profileOfContainer("profile:work");
    QCOMPARE(resolved.profile->host, "ftp.example.test");
    QCOMPARE(resolved.profile->connections, 7); // as the <default> profile says
    QVERIFY(profileOfContainer("profile:Nothing").problem.contains("Nothing"));
}

void TestRemoteServices::listings_of_servers_are_read()
{
    const NameDecoder decode = [](const QByteArray& name) { return QString::fromUtf8(name); };
    FtpListingClock clock;
    clock.now = QDateTime(QDate(2026, 3, 1), QTime(12, 0), QTimeZone::utc());
    const auto time = [](int year, int month, int day, int hour, int minute) {
        return QDateTime(QDate(year, month, day), QTime(hour, minute), QTimeZone::utc()).toMSecsSinceEpoch();
    };
    std::optional<FtpEntry> entry
        = parseListLine("-rw-r--r--   1 ann  users     1234 Dec 24 18:30 a  b.txt", decode, clock);
    QCOMPARE(entry->item.name, "a  b.txt");
    QCOMPARE(entry->item.size, 1234);
    QCOMPARE(entry->item.modified, time(2025, 12, 24, 18, 30)); // the last one
    entry = parseListLine("drwxr-x--- 2 ann users 4096 Jan  2  2020 folder", decode, clock);
    QVERIFY(entry->item.isFolder() && !entry->hasWholeTime);
    QCOMPARE(entry->item.permissions, 0750U);
    entry = parseListLine("lrwxrwxrwx 1 ann users 5 Jan  2 10:00 link -> a/b", decode, clock);
    QCOMPARE(entry->item.linkTarget, "a/b");
    entry = parseListLine("01-25-26  03:04PM       <DIR>          My Folder", decode, clock);
    QVERIFY(entry->item.isFolder());
    QCOMPARE(entry->item.modified, time(2026, 1, 25, 15, 4));
    entry = parseFacts("type=file;size=3;modify=20260101120000;UNIX.mode=0600; x;y.txt", decode);
    QCOMPARE(entry->item.name, "x;y.txt");
    QCOMPARE(entry->item.permissions, 0600U);
    QVERIFY(!parseFacts("type=cdir;size=0; .", decode));
    QVERIFY(!parseListLine("drwxr-xr-x 2 a b 1 Jan  2  2020 ..", decode, clock));
    QVERIFY(!parseListLine("total 12", decode, clock));
}

// With the keys and the answer Amazon's documentation of the signatures gives.
void TestRemoteServices::requests_to_s3_are_signed()
{
    S3Request request;
    request.host = "examplebucket.s3.amazonaws.com";
    request.path = "/";
    request.query = {{"prefix", "J"}, {"max-keys", "2"}};
    request.bodyHash = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
    const S3Keys keys{"AKIAIOSFODNN7EXAMPLE", "wJalrXUtnFEMI/K7MDENG/bPxRfiCYEXAMPLEKEY", {}};
    const QList<QByteArray> headers
        = signedS3Headers(request, keys, "us-east-1", QDateTime(QDate(2013, 5, 24), QTime(0, 0), QTimeZone::utc()));
    QVERIFY(headers.last().endsWith("34b48302e7b5fa45bde8084f4b7868a86f0a534bc59db6670ed5711ef69dc6f7"));

    const QTemporaryDir folder;
    const QString file = write(folder.filePath("credentials"),
                               "[default]\naws_access_key_id = A\naws_secret_access_key = B\n[profile work]\n"
                               "aws_access_key_id=C\naws_secret_access_key=D=\nregion=eu-west-1\n");
    QCOMPARE(s3KeysOfFile(file, {})->keys.accessKey, "A");
    QCOMPARE(s3KeysOfFile(file, "work")->keys.secretKey, "D=");
    QVERIFY(!s3KeysOfFile(file, "other"));
}

void TestRemoteServices::answers_of_webdav_and_subversion_are_read()
{
    const FileResult<std::vector<WebDavItem>> items = parseMultistatus(
        "<?xml version=\"1.0\"?><d:multistatus xmlns:d=\"DAV:\"><d:response><d:href>/dav/a%20b.txt</d:href>"
        "<d:propstat><d:prop><d:resourcetype/><d:getcontentlength>12</d:getcontentlength>"
        "<d:getlastmodified>Thu, 01 Jan 2026 12:00:00 GMT</d:getlastmodified></d:prop>"
        "<d:status>HTTP/1.1 200 OK</d:status></d:propstat>"
        "<d:propstat><d:prop><d:x/></d:prop><d:status>HTTP/1.1 404 Not Found</d:status></d:propstat></d:response>"
        "</d:multistatus>");
    QVERIFY(items.ok());
    QCOMPARE(items.value->front().item.size, 12);
    QCOMPARE(items.value->front().item.modified, 1767268800000LL);
    QVERIFY(!parseMultistatus("<html>no").ok());

    const FileResult<std::vector<PlaceItem>> entries = SvnClient::parseList(
        "<lists><list path=\"x\"><entry kind=\"file\"><name>a.txt</name><size>3</size><commit revision=\"2\">"
        "<author>ann</author><date>2026-01-01T12:00:00.500000Z</date></commit></entry>"
        "<entry kind=\"dir\"><name>../evil</name></entry></list></lists>");
    QCOMPARE(entries.value->size(), 1U);
    QCOMPARE(entries.value->front().modified, 1767268800500LL);
}

void TestRemoteServices::a_changed_host_key_is_told()
{
    const QTemporaryDir folder;
    trust::setFile(folder.filePath("trusted.json"));
    QStringList known;
    trust::Answer answer = trust::Answer::Always;
    trust::setAsker([&](const trust::Question& question, const places::StopRequested&) {
        known.append(question.knownFingerprint);
        return answer;
    });
    trust::Question question;
    question.kind = trust::Kind::HostKey;
    question.server = "host:22";
    question.fingerprint = "SHA256:one";
    QVERIFY(trust::isTrusted(question, {}));
    trust::setFile(folder.filePath("trusted.json")); // as after a new start
    QVERIFY(trust::isTrusted(question, {}));
    QCOMPARE(known, QStringList{QString()}); // asked once
    question.fingerprint = "SHA256:two";
    answer = trust::Answer::Refused;
    QVERIFY(!trust::isTrusted(question, {}));
    QCOMPARE(known.last(), "SHA256:one");
    QVERIFY(!trust::isTrusted(question, {}));
    QCOMPARE(known.size(), 2); // a refusal holds
    trust::setFile({});
}

void TestRemoteServices::a_stored_password_is_used_and_a_wrong_one_asked_again()
{
    SmallFtpServer server;
    server.put("/home/a.txt", "hello");
    Profile profile;
    profile.name = "Work";
    profile.host = "127.0.0.1";
    profile.port = server.port();
    profile.user = "me";
    profile.savePassword = true;
    ProfileSet set;
    set.profiles.append(profile);
    ProfileSet::setCurrent(set);
    const auto store = std::make_shared<Store>();
    store->secrets.insert("profile:Work", "old one");
    credentials::setStore(store);
    int asked = 0;
    credentials::setAsker([&](const credentials::Question& question, const places::StopRequested&) {
        ++asked;
        return question.lastWasWrong ? std::optional(credentials::Answer{question.user, "right", true}) : std::nullopt;
    });
    QCOMPARE(contentOf("profile:work?a.txt"), "hello");
    QCOMPARE(asked, 1);
    QCOMPARE(store->secrets.value("profile:Work"), "right");
}

void TestRemoteServices::a_renamed_profile_keeps_its_password()
{
    const auto store = std::make_shared<Store>();
    store->secrets = {{"profile:Old", "one"}, {"profile:A", "a"}, {"profile:B", "b"}};
    credentials::setStore(store);
    credentials::remember("profile:Old", "me", "one");
    credentials::move({{"profile:Old", "profile:New"}, {"profile:A", "profile:B"}, {"profile:B", "profile:A"}}, {});
    const QHash<QString, QString> wanted{{"profile:New", "one"}, {"profile:A", "b"}, {"profile:B", "a"}};
    QCOMPARE(store->secrets, wanted);
    QCOMPARE(credentials::remembered("profile:New")->password, QStringLiteral("one"));
    QVERIFY(!credentials::remembered("profile:Old"));
}

void TestRemoteServices::names_that_differ_in_capitals_are_two_files()
{
    SmallFtpServer server;
    server.put("/home/Report.txt", "one");
    server.put("/home/report.txt", "two");
    const QString url = urlOf(server);
    know(url);
    QCOMPARE(operations::renameItem(url + "/Report.txt", url + "/report.txt", false).kind, FileErrorKind::AlreadyExists);
    QCOMPARE(server.files().value("/home/report.txt"), "two");
    QCOMPARE(server.files().value("/home/Report.txt"), "one");
}

void TestRemoteServices::files_go_to_a_server_and_back()
{
    SmallFtpServer server;
    server.put("/home/a.txt", "from the server");
    const QString url = urlOf(server);
    know(url);
    const FileResult<std::vector<PlaceItem>> items = places::list(*places::find(url, true));
    QVERIFY2(items.ok(), qPrintable(items.error.reason));
    QCOMPARE(items.value->size(), 1U);
    QCOMPARE(items.value->front().modified, 1767268800000LL);

    const QTemporaryDir folder;
    operations::TransferOptions options;
    options.overwrite = true;
    QVERIFY(operations::copyItem(url + "/a.txt", folder.filePath("a.txt"), options, {}, {}).ok());
    QFile copied(folder.filePath("a.txt"));
    QVERIFY(copied.open(QIODevice::ReadOnly));
    QCOMPARE(copied.readAll(), "from the server");

    // Saved by a file view.
    AtomicFileWriter writer;
    QVERIFY(writer.open(url + "/a.txt", {}).ok());
    QVERIFY(writer.write("edited").ok());
    QVERIFY(writer.commit({}).ok());
    QCOMPARE(server.files().value("/home/a.txt"), "edited");
    QCOMPARE(server.files().size(), 1);
}

void TestRemoteServices::an_upload_that_breaks_off_keeps_the_old_file()
{
    SmallFtpServer server;
    server.put("/home/a.txt", "the old one");
    const QString url = urlOf(server);
    know(url);
    const QTemporaryDir folder;
    const QString source = write(folder.filePath("new.txt"), QByteArray(1'000'000, 'x'));
    operations::TransferOptions options;
    options.overwrite = true;
    server.endsInUpload = true;
    QVERIFY(!operations::copyItem(source, url + "/a.txt", options, {}, {}).ok());
    QCOMPARE(server.files().value("/home/a.txt"), "the old one");
    server.endsInUpload = false;
    QVERIFY(operations::copyItem(source, url + "/a.txt", options, {}, {}).ok());
    QCOMPARE(server.files().value("/home/a.txt").size(), 1'000'000);
}

void TestRemoteServices::a_server_that_cannot_replace_keeps_the_old_file_until_the_new_one_is_there()
{
    SmallFtpServer server;
    server.cannotReplace = true;
    server.put("/home/a.txt", "the old one");
    const QString url = urlOf(server);
    know(url);
    const QTemporaryDir folder;
    operations::TransferOptions options;
    options.overwrite = true;
    const FileError error = operations::copyItem(write(folder.filePath("n"), "the new one"), url + "/a.txt", options,
                                                 {}, {});
    QVERIFY2(error.ok(), qPrintable(error.reason));
    QCOMPARE(server.files().value("/home/a.txt"), "the new one");
    QCOMPARE(server.files().size(), 1);

    // Two files change places by their names.
    server.put("/home/b.txt", "second");
    QVERIFY(operations::exchangeItems(url + "/a.txt", url + "/b.txt", {}, {}).ok());
    QCOMPARE(server.files().value("/home/a.txt"), "second");
    QCOMPARE(server.files().value("/home/b.txt"), "the new one");
    QCOMPARE(server.files().size(), 2);
}

void TestRemoteServices::a_server_that_does_not_answer_can_be_cancelled()
{
    SmallFtpServer server;
    server.isSilent = true;
    const QString url = urlOf(server);
    know(url);
    QElapsedTimer clock;
    clock.start();
    std::atomic<bool> stop = false;
    std::thread person([&stop] {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        stop = true;
    });
    const FileResult<std::vector<PlaceItem>> items
        = places::list(*places::find(url, true), [&stop] { return stop.load(); });
    person.join();
    QCOMPARE(items.error.kind, FileErrorKind::Cancelled);
    QVERIFY(clock.elapsed() < 5000);
}

void TestRemoteServices::what_is_not_available_says_so()
{
    CloudService service = CloudService::of(ServiceType::Dropbox);
    service.registration.clear();
    CloudService::setForTests(ServiceType::Dropbox, service);
    QVERIFY(!isAvailable(ServiceType::Dropbox));
    Profile profile;
    profile.type = ServiceType::Dropbox;
    profile.name = "Box";
    ProfileSet set;
    set.profiles.append(profile);
    ProfileSet::setCurrent(set);
    const FileResult<std::vector<PlaceItem>> items = places::list(*places::find("profile:Box?", true));
    QVERIFY(items.error.reason.contains("not available"));

    // Nothing listens there.
    const FileResult<std::vector<PlaceItem>> nowhere = places::list(*places::find("sftp://me@127.0.0.1:1/x", true));
    QVERIFY(nowhere.error.reason.contains("127.0.0.1"));
}

void TestRemoteServices::only_the_right_answer_signs_in()
{
    QCOMPARE(*codeOfAnswer("GET /?code=abc%2F1&state=s HTTP/1.1\r\n\r\n", "s"), "abc/1");
    QVERIFY(!codeOfAnswer("GET /?code=abc&state=other HTTP/1.1\r\n\r\n", "s"));
    QVERIFY(!codeOfAnswer("GET /favicon.ico HTTP/1.1\r\n\r\n", "s"));
}

void TestRemoteServices::keys_are_never_written_over()
{
    const QTemporaryDir folder;
    const QString path = write(folder.filePath("key"), "mine");
    QVERIFY(!makeClientCertificate(path).isEmpty());
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), "mine");
}

void TestRemoteServices::half_a_pair_of_keys_does_not_stay()
{
    const QTemporaryDir folder;
    // The name of the second file is too long for a disk, that of the first is not.
    const QString path = folder.filePath(QString(252, QLatin1Char('k')));
    QVERIFY(!makeSshKeys(path, {}).isEmpty());
    QVERIFY(!QFile::exists(path));
}

void TestRemoteServices::the_certificate_to_give_away_holds_no_key()
{
    const QTemporaryDir folder;
    const QString path = folder.filePath("c.pem");
    QCOMPARE(makeClientCertificate(path), QString());
    QFile both(path);
    QFile alone(path + ".crt");
    QVERIFY(both.open(QIODevice::ReadOnly) && alone.open(QIODevice::ReadOnly));
    QVERIFY(both.readAll().contains("PRIVATE KEY"));
    const QByteArray given = alone.readAll();
    QVERIFY(given.contains("BEGIN CERTIFICATE"));
    QVERIFY(!given.contains("PRIVATE"));
}

void TestRemoteServices::a_name_with_an_at_is_no_revision()
{
    const auto take = [](const QString& path, const QString& name) {
        const SvnClient::RevisionPath taken
            = SvnClient::takeRevision(path, [&name](const QString& each) { return each == name; });
        return taken.path + QLatin1Char('|') + taken.revision;
    };
    QCOMPARE(take("/trunk@12/a.txt", {}), QStringLiteral("/trunk/a.txt|12"));
    QCOMPARE(take("/report@2024", "/report@2024"), QStringLiteral("/report@2024|"));
    QCOMPARE(take("/report@2024@7", "/report@2024"), QStringLiteral("/report@2024|7"));
    QCOMPARE(take("/me@home/a", {}), QStringLiteral("/me@home/a|"));
}

void TestRemoteServices::an_unknown_ssh_host_of_subversion_is_told()
{
    const FileError unknown = SvnClient::errorOf("Host key verification failed.\nsvn: E170013: Unable to connect\n"
                                                 "svn: E210002: To better debug SSH connection problems");
    QVERIFY(unknown.reason.contains(QLatin1String("host key")));
    const FileError refused = SvnClient::errorOf("me@host: Permission denied (publickey,password).\nsvn: E170013: x");
    QVERIFY(refused.reason.contains(QLatin1String("key only")));
    QCOMPARE(SvnClient::errorOf("svn: E170001: Authorization failed").kind, FileErrorKind::PermissionDenied);
}

QTEST_GUILESS_MAIN(TestRemoteServices)
#include "test_remote_services.moc"
