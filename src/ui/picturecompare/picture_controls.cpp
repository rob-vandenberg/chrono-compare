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

#include "picturecompare/picture_controls.h"

#include "frame/command_icon.h"
#include "picturecompare/picture_pixel_grid.h"
#include "picturecompare/picture_session.h"
#include "settings/scaled_sizes.h"

#include <QGridLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QSlider>
#include <QToolButton>
#include <QVBoxLayout>

#include <cmath>

// --- Version ------------------------------------------------------------
// picture_controls.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

constexpr int zoomSteps = 1000;

QString percentText(double zoom)
{
    const double percent = zoom * 100;
    return QStringLiteral("%1%").arg(percent < 10 ? QString::number(percent, 'f', 1)
                                                  : QString::number(std::lround(percent)));
}

QString pixelText(PicturePixel pixel)
{
    const QString color = QStringLiteral("#%1").arg(pixel & 0xffffff, 6, 16, QLatin1Char('0')).toUpper();
    const QString numbers =
        QStringLiteral("%1, %2, %3").arg(pixelRed(pixel)).arg(pixelGreen(pixel)).arg(pixelBlue(pixel));
    return pixelAlpha(pixel) == 255 ? QStringLiteral("%1\n%2").arg(color, numbers)
                                    : QStringLiteral("%1\n%2, %3").arg(color, numbers).arg(pixelAlpha(pixel));
}

} // namespace

PictureControls::PictureControls(PictureSession& session, PictureViewport& viewport, QWidget* parent)
    : QWidget(parent)
    , m_session(session)
    , m_viewport(viewport)
    , m_offset(new QToolButton)
    , m_zoomText(new QLabel)
    , m_zoom(new QSlider(Qt::Horizontal))
    , m_actualSize(button(QStringLiteral("picture-zoom-actual"), tr("Actual Size")))
    , m_fit(button(QStringLiteral("picture-zoom-fit"), tr("Fit to Window")))
    , m_levelCaption(new QLabel)
    , m_levelText(new QLabel)
    , m_level(new QSlider(Qt::Horizontal))
    , m_shaded(button(QStringLiteral("picture-shading"), tr("Show the brightness of the pictures in the colors")))
    , m_blendToggle(button(QStringLiteral("picture-blend-toggle"), tr("Blend Toggle")))
    , m_place(new QLabel)
{
    m_offset->setAutoRaise(true);
    m_offset->setToolTip(tr("Reset Difference Offset"));
    m_fit->setCheckable(true);
    m_shaded->setCheckable(true);
    m_zoom->setRange(0, zoomSteps);
    m_zoom->setAccessibleName(tr("Zoom"));
    auto* layout = new QVBoxLayout(this);
    setScaledMargins(layout, {8, 8, 8, 8});
    setScaledSpacing(layout, 4);
    const auto addRow = [layout](std::initializer_list<QWidget*> widgets, bool fills) {
        auto* row = new QHBoxLayout;
        for (QWidget* widget : widgets) {
            row->addWidget(widget);
        }
        if (fills) {
            row->addStretch();
        }
        layout->addLayout(row);
    };
    addRow({new QLabel(tr("Offset:")), m_offset}, true);
    addRow({new QLabel(tr("Zoom:")), m_zoomText}, true);
    addRow({m_zoom, m_actualSize, m_fit}, false);
    addRow({m_levelCaption, m_levelText}, true);
    addRow({m_level, m_shaded, m_blendToggle}, false);
    addRow({new QLabel(tr("Pixel details:")), m_place}, true);
    auto* grids = new QGridLayout;
    for (int i = 0; i < 2; ++i) {
        m_grids[i] = new PicturePixelGrid;
        m_pixels[i] = new QLabel;
        m_pixels[i]->setTextInteractionFlags(Qt::TextSelectableByMouse);
        grids->addWidget(m_grids[i], 0, i);
        grids->addWidget(m_pixels[i], 1, i, Qt::AlignTop);
        grids->setColumnStretch(i, 1);
    }
    layout->addLayout(grids);
    layout->addStretch(1);

    connect(m_offset, &QToolButton::clicked, this, [this] { m_session.setOffset({}); });
    connect(m_zoom, &QSlider::valueChanged, this, [this](int value) {
        if (!m_showing) {
            const double least = m_viewport.smallestZoom();
            m_viewport.setZoom(least * std::pow(PictureViewport::largestZoom / least, double(value) / zoomSteps));
        }
    });
    connect(m_actualSize, &QToolButton::clicked, this, [this] { m_viewport.setZoom(1); });
    connect(m_fit, &QToolButton::clicked, this, [this] {
        m_viewport.fit();
        showViewport();
    });
    connect(m_level, &QSlider::valueChanged, this, &PictureControls::setLevel);
    connect(m_shaded, &QToolButton::clicked, this, &PictureControls::shadedToggled);
    connect(m_blendToggle, &QToolButton::clicked, this, &PictureControls::blendToggled);
    connect(&session, &PictureSession::settingsChanged, this, &PictureControls::showSession);
    connect(&session, &PictureSession::picturesChanged, this, &PictureControls::showSession);
    connect(&viewport, &PictureViewport::changed, this, &PictureControls::showViewport);
    showSession();
    showViewport();
    showPlace(std::nullopt);
}

