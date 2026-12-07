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

#include "update/release_check.h"

#include <QtTest>

// --- Version ------------------------------------------------------------
// test_release_check.cpp 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release: the update check

using namespace chrono_compare;

namespace {

const QString fingerprint = QStringLiteral("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");

QByteArray asset(const QString& name, const QString& digest = QStringLiteral("sha256:") + fingerprint)
{
    return QStringLiteral("{\"name\":\"%1\",\"browser_download_url\":\"https://github.com/x/%1\",\"digest\":\"%2\",\"size\":1000}")
        .arg(name, digest)
        .toUtf8();
}

QByteArray release(const QString& tag, const QList<QByteArray>& assets)
{
    QByteArray files;
    for (const QByteArray& one : assets) {
        files += (files.isEmpty() ? "" : ",") + one;
    }
    return QStringLiteral("{\"tag_name\":\"%1\",\"html_url\":\"https://github.com/rob-vandenberg/chrono-compare/releases/tag/%1\",\"assets\":[")
               .arg(tag)
               .toUtf8()
           + files + "]}";
}

} // namespace

class TestReleaseCheck : public QObject
{
    Q_OBJECT

private slots:
    void versions_are_three_numbers_compared_number_by_number()
    {
        QCOMPARE(parseVersion(QStringLiteral("v0.0.10")), Version({0, 0, 10}));
        QVERIFY(*parseVersion(QStringLiteral("0.0.10")) > *parseVersion(QStringLiteral("0.0.9")));
        QVERIFY(!parseVersion(QStringLiteral("1.0")));
        QVERIFY(!parseVersion(QStringLiteral("1.0.x")));
        QCOMPARE(versionText({0, 1, 2}), QStringLiteral("0.1.2"));
    }

    void the_newest_release_with_this_installs_package_is_offered()
    {
        const QByteArray json = "[" + release(QStringLiteral("0.0.31"), {asset(QStringLiteral("chrono-compare-0.0.31-x86_64.rpm"))})
                                + "," + release(QStringLiteral("0.0.30"), {asset(QStringLiteral("chrono-compare-0.0.30-amd64.deb")),
                                                                           asset(QStringLiteral("chrono-compare-0.0.30-x86_64.rpm"))})
                                + "," + release(QStringLiteral("0.0.28"), {asset(QStringLiteral("chrono-compare-0.0.28-amd64.deb"))}) + "]";
        const QList<Release> releases = parseReleases(json);
        QCOMPARE(releases.size(), 3);
        const Version running{0, 0, 29};
        const auto deb = newestUpdate(releases, InstallKind::Deb, running, {});
        QVERIFY(deb);
        QCOMPARE(deb->release.version, Version({0, 0, 30}));
        QCOMPARE(deb->file.name, QStringLiteral("chrono-compare-0.0.30-amd64.deb"));
        QCOMPARE(deb->file.sha256, fingerprint);
        const auto rpm = newestUpdate(releases, InstallKind::Rpm, running, {});
        QVERIFY(rpm);
        QCOMPARE(rpm->release.version, Version({0, 0, 31}));
        // A skipped version is passed over; nothing newer, nothing offered; a copy not from a package, never.
        QVERIFY(!newestUpdate(releases, InstallKind::Deb, running, {0, 0, 30}));
        // Skipping 0.0.31 never brings back the older 0.0.30.
        QVERIFY(!newestUpdate(releases, InstallKind::Deb, {0, 0, 29}, {0, 0, 31}));
        QVERIFY(!newestUpdate(releases, InstallKind::Rpm, {0, 0, 31}, {}));
        QVERIFY(!newestUpdate(releases, InstallKind::None, running, {}));
    }

    void only_the_names_of_the_delivery_scripts_are_found()
    {
        const QByteArray json = "[" + release(QStringLiteral("0.4.50"), {asset(QStringLiteral("chrono-compare_0.4.50_amd64.deb")),
                                                                         asset(QStringLiteral("chrono-compare-0.4.50-x86_64.deb")),
                                                                         asset(QStringLiteral("chrono-compare_0.4.50_x86_64.rpm")),
                                                                         asset(QStringLiteral("chrono-compare-0.4.50-setup.exe"))})
                                + "," + release(QStringLiteral("0.4.49"), {asset(QStringLiteral("chrono-compare-0.4.49-amd64.deb")),
                                                                           asset(QStringLiteral("chrono-compare-0.4.49-x86_64.rpm"))})
                                + "]";
        const QList<Release> releases = parseReleases(json);
        const Version running{0, 4, 39};
        // 0.4.50 carries only names that are not the scripts': none of them is taken, so 0.4.49 is offered.
        QCOMPARE(newestUpdate(releases, InstallKind::Deb, running, {})->file.name,
                 QStringLiteral("chrono-compare-0.4.49-amd64.deb"));
        QCOMPARE(newestUpdate(releases, InstallKind::Rpm, running, {})->file.name,
                 QStringLiteral("chrono-compare-0.4.49-x86_64.rpm"));
        QVERIFY(packageEnding(InstallKind::None).isEmpty());
    }

    void the_repository_and_the_release_list_are_those_of_this_program()
    {
        QCOMPARE(repositoryPage.toString(), QStringLiteral("https://github.com/rob-vandenberg/chrono-compare"));
        QVERIFY(releasesQuestion.toString().startsWith(
            QStringLiteral("https://api.github.com/repos/rob-vandenberg/chrono-compare/releases")));
        QVERIFY(releasePagesStart.startsWith(repositoryPage.toString()));
    }

    void a_file_without_a_proper_fingerprint_is_left_out()
    {
        const QByteArray json = "[" + release(QStringLiteral("0.0.30"),
                                              {asset(QStringLiteral("chrono-compare-0.0.30-amd64.deb"), QStringLiteral("")),
                                               asset(QStringLiteral("chrono-compare-0.0.30-x86_64.rpm"),
                                                     QStringLiteral("sha256:XYZ"))})
                                + "]";
        const QList<Release> releases = parseReleases(json);
        QCOMPARE(releases.size(), 1);
        QVERIFY(releases.first().files.isEmpty());
        QVERIFY(parseReleases("not json").isEmpty());
    }

    void an_automatic_check_is_due_as_the_setting_says()
    {
        const QDateTime now(QDate(2026, 11, 30), QTime(12, 0), QTimeZone::UTC);
        QVERIFY(isCheckDue(CheckFrequency::Daily, {}, now));
        QVERIFY(!isCheckDue(CheckFrequency::Never, {}, now));
        QVERIFY(!isCheckDue(CheckFrequency::Daily, now.addSecs(-3600), now));
        QVERIFY(isCheckDue(CheckFrequency::Daily, now.addDays(-1), now));
        QVERIFY(!isCheckDue(CheckFrequency::Weekly, now.addDays(-6), now));
        QVERIFY(isCheckDue(CheckFrequency::Weekly, now.addDays(-7), now));
        QVERIFY(!isCheckDue(CheckFrequency::Monthly, now.addDays(-20), now));
        QVERIFY(isCheckDue(CheckFrequency::Monthly, now.addMonths(-1), now));
    }
};

QTEST_GUILESS_MAIN(TestReleaseCheck)
#include "test_release_check.moc"
