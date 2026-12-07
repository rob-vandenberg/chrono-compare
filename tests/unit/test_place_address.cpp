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

#include "sessions/place_address.h"

#include <QDir>
#include <QtTest>

#include <unistd.h>

// --- Version ------------------------------------------------------------
// test_place_address.cpp 0.4.42

// --- Version history ----------------------------------------------------
// v0.4.42: A neutral host name in the test addresses
// v0.4.41: A neutral server name in the test addresses
// v0.1.20: Initial release
using namespace chrono_compare;
using Kind = PlaceAddress::Kind;

class TestPlaceAddress : public QObject
{
    Q_OBJECT

private slots:
    void an_address_gives_its_place_data();
    void an_address_gives_its_place();
    void a_remembered_address_is_the_same_again();
};

void TestPlaceAddress::an_address_gives_its_place_data()
{
    QTest::addColumn<QString>("argument");
    QTest::addColumn<Kind>("kind");
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("name");
    const QString mounts = QStringLiteral("/run/cifs/%1/").arg(::getuid());
    const auto row = [](const char* what, const char* argument, Kind kind, const QString& text, const char* name) {
        QTest::newRow(what) << QString::fromUtf8(argument) << kind << text << QString::fromUtf8(name);
    };
    row("path", "/data/a%20b/", Kind::Local, QStringLiteral("/data/a%20b"), "a%20b");
    row("path with a colon", "/data/net:/x", Kind::Local, QStringLiteral("/data/net:/x"), "x");
    row("root", "/", Kind::Local, QStringLiteral("/"), "/");
    row("relative", "a:b", Kind::Local, QDir::currentPath() + QStringLiteral("/a:b"), "a:b");
    row("file address", "file:///data/a%20b", Kind::Local, QStringLiteral("/data/a b"), "a b");
    row("net", "net://EXAMPLEHOST/Data$/Shares/FTP", Kind::Local,
        mounts + QStringLiteral("examplehost/data$/Shares/FTP"), "FTP");
    row("map", "map://server/Some Share/a b", Kind::Local, mounts + QStringLiteral("server/some share/a b"), "a b");
    row("a share", "net://server/O$", Kind::Local, mounts + QStringLiteral("server/o$"), "o$");
    row("odd names", "net://server/s/100%25 %23%3F %C3%A9 %2520", Kind::Local,
        mounts + QString::fromUtf8("server/s/100% #? \xc3\xa9 %20"), "100% #? \xc3\xa9 %20");
    row("never out of the share", "net://server/s/../../../x", Kind::Local, mounts + QStringLiteral("server/x"), "x");
    row("a whole server", "net://EXAMPLEHOST/", Kind::Server, QStringLiteral("net://examplehost/"), "examplehost");
    row("a whole smb server", "smb://server", Kind::Server, QStringLiteral("smb://server"), "server");
    row("all servers", "smb:/", Kind::Server, QStringLiteral("smb:/"), "smb:/");
    row("smb", "smb://server/share/a b", Kind::Network, QStringLiteral("smb://server/share/a%20b"), "a b");
    row("sftp root", "sftp://host/", Kind::Network, QStringLiteral("sftp://host/"), "host");
    row("a password", "sftp://me:secret@host/x", Kind::Network, QStringLiteral("sftp://me@host/x"), "x");
    row("webdavs", "webdavs://host/%23", Kind::Network, QStringLiteral("webdavs://host/%23"), "#");
}

void TestPlaceAddress::an_address_gives_its_place()
{
    QFETCH(QString, argument);
    const PlaceAddress place = PlaceAddress::fromArgument(argument);
    QTEST(place.kind(), "kind");
    QTEST(place.text(), "text");
    QTEST(place.name(), "name");
}

void TestPlaceAddress::a_remembered_address_is_the_same_again()
{
    for (const char* argument : {"smb://server/share/a b%25%23", "net://server/share/a%2520", "/data/x y%20"}) {
        const PlaceAddress place = PlaceAddress::fromArgument(QLatin1String(argument));
        QCOMPARE(PlaceAddress::fromArgument(place.text()).text(), place.text());
        QCOMPARE(PlaceAddress::fromArgument(place.text()).kind(), place.kind());
    }
}

QTEST_GUILESS_MAIN(TestPlaceAddress)
#include "test_place_address.moc"
