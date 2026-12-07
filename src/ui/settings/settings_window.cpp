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


#include "settings/settings_window.h"

#include "frame/window_manager.h"
#include "settings/appearance.h"
#include "settings/settings_section_registry.h"

#include <QDialogButtonBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollArea>
#include <QSettings>
#include <QStackedWidget>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// settings_window.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

constexpr QLatin1StringView sizeKey("settings-window/size-at-full-scale");
constexpr QSize firstSize(800, 580);
constexpr double largestPartOfScreen = 0.9;

} // namespace

SettingsWindow::SettingsWindow(const SettingsContext& context, QWidget* parent)
    : QDialog(parent)
    , m_context(context)
    , m_sidebar(new QListWidget)
    , m_pages(new QStackedWidget)
    , m_message(new QLabel)
{
    setWindowTitle(tr("Settings"));
    for (const SettingsSectionEntry& entry : SettingsSectionRegistry::instance().entries()) {
        SettingsSection* section = entry.create(context);
        section->load();
        auto* area = new QScrollArea;
        area->setWidgetResizable(true);
        area->setFrameShape(QFrame::NoFrame);
        area->setWidget(section);
        m_pages->addWidget(area);
        m_sidebar->addItem(QCoreApplication::translate("SettingsSections", entry.caption));
        m_ids.append(entry.id);
        m_sections.append(section);
    }
    m_sidebar->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    m_sidebar->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_message->setTextFormat(Qt::PlainText);
    m_message->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QPushButton* restore = buttons->addButton(tr("Restore Defaults"), QDialogButtonBox::ResetRole);
    // Return never presses it.
    restore->setAutoDefault(false);

    auto* middle = new QHBoxLayout;
    middle->addWidget(m_sidebar);
    middle->addWidget(m_pages, 1);
    auto* bottom = new QHBoxLayout;
    bottom->addWidget(m_message, 1);
    bottom->addWidget(buttons);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(middle, 1);
    layout->addLayout(bottom);

    connect(m_sidebar, &QListWidget::currentRowChanged, this, [this](int row) {
        m_pages->setCurrentIndex(row);
        m_message->clear();
    });
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsWindow::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &SettingsWindow::reject);
    connect(restore, &QPushButton::clicked, this, &SettingsWindow::restoreDefaults);
    // After every widget has its new font, in whatever order they get it.
    connect(&context.appearance, &Appearance::scaleChanged, this, &SettingsWindow::fitToScale);

    m_sidebar->setCurrentRow(0);
    fitSidebar();
    m_sizeAtFullScale = context.windows.settings().value(sizeKey, QSizeF(firstSize)).toSizeF();
    resizeToScale();
}

void SettingsWindow::showSection(const QString& id)
{
    if (const qsizetype row = m_ids.indexOf(id); row >= 0) {
        m_sidebar->setCurrentRow(static_cast<int>(row));
    }
}

QString SettingsWindow::currentSection() const
{
    return m_ids.value(m_sidebar->currentRow());
}

SettingsSection* SettingsWindow::section(const QString& id) const
{
    return m_sections.value(m_ids.indexOf(id));
}

void SettingsWindow::restoreDefaults()
{
    m_sections.at(m_sidebar->currentRow())->showDefaults();
    m_message->setText(tr("%1: the defaults are shown. OK keeps them.").arg(m_sidebar->currentItem()->text()));
}

void SettingsWindow::accept()
{
    for (SettingsSection* section : std::as_const(m_sections)) {
        section->apply();
    }
    QDialog::accept();
}

void SettingsWindow::reject()
{
    for (SettingsSection* section : std::as_const(m_sections)) {
        section->revert();
    }
    QDialog::reject();
}

void SettingsWindow::done(int result)
{
    m_context.windows.settings().setValue(sizeKey, m_sizeAtFullScale);
    QDialog::done(result);
}

void SettingsWindow::changeEvent(QEvent* event)
{
    QDialog::changeEvent(event);
    if (event->type() == QEvent::FontChange) {
        fitSidebar();
    }
}

// As wide as its longest name.
void SettingsWindow::fitSidebar()
{
    m_sidebar->setFixedWidth(m_sidebar->sizeHintForColumn(0) + 2 * m_sidebar->frameWidth()
                             + 3 * m_sidebar->fontMetrics().horizontalAdvance(QLatin1Char('m')));
}

QSize SettingsWindow::withinScreen(const QSize& size) const
{
    return screen() == nullptr ? size : size.boundedTo(screen()->availableGeometry().size() * largestPartOfScreen);
}

void SettingsWindow::fitToScale()
{
    m_fitting = true;
    QMetaObject::invokeMethod(this, [this] {
        fitSidebar();
        resizeToScale();
        m_fitting = false;
    }, Qt::QueuedConnection);
}

void SettingsWindow::resizeToScale()
{
    // From the person's own size, so that going up and down again ends where it began.
    m_givenSize = withinScreen((m_sizeAtFullScale * m_context.appearance.scale() / 100.0).toSize());
    layout()->activate();
    resize(m_givenSize);
}

void SettingsWindow::resizeEvent(QResizeEvent* event)
{
    QDialog::resizeEvent(event);
    if (isVisible() && !m_fitting && event->size() != m_givenSize) {
        m_sizeAtFullScale = QSizeF(event->size()) * 100.0 / m_context.appearance.scale();
        m_givenSize = {};
    }
}

} // namespace chrono_compare
