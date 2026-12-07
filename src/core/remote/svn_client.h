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

#pragma once

#include "remote/remote_client.h"

#include <QByteArray>
#include <QStringList>

#include <functional>
#include <memory>

class QTemporaryDir;

// --- Version ------------------------------------------------------------
// svn_client.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

// Subversion, through the programs svn and svnmucc, which have to be installed. A change is a revision of its own.
class SvnClient : public RemoteClient
{
public:
    explicit SvnClient(const ClientSetup& setup);
    ~SvnClient() override;

    FileError connect() override;
    ClientAbilities abilities() const override;
    FileResult<PlaceItem> look(const QString& path, bool followLinks) override;
    FileResult<std::vector<PlaceItem>> list(const QString& folder) override;
    FileError download(const QString& path, QFile& target, const FileProgress& progress) override;
    FileError upload(const QString& path, const QString& file, const PlaceItem& item,
                     const FileProgress& progress) override;
    FileError makeFolder(const QString& path) override;
    FileError removeFile(const QString& path) override;
    FileError removeFolder(const QString& path) override;
    FileError rename(const QString& from, const QString& to, bool mayReplace) override;

    struct RevisionPath
    {
        QString path;
        QString revision; // empty: none was named
    };
    // folder@1234/file is the file as it was in revision 1234, unless the server itself has such a name.
    static RevisionPath takeRevision(const QString& path, const std::function<bool(const QString&)>& isName);

    // What the programs say, when they fail.
    static FileError errorOf(const QByteArray& text);
    // The entries of svn list --xml.
    static FileResult<std::vector<PlaceItem>> parseList(const QByteArray& xml);

private:
    struct Place
    {
        QString url; // encoded, with the revision behind an @
        bool isFixed = false; // an older revision, which cannot change
    };
    struct Output
    {
        FileError error;
        QByteArray text;
    };

    Place placeOf(const QString& path) const;
    Output run(const QString& program, const QStringList& arguments, QFile* target = nullptr,
               const FileProgress& progress = {});
    Output svn(const QStringList& arguments) { return run(QStringLiteral("svn"), arguments); }
    FileError change(const QStringList& actions);
    FileError trustCertificate();
    QString writeFiles();

    ClientSetup m_setup;
    QString m_base; // without a / at the end
    QString m_user;
    QString m_password;
    std::unique_ptr<QTemporaryDir> m_settings; // of the programs; nothing of the person's is read
};

} // namespace chrono_compare::remote
