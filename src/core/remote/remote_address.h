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

#include <QString>

#include <optional>

// --- Version ------------------------------------------------------------
// remote_address.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

// A path on a remote service as the person writes it:
//   ftp://user@host:port/folder   ftps://...   sftp://...   (a second / after the host: from the root of the server)
//   svn://host/folder@revision    svn+http://...   svn+https://...   svn+ssh://...
//   profile:Name?folder/file
// The container is all up to the folder. The program keeps a path of a profile as profile:Name?/folder/file, so that
// it can be put together and taken apart at its / like any other.
struct RemotePath
{
    QString scheme; // in lower case; "profile" for a profile
    QString container;
    QString inside; // begins with / when it starts at the root of the server
};

// What is no remote path gives nothing.
std::optional<RemotePath> splitRemotePath(const QString& path);
bool isRemotePath(const QString& path);

// The server of a container that is no profile. Nothing: it is not written right.
struct RemoteHost
{
    QString scheme;
    QString user;
    QString password;
    QString host;
    int port = 0; // 0: the usual one
};
std::optional<RemoteHost> remoteHostOf(const QString& container);
QString containerOf(const RemoteHost& host); // without the password

QString profileContainer(const QString& profile);

// The whole, clean form of a path the person gave: of a remote one, without its password, which is remembered for
// this run; of one on a disk, absolute from the folder (or the current one).
QString absolutePath(const QString& path, const QString& fromFolder = {});

// The folder a path lies in; of the place itself, the place itself.
QString parentOf(const QString& path);

// Put together inside a place, where the folder may be empty.
QString joined(const QString& folder, const QString& name);
QString lastPartOf(const QString& path);

} // namespace chrono_compare::remote
