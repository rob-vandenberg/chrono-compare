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

#include "folders/folder_exclude_dialog.h"

#include "folders/wildcard_pattern.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QRadioButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// folder_exclude_dialog.cpp 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

namespace chrono_compare {

using folders::WildcardPattern;

namespace {

constexpr qsizetype mostShown = 4;

QString shortList(const QStringList& masks)
{
    QString text = masks.mid(0, mostShown).join(QStringLiteral("; "));
    if (masks.size() > mostShown) {
        text += QStringLiteral("; ...");
    }
    // A lone & would mark a letter.
    return text.replace(QLatin1Char('&'), QLatin1String("&&"));
}

} // namespace

QString exactFolderMask(const QString& relativePath)
{
    QStringList parts;
    const QStringList names = relativePath.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    for (const QString& name : names) {
        parts.append(WildcardPattern::escaped(name));
    }
    return QStringLiteral("./") + parts.join(QLatin1Char('/'));
}

FolderExcludeDialog::FolderExcludeDialog(const QStringList& paths, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Exclude"));
    const auto add = [](QStringList& list, const QString& mask) {
        if (!list.contains(mask)) {
            list.append(mask);
        }
    };
    for (const QString& path : paths) {
        const QString name = path.section(QLatin1Char('/'), -1);
        add(m_exact, exactFolderMask(path));
        add(m_names, WildcardPattern::escaped(name));
        if (const qsizetype period = name.lastIndexOf(QLatin1Char('.')); period >= 0 && period + 1 < name.size()) {
            add(m_types, QStringLiteral("*.") + WildcardPattern::escaped(name.mid(period + 1)));
        }
    }
    m_onlyThese = new QRadioButton(tr("&Only the selected files: %1").arg(shortList(paths)));
    m_byName = new QRadioButton(tr("&Every file with this name: %1").arg(shortList(m_names)));
    m_byType = new QRadioButton(tr("Every file of this &type: %1").arg(shortList(m_types)));
    m_byType->setEnabled(!m_types.isEmpty());
    (m_types.isEmpty() ? m_onlyThese : m_byType)->setChecked(true);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Exclude from this session:")));
    layout->addWidget(m_byType);
    layout->addWidget(m_byName);
    layout->addWidget(m_onlyThese);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

QStringList FolderExcludeDialog::masks() const
{
    if (m_byType->isChecked()) {
        return m_types;
    }
    return m_byName->isChecked() ? m_names : m_exact;
}

} // namespace chrono_compare
