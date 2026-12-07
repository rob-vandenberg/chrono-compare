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

#include "picturecompare/picture_settings_tabs.h"

#include "formats/file_format_library.h"
#include "formats/format_buttons.h"
#include "picturecompare/picture_replacement_dialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

// --- Version ------------------------------------------------------------
// picture_settings_tabs.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

PictureSettings pictureSettingsOf(const SessionRecord& record)
{
    return PictureSettings::fromJson(QJsonObject::fromVariantMap(record.settings));
}

void storePictureSettings(SessionRecord& record, const PictureSettings& settings)
{
    record.settings.insert(settings.toJson().toVariantMap());
}

QList<SessionSettingsTab*> createPictureSettingsTabs()
{
    return {new PictureSpecsTab, new PictureFormatTab, new PictureReplacementsTab};
}

// Specs ---------------------------------------------------------------------

PictureSpecsTab::PictureSpecsTab(QWidget* parent)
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

void PictureSpecsTab::browse(QLineEdit* edit)
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Open File"), edit->text());
    if (!path.isEmpty()) {
        edit->setText(path);
    }
}

void PictureSpecsTab::load(const SessionRecord& record)
{
    m_left->setText(record.paths.value(0));
    m_right->setText(record.paths.value(1));
    m_description->setPlainText(pictureSettingsOf(record).description);
}

void PictureSpecsTab::store(SessionRecord& record) const
{
    PictureSettings settings = pictureSettingsOf(record);
    record.paths = {m_left->text().trimmed(), m_right->text().trimmed()};
    settings.description = m_description->toPlainText();
    storePictureSettings(record, settings);
}

// Format --------------------------------------------------------------------

PictureFormatTab::PictureFormatTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_left(new QComboBox)
    , m_right(new QComboBox)
    , m_same(new QCheckBox(tr("&Same as left file format")))
{
    for (QComboBox* box : {m_left, m_right}) {
        box->addItem(tr("Detected"), QString());
        for (const FileFormat& format : FileFormatLibrary::instance().formats()) {
            if (format.kind == FileFormatKind::Picture && format.enabled) {
                box->addItem(format.name, format.id);
            }
        }
    }
    auto* leftLabel = new QLabel(tr("&Left file format:"));
    leftLabel->setBuddy(m_left);
    auto* rightLabel = new QLabel(tr("&Right file format:"));
    rightLabel->setBuddy(m_right);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(leftLabel);
    layout->addWidget(m_left);
    layout->addWidget(rightLabel);
    layout->addWidget(m_right);
    layout->addWidget(m_same);
    layout->addStretch();
    connect(m_same, &QCheckBox::toggled, m_right, &QWidget::setDisabled);
    m_same->setChecked(true);
}

void PictureFormatTab::load(const SessionRecord& record)
{
    const PictureSettings settings = pictureSettingsOf(record);
    const auto show = [](QComboBox* box, const QString& id) { box->setCurrentIndex(std::max(0, box->findData(id))); };
    show(m_left, settings.leftFormat);
    show(m_right, settings.sameFormat ? settings.leftFormat : settings.rightFormat);
    m_same->setChecked(settings.sameFormat);
}

void PictureFormatTab::store(SessionRecord& record) const
{
    PictureSettings settings = pictureSettingsOf(record);
    settings.leftFormat = m_left->currentData().toString();
    settings.rightFormat = m_right->currentData().toString();
    settings.sameFormat = m_same->isChecked();
    storePictureSettings(record, settings);
}

// Replacements --------------------------------------------------------------

namespace {

void showColor(QTreeWidgetItem* item, int column, PicturePixel color)
{
    const QColor shown = QColor::fromRgb(color | 0xff000000);
    item->setText(column, shown.name());
    item->setBackground(column, shown);
    item->setForeground(column, qGray(shown.rgb()) < 128 ? Qt::white : Qt::black);
}

} // namespace

PictureReplacementsTab::PictureReplacementsTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_list(new QTreeWidget)
    , m_remove(newFormatButton("remove", tr("Remove")))
    , m_edit(newFormatButton("edit", tr("Edit")))
{
    QToolButton* add = newFormatButton("add", tr("New"));
    m_list->setColumnCount(3);
    m_list->setHeaderLabels({tr("Left"), QString(), tr("Right")});
    m_list->setRootIsDecorated(false);
    m_list->header()->setStretchLastSection(false);
    m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_list->header()->setSectionResizeMode(2, QHeaderView::Stretch);
    auto* buttons = new QHBoxLayout;
    for (QToolButton* button : {add, m_remove, m_edit}) {
        buttons->addWidget(button);
    }
    buttons->addStretch();
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_list, 1);
    layout->addLayout(buttons);
    const auto row = [this] { return int(m_list->indexOfTopLevelItem(m_list->currentItem())); };
    connect(add, &QToolButton::clicked, this, [this] { edit(-1); });
    connect(m_edit, &QToolButton::clicked, this, [this, row] { edit(row()); });
    connect(m_list, &QTreeWidget::itemDoubleClicked, this, [this, row] { edit(row()); });
    connect(m_list, &QTreeWidget::currentItemChanged, this, &PictureReplacementsTab::updateButtons);
    connect(m_remove, &QToolButton::clicked, this, [this, row] {
        m_replacements.removeAt(row());
        showItems();
    });
    updateButtons();
}

void PictureReplacementsTab::updateButtons()
{
    m_remove->setEnabled(m_list->currentItem() != nullptr);
    m_edit->setEnabled(m_list->currentItem() != nullptr);
}

void PictureReplacementsTab::showItems()
{
    m_list->clear();
    for (const PictureReplacement& replacement : std::as_const(m_replacements)) {
        const bool fromRight = replacement.side == PictureReplacement::Side::Right;
        auto* item = new QTreeWidgetItem(m_list);
        showColor(item, 0, fromRight ? replacement.replaceWith : replacement.find);
        item->setText(1, replacement.side == PictureReplacement::Side::Either ? QStringLiteral("↔")
                          : fromRight                                         ? QStringLiteral("←")
                                                                              : QStringLiteral("→"));
        showColor(item, 2, fromRight ? replacement.find : replacement.replaceWith);
    }
    updateButtons();
}

void PictureReplacementsTab::edit(int row)
{
    auto* dialog = new PictureReplacementDialog(m_replacements.value(row), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog, row] {
        if (row >= 0 && row < m_replacements.size()) {
            m_replacements[row] = dialog->replacement();
        } else {
            m_replacements.append(dialog->replacement());
        }
        showItems();
    });
    dialog->open();
}

void PictureReplacementsTab::load(const SessionRecord& record)
{
    m_replacements = pictureSettingsOf(record).replacements;
    showItems();
}

void PictureReplacementsTab::store(SessionRecord& record) const
{
    PictureSettings settings = pictureSettingsOf(record);
    settings.replacements = m_replacements;
    storePictureSettings(record, settings);
}

} // namespace chrono_compare
