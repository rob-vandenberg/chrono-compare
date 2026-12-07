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

#include "frame/session_type.h"

#include <QCoreApplication>

// --- Version ------------------------------------------------------------
// session_type.cpp 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

namespace chrono_compare {

namespace {

struct TypeNames
{
    const char* id;
    const char* caption;
};

TypeNames typeNames(SessionType type)
{
    switch (type) {
    case SessionType::Home:
        return {"home", QT_TRANSLATE_NOOP("SessionType", "Home")};
    case SessionType::FolderCompare:
        return {"folder-compare", QT_TRANSLATE_NOOP("SessionType", "Folder Compare")};
    case SessionType::FolderMerge:
        return {"folder-merge", QT_TRANSLATE_NOOP("SessionType", "Folder Merge")};
    case SessionType::FolderSync:
        return {"folder-sync", QT_TRANSLATE_NOOP("SessionType", "Folder Sync")};
    case SessionType::TextCompare:
        return {"text-compare", QT_TRANSLATE_NOOP("SessionType", "Text Compare")};
    case SessionType::TextMerge:
        return {"text-merge", QT_TRANSLATE_NOOP("SessionType", "Text Merge")};
    case SessionType::HexCompare:
        return {"hex-compare", QT_TRANSLATE_NOOP("SessionType", "Hex Compare")};
    case SessionType::MediaCompare:
        return {"media-compare", QT_TRANSLATE_NOOP("SessionType", "Media Compare")};
    case SessionType::PictureCompare:
        return {"picture-compare", QT_TRANSLATE_NOOP("SessionType", "Picture Compare")};
    case SessionType::TableCompare:
        return {"table-compare", QT_TRANSLATE_NOOP("SessionType", "Table Compare")};
    case SessionType::TextEdit:
        return {"text-edit", QT_TRANSLATE_NOOP("SessionType", "Text Edit")};
    case SessionType::TextPatch:
        return {"text-patch", QT_TRANSLATE_NOOP("SessionType", "Text Patch")};
    }
    return {"", ""};
}

} // namespace

const QList<SessionType>& allSessionTypes()
{
    static const QList<SessionType> types{
        SessionType::Home,           SessionType::FolderCompare, SessionType::FolderMerge,
        SessionType::FolderSync,     SessionType::TextCompare,   SessionType::TextMerge,
        SessionType::HexCompare,     SessionType::MediaCompare,  SessionType::PictureCompare,
        SessionType::TableCompare,   SessionType::TextEdit,      SessionType::TextPatch,
    };
    return types;
}

const QList<SessionType>& newSessionTypes()
{
    static const QList<SessionType> types{
        SessionType::FolderCompare, SessionType::FolderMerge, SessionType::FolderSync,
        SessionType::TextCompare,   SessionType::TextMerge,   SessionType::TableCompare,
        SessionType::HexCompare,    SessionType::MediaCompare, SessionType::PictureCompare,
    };
    return types;
}

QString sessionTypeId(SessionType type)
{
    return QString::fromLatin1(typeNames(type).id);
}

QString sessionTypeCaption(SessionType type)
{
    return QCoreApplication::translate("SessionType", typeNames(type).caption);
}

QString sessionTypeIconName(SessionType type)
{
    return QStringLiteral("session-") + sessionTypeId(type);
}

bool isFolderSessionType(SessionType type)
{
    return type == SessionType::FolderCompare || type == SessionType::FolderMerge || type == SessionType::FolderSync;
}

} // namespace chrono_compare
