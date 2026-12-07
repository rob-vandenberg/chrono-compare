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

#include "mediacompare/media_settings_tabs.h"

#include "mediacompare/media_names.h"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// media_settings_tabs.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

MediaSettings mediaSettingsOf(const SessionRecord& record)
{
    return MediaSettings::fromJson(QJsonObject::fromVariantMap(record.settings));
}

void storeMediaSettings(SessionRecord& record, const MediaSettings& settings)
{
    record.settings.insert(settings.toJson().toVariantMap());
}

QList<SessionSettingsTab*> createMediaSettingsTabs()
{
    return {new MediaSpecsTab, new MediaImportanceTab};
}

// Specs ---------------------------------------------------------------------

MediaSpecsTab::MediaSpecsTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_left(new QLineEdit)
    , m_right(new QLineEdit)
    , m_description(new QPlainTextEdit)
{
    auto* layout = new QVBoxLayout(this);
    const auto addSide = [&](const QString& caption, QLineEdit* edit) {
        auto* label = new QLabel(caption);
        label->setBuddy(edit);
        auto* button = new QToolButton;
        button->setText(QStringLiteral("..."));
        button->setToolTip(tr("Browse for the file"));
        connect(button, &QToolButton::clicked, this, [this, edit] { browse(edit); });
        auto* row = new QHBoxLayout;
        row->addWidget(edit);
        row->addWidget(button);
        layout->addWidget(label);
        layout->addLayout(row);
    };
    addSide(tr("&Left file:"), m_left);
    addSide(tr("&Right file:"), m_right);
    auto* swap = new QToolButton;
    swap->setText(tr("Swap"));
    swap->setToolTip(tr("Exchanges the left and right files"));
    connect(swap, &QToolButton::clicked, this, [this] {
        const QString left = m_left->text();
        m_left->setText(m_right->text());
        m_right->setText(left);
    });
    layout->addWidget(swap);
    auto* label = new QLabel(tr("D&escription:"));
    label->setBuddy(m_description);
    layout->addWidget(label);
    layout->addWidget(m_description, 1);
    m_description->setTabChangesFocus(true);
}

void MediaSpecsTab::browse(QLineEdit* edit)
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Open File"), edit->text());
    if (!path.isEmpty()) {
        edit->setText(path);
    }
}

void MediaSpecsTab::load(const SessionRecord& record)
{
    m_left->setText(record.paths.value(0));
    m_right->setText(record.paths.value(1));
    m_description->setPlainText(mediaSettingsOf(record).description);
}

void MediaSpecsTab::store(SessionRecord& record) const
{
    MediaSettings settings = mediaSettingsOf(record);
    record.paths = {m_left->text().trimmed(), m_right->text().trimmed()};
    settings.description = m_description->toPlainText();
    storeMediaSettings(record, settings);
}

// Importance ----------------------------------------------------------------

MediaImportanceTab::MediaImportanceTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_fields(new QListWidget)
{
    auto* label = new QLabel(tr("&Important fields:"));
    label->setToolTip(tr("Differences in the other fields are unimportant."));
    label->setBuddy(m_fields);
    auto* all = new QPushButton(tr("&All"));
    auto* none = new QPushButton(tr("&None"));
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(all);
    buttons->addWidget(none);
    buttons->addStretch();
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(label);
    layout->addWidget(m_fields, 1);
    layout->addLayout(buttons);
    connect(all, &QPushButton::clicked, this, [this] { setAll(true); });
    connect(none, &QPushButton::clicked, this, [this] { setAll(false); });
}

void MediaImportanceTab::setAll(bool important)
{
    for (int row = 0; row < m_fields->count(); ++row) {
        m_fields->item(row)->setCheckState(important ? Qt::Checked : Qt::Unchecked);
    }
}

void MediaImportanceTab::load(const SessionRecord& record)
{
    const MediaSettings settings = mediaSettingsOf(record);
    // The known ones, and what was marked in a view.
    QStringList keys = knownMediaKeys();
    for (const QString& key : settings.unimportantFields) {
        if (!keys.contains(key)) {
            keys.append(key);
        }
    }
    m_fields->clear();
    for (const QString& key : std::as_const(keys)) {
        const QString caption = mediaCaption(key);
        auto* item = new QListWidgetItem(key.startsWith(QLatin1String("audio-")) ? tr("Audio: %1").arg(caption)
                                                                                 : caption,
                                         m_fields);
        item->setData(Qt::UserRole, key);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(settings.unimportantFields.contains(key) ? Qt::Unchecked : Qt::Checked);
    }
}

void MediaImportanceTab::store(SessionRecord& record) const
{
    MediaSettings settings = mediaSettingsOf(record);
    settings.unimportantFields.clear();
    for (int row = 0; row < m_fields->count(); ++row) {
        const QListWidgetItem* item = m_fields->item(row);
        if (item->checkState() == Qt::Unchecked) {
            settings.unimportantFields.append(item->data(Qt::UserRole).toString());
        }
    }
    settings.unimportantFields.sort();
    storeMediaSettings(record, settings);
}

} // namespace chrono_compare
