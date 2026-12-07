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

#include "folders/section_folder_views.h"

#include "folders/folder_colors.h"
#include "folders/folder_compare_view.h"
#include "frame/main_window.h"
#include "frame/window_manager.h"
#include "settings/exact_font.h"
#include "settings/program_scale.h"
#include "settings/settings_section_registry.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QHBoxLayout>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// section_folder_views.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.13: Initial release

namespace chrono_compare {

namespace {

const SettingsSectionRegistrar<FolderViewsSection> registrar(
    QStringLiteral("folder-views"), QT_TRANSLATE_NOOP("SettingsSections", "Colors, Fonts: Folder Views"), 400);

constexpr int swatchSize = 16;
constexpr const char* colorKey = "folder-colors/%1";

QString keyOf(const QString& name)
{
    return QString::fromLatin1(colorKey).arg(name);
}

QIcon swatch(const QColor& color)
{
    QPixmap picture(swatchSize, swatchSize);
    picture.fill(color);
    return picture;
}

} // namespace

FolderViewsSection::FolderViewsSection(const SettingsContext& context)
    : m_windows(context.windows)
    , m_elements(new QListWidget)
    , m_color(new QPushButton(tr("&Color...")))
    , m_standard(new QPushButton(tr("&Standard Color")))
    , m_stripes(new QCheckBox(tr("Use s&tripes")))
    , m_colorFolders(new QCheckBox(tr("Color &folders to reflect content")))
    , m_systemFont(new QCheckBox(tr("&Use system font")))
    , m_chooseFont(new QPushButton(tr("F&ont...")))
{
    addHeading(tr("Colors"));
    auto* area = new QWidget;
    auto* side = new QVBoxLayout;
    side->addWidget(m_color);
    side->addWidget(m_standard);
    side->addStretch();
    auto* layout = new QHBoxLayout(area);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_elements, 1);
    layout->addLayout(side);
    rows()->addWidget(area, 1);
    rows()->addWidget(m_stripes);
    rows()->addWidget(m_colorFolders);
    addSeparator();
    addHeading(tr("Font"));
    rows()->addWidget(m_systemFont);
    addIndented(m_chooseFont);
    connect(m_elements, &QListWidget::currentRowChanged, this, &FolderViewsSection::showCurrent);
    connect(m_elements, &QListWidget::itemActivated, this, &FolderViewsSection::chooseColor);
    connect(m_color, &QPushButton::clicked, this, &FolderViewsSection::chooseColor);
    connect(m_standard, &QPushButton::clicked, this, [this] {
        if (const QListWidgetItem* item = m_elements->currentItem()) {
            m_changed.remove(item->data(Qt::UserRole).toString());
            showElements();
        }
    });
    connect(m_systemFont, &QCheckBox::toggled, m_chooseFont, &QWidget::setDisabled);
    connect(m_chooseFont, &QPushButton::clicked, this, &FolderViewsSection::chooseFont);
    for (const FolderColorElement& element : folderColorElements()) {
        auto* item = new QListWidgetItem(tr(element.caption), m_elements);
        item->setData(Qt::UserRole, QString::fromLatin1(element.name));
    }
    m_elements->setCurrentRow(0);
}

QColor FolderViewsSection::colorOf(const QString& name) const
{
    const auto changed = m_changed.constFind(name);
    if (changed != m_changed.constEnd()) {
        return *changed;
    }
    const FolderColorScheme standard = FolderColorScheme::standard(palette());
    for (const FolderColorElement& element : folderColorElements()) {
        if (name == QLatin1String(element.name)) {
            return standard.*element.color;
        }
    }
    return {};
}

void FolderViewsSection::showElements()
{
    for (int row = 0; row < m_elements->count(); ++row) {
        QListWidgetItem* item = m_elements->item(row);
        item->setIcon(swatch(colorOf(item->data(Qt::UserRole).toString())));
    }
    showCurrent();
}

void FolderViewsSection::showCurrent()
{
    const QListWidgetItem* item = m_elements->currentItem();
    m_color->setEnabled(item != nullptr);
    m_standard->setEnabled(item != nullptr && m_changed.contains(item->data(Qt::UserRole).toString()));
}

void FolderViewsSection::chooseColor()
{
    const QListWidgetItem* item = m_elements->currentItem();
    if (item == nullptr) {
        return;
    }
    const QString name = item->data(Qt::UserRole).toString();
    const QColor color = QColorDialog::getColor(colorOf(name), this, item->text());
    if (color.isValid()) {
        m_changed.insert(name, color);
        showElements();
    }
}

void FolderViewsSection::chooseFont()
{
    if (const std::optional<QFont> font = chrono_compare::chooseFont(this, m_font, tr("Font"))) {
        m_font = *font;
    }
}

void FolderViewsSection::load()
{
    const QSettings& settings = m_windows.settings();
    m_changed.clear();
    for (const FolderColorElement& element : folderColorElements()) {
        const QString name = QString::fromLatin1(element.name);
        if (const QColor color(settings.value(keyOf(name)).toString()); color.isValid()) {
            m_changed.insert(name, color);
        }
    }
    m_stripes->setChecked(settings.value(keyOf(QStringLiteral("use-stripes")), true).toBool());
    m_colorFolders->setChecked(settings.value(keyOf(QStringLiteral("color-folders")), true).toBool());
    const QString font = settings.value(keyOf(QStringLiteral("font"))).toString();
    m_font = programFontAtFullSize();
    if (!font.isEmpty()) {
        m_font.fromString(font);
    }
    m_systemFont->setChecked(font.isEmpty());
    showElements();
}

void FolderViewsSection::apply()
{
    QSettings& settings = m_windows.settings();
    for (const FolderColorElement& element : folderColorElements()) {
        const QString name = QString::fromLatin1(element.name);
        if (m_changed.contains(name)) {
            settings.setValue(keyOf(name), m_changed.value(name).name());
        } else {
            settings.remove(keyOf(name));
        }
    }
    settings.setValue(keyOf(QStringLiteral("use-stripes")), m_stripes->isChecked());
    settings.setValue(keyOf(QStringLiteral("color-folders")), m_colorFolders->isChecked());
    if (m_systemFont->isChecked()) {
        settings.remove(keyOf(QStringLiteral("font")));
    } else {
        settings.setValue(keyOf(QStringLiteral("font")), m_font.toString());
    }
    const QList<MainWindow*> windows = m_windows.windows();
    for (const MainWindow* window : windows) {
        for (SessionView* view : window->views()) {
            if (auto* folders = qobject_cast<FolderCompareView*>(view)) {
                folders->applyScheme();
            }
        }
    }
}

void FolderViewsSection::showDefaults()
{
    m_changed.clear();
    m_stripes->setChecked(true);
    m_colorFolders->setChecked(true);
    m_systemFont->setChecked(true);
    showElements();
}

} // namespace chrono_compare
