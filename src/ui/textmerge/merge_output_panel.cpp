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

#include "textmerge/merge_output_panel.h"

#include "frame/command_icon.h"
#include "settings/scaled_sizes.h"
#include "text/text_pane_status.h"
#include "text/thumbnail_widget.h"

#include <QCloseEvent>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QRadioButton>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// merge_output_panel.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.17: Initial release

namespace chrono_compare {

namespace {

QToolButton* flatButton(const QString& icon, const QString& tip)
{
    auto* button = new QToolButton;
    button->setAutoRaise(true);
    button->setIcon(artIcon(icon));
    button->setToolTip(tip);
    return button;
}

} // namespace

MergeOutputPanel::MergeOutputPanel(TextFileSide& file, TextRowModel& rows, QWidget* parent)
    : QWidget(parent)
    , m_left(new QRadioButton(tr("Left")))
    , m_right(new QRadioButton(tr("Right")))
    , m_other(new QRadioButton(tr("Other:")))
    , m_path(new QComboBox)
    , m_save(flatButton(QStringLiteral("command-save-file"), tr("Save File")))
    , m_thumbnail(new ThumbnailWidget)
    , m_pane(new TextPane(file.document(), &rows))
{
    m_path->setEditable(true);
    m_path->setInsertPolicy(QComboBox::NoInsert);
    m_path->setCompleter(nullptr);
    m_path->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_path->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_path->lineEdit()->setPlaceholderText(tr("Enter a file name here"));
    QToolButton* detach = flatButton(QStringLiteral("command-new-window"), tr("Detached Output Pane"));
    auto* bar = new QHBoxLayout;
    setScaledMargins(bar, {4, 0, 0, 0});
    bar->addWidget(new QLabel(tr("Merge to:")));
    for (QRadioButton* button : {m_left, m_right, m_other}) {
        bar->addWidget(button);
    }
    bar->addWidget(m_path, 1);
    bar->addWidget(m_save);
    bar->addWidget(detach);
    auto* below = new QHBoxLayout;
    below->setSpacing(0);
    below->addWidget(m_thumbnail);
    below->addWidget(m_pane, 1);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(layout, 2);
    layout->addLayout(bar);
    layout->addLayout(below, 1);
    new TextPaneStatus(*m_pane);
    m_pane->setBookmarks(&file.bookmarks());

    connect(m_left, &QRadioButton::clicked, this, [this] { emit targetChosen(Target::Left, {}); });
    connect(m_right, &QRadioButton::clicked, this, [this] { emit targetChosen(Target::Right, {}); });
    const auto chooseOther = [this] { emit targetChosen(Target::Other, m_path->currentText().trimmed()); };
    connect(m_other, &QRadioButton::clicked, this, chooseOther);
    connect(m_path, &QComboBox::activated, this, chooseOther);
    // Also when the field is left, so that what is typed is what is saved to.
    connect(m_path->lineEdit(), &QLineEdit::editingFinished, this, [this, chooseOther] {
        if (m_other->isChecked()) {
            chooseOther();
        }
    });
    connect(m_save, &QToolButton::clicked, this, &MergeOutputPanel::saveClicked);
    connect(detach, &QToolButton::clicked, this, &MergeOutputPanel::detachClicked);
}

void MergeOutputPanel::setHistory(const QStringList& paths)
{
    const QSignalBlocker blocker(m_path);
    const QString text = m_path->currentText();
    m_path->clear();
    m_path->addItems(paths);
    m_path->setCurrentIndex(-1);
    m_path->setEditText(text);
}

void MergeOutputPanel::showTarget(Target target, const QString& path)
{
    (target == Target::Left ? m_left : target == Target::Right ? m_right : m_other)->setChecked(true);
    m_path->setEnabled(target == Target::Other);
    if (m_path->currentText() != path) {
        m_path->setEditText(path);
    }
}

void MergeOutputPanel::setSaveEnabled(bool enabled)
{
    m_save->setEnabled(enabled);
}

void MergeOutputPanel::setTitle(const QString& title)
{
    setWindowTitle(title);
}

void MergeOutputPanel::closeEvent(QCloseEvent* event)
{
    if (isWindow()) {
        // It goes back into the view instead.
        event->ignore();
        emit closed();
        return;
    }
    QWidget::closeEvent(event);
}

} // namespace chrono_compare