QToolButton* PictureControls::button(const QString& icon, const QString& tip)
{
    auto* button = new QToolButton;
    button->setIcon(artIcon(icon));
    button->setToolTip(tip);
    return button;
}

void PictureControls::setColors(const PictureColors& colors)
{
    for (PicturePixelGrid* grid : m_grids) {
        grid->setBackground(colors.background);
    }
}

void PictureControls::setLevel(int value)
{
    if (m_showing) {
        return;
    }
    PictureSettings settings = m_session.settings();
    (settings.mode == PictureMode::Blend ? settings.blendPercent : settings.tolerance) = value;
    m_session.setSettings(settings);
}

void PictureControls::showSession()
{
    m_showing = true;
    const PictureSettings& settings = m_session.settings();
    const bool isBlend = settings.mode == PictureMode::Blend;
    const bool isTolerance = settings.mode == PictureMode::Tolerance;
    m_offset->setText(QStringLiteral("(%1,%2)").arg(m_session.offset().x()).arg(m_session.offset().y()));
    m_levelCaption->setText(isBlend ? tr("Blend:") : tr("Tolerance:"));
    m_level->setAccessibleName(isBlend ? tr("Blend") : tr("Tolerance"));
    m_level->setRange(0, isBlend ? 100 : 255);
    m_level->setValue(isBlend ? settings.blendPercent : settings.tolerance);
    m_levelText->setText(isBlend ? QStringLiteral("%1%").arg(settings.blendPercent)
                                 : QString::number(settings.tolerance));
    for (QWidget* widget : std::initializer_list<QWidget*>{m_levelCaption, m_levelText, m_level}) {
        widget->setVisible(isBlend || isTolerance);
    }
    m_shaded->setVisible(isTolerance);
    m_shaded->setChecked(m_session.isShaded());
    m_blendToggle->setVisible(isBlend);
    m_showing = false;
    showPlace(m_shown);
}

void PictureControls::showViewport()
{
    m_showing = true;
    const double least = m_viewport.smallestZoom();
    m_zoomText->setText(percentText(m_viewport.zoom()));
    m_zoom->setValue(int(std::lround(zoomSteps * std::log(m_viewport.zoom() / least)
                                     / std::log(PictureViewport::largestZoom / least))));
    m_fit->setChecked(m_viewport.isFitting());
    m_showing = false;
}

void PictureControls::showPlace(std::optional<QPoint> place)
{
    m_shown = place;
    m_place->setText(place ? QStringLiteral("(%1,%2)").arg(place->x()).arg(place->y()) : QString());
    for (const PictureSide side : {PictureSide::Left, PictureSide::Right}) {
        const PicturePixels& pixels = m_session.pixels(side);
        std::optional<QPoint> own;
        if (place) {
            own = *place - m_session.area(side).topLeft();
        }
        m_grids[size_t(side)]->showPixels(pixels, own);
        // Always as high, so that nothing jumps.
        m_pixels[size_t(side)]->setText(own && pixels.contains(own->x(), own->y()) ? pixelText(pixels.at(own->x(), own->y()))
                                                                                  : QStringLiteral("\n"));
    }
}

QString PictureControls::placeText() const
{
    return m_place->text();
}

QString PictureControls::colorText(bool left) const
{
    return m_pixels[left ? 0 : 1]->text();
}

} // namespace chrono_compare
