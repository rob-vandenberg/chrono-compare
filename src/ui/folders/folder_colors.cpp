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

#include "folders/folder_colors.h"

#include <QSettings>

// --- Version ------------------------------------------------------------
// folder_colors.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: The colors of a merge
// v0.0.13: The colors as a list
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

FolderColorScheme FolderColorScheme::standard(const QPalette& palette)
{
    const bool dark = palette.color(QPalette::Base).lightness() < 128;
    FolderColorScheme colors;
    colors.text = palette.color(QPalette::Text);
    colors.background = palette.color(QPalette::Base);
    const auto pick = [dark](const char* light, const char* darker) { return QColor(QLatin1String(dark ? darker : light)); };
    colors.stripe = pick("#f7f9f9", "#2c2f30");
    colors.folderInfo = pick("#a0a0a0", "#8a8a8a");
    colors.selection = pick("#a6cdf1", "#2f5c86");
    colors.currentLine = pick("#d3e3f2", "#35465a");
    colors.border = pick("#a0a0a0", "#5a5a5a");
    colors.logBackground = pick("#e3e8ee", "#24282c");
    colors.filteredOut = pick("#008080", "#2fb3b3");
    colors.unknown = pick("#808080", "#9a9a9a");
    colors.same = pick("#000000", "#e8e8e8");
    colors.orphan = pick("#6400c8", "#b98cff");
    colors.older = pick("#808080", "#9a9a9a");
    colors.newer = pick("#ff0000", "#ff6b66");
    colors.different = colors.newer;
    colors.leftChange = pick("#009a9a", "#4fd0d0");
    colors.rightChange = pick("#b400cc", "#e07bf0");
    colors.mergeable = pick("#c86400", "#eba04f");
    colors.conflict = pick("#ff0000", "#ff6b66");
    colors.notScanned = pick("#f0d060", "#c9a93a");
    return colors;
}

const QList<FolderColorElement>& folderColorElements()
{
    using Scheme = FolderColorScheme;
    static const QList<FolderColorElement> elements{
        {"text", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Default text"), &Scheme::text},
        {"background", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Background"), &Scheme::background},
        {"folder-info", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Folder info"), &Scheme::folderInfo},
        {"stripe", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Stripes"), &Scheme::stripe},
        {"log-background", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Log panel"),
         &Scheme::logBackground},
        {"selection", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Selection"), &Scheme::selection},
        {"filtered-out", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Filtered out"),
         &Scheme::filteredOut},
        {"unknown", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Unknown"), &Scheme::unknown},
        {"same", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Same"), &Scheme::same},
        {"orphan", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Orphan"), &Scheme::orphan},
        {"older", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Older"), &Scheme::older},
        {"newer", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Newer"), &Scheme::newer},
        {"different", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Different"), &Scheme::different},
        {"left-change", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Left change"), &Scheme::leftChange},
        {"right-change", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Right change"),
         &Scheme::rightChange},
        {"mergeable", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Mergeable"), &Scheme::mergeable},
        {"conflict", QT_TRANSLATE_NOOP("chrono_compare::FolderViewsSection", "Conflict"), &Scheme::conflict},
    };
    return elements;
}

FolderColorScheme FolderColorScheme::load(const QSettings& settings, const QPalette& palette)
{
    FolderColorScheme colors = standard(palette);
    for (const FolderColorElement& element : folderColorElements()) {
        const QColor stored(
            settings.value(QStringLiteral("folder-colors/%1").arg(QLatin1String(element.name))).toString());
        if (stored.isValid()) {
            colors.*element.color = stored;
        }
    }
    colors.useStripes = settings.value(QStringLiteral("folder-colors/use-stripes"), true).toBool();
    colors.colorFolders = settings.value(QStringLiteral("folder-colors/color-folders"), true).toBool();
    return colors;
}

QColor FolderColorScheme::fileColor(const FolderNode& node, Side side, const ViewSettings& view) const
{
    if (node.isExcluded() || node.isExcludedOnlyOn(side)) {
        return filteredOut;
    }
    switch (node.status[view.ignoreUnimportant ? 1 : 0]) {
    case ItemStatus::Same:
    case ItemStatus::Unchanged:
        return same;
    case ItemStatus::LeftNewer:
        return side == Side::Left ? newer : older;
    case ItemStatus::RightNewer:
        return side == Side::Right ? newer : older;
    case ItemStatus::Different:
    case ItemStatus::Error:
        return different;
    case ItemStatus::LeftOrphan:
    case ItemStatus::RightOrphan:
        return orphan;
    case ItemStatus::LeftAdd:
    case ItemStatus::LeftDelete:
    case ItemStatus::LeftChange:
        return leftChange;
    case ItemStatus::RightAdd:
    case ItemStatus::RightDelete:
    case ItemStatus::RightChange:
        return rightChange;
    case ItemStatus::SameChange:
    case ItemStatus::MergeableChange:
        return mergeable;
    case ItemStatus::Conflict:
        return conflict;
    case ItemStatus::Unknown:
        break;
    }
    return unknown;
}

} // namespace chrono_compare
