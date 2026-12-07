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

#include "settings/scaled_sizes.h"

#include "settings/program_scale.h"

#include <QAbstractButton>
#include <QBoxLayout>
#include <QEvent>
#include <QGridLayout>
#include <QHeaderView>
#include <QResizeEvent>
#include <QScreen>
#include <QSpacerItem>
#include <QToolBar>
#include <QWidget>

// --- Version ------------------------------------------------------------
// scaled_sizes.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Initial release
namespace chrono_compare {

namespace {

constexpr double largestPartOfScreen = 0.9;

double factor()
{
    return programScale() / 100.0;
}

QMargins scaledMargins(const QMargins& margins)
{
    return {scaledSize(margins.left()), scaledSize(margins.top()), scaledSize(margins.right()),
            scaledSize(margins.bottom())};
}

// Keeps the size of a window as it would be at 100%.
class WindowSize : public QObject
{
public:
    WindowSize(QWidget* window, const QSize& size)
        : QObject(window)
        , m_window(window)
        , m_atFullSize(size)
    {
        if (size.height() <= 0) {
            m_atFullSize.setHeight(window->sizeHint().height() / factor());
        }
        window->installEventFilter(this);
        whenScaled(this, [this] {
            // After the layout has measured itself in the new scale.
            if (m_window->isVisible()) {
                m_isFitting = true;
                QMetaObject::invokeMethod(this, &WindowSize::fit, Qt::QueuedConnection);
            } else {
                fit();
            }
        });
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Resize && m_window->isVisible() && !m_isFitting && !m_window->isMaximized()
            && static_cast<QResizeEvent*>(event)->size() != m_given) {
            m_atFullSize = QSizeF(static_cast<QResizeEvent*>(event)->size()) / factor();
        }
        return QObject::eventFilter(watched, event);
    }

private:
    void fit()
    {
        m_isFitting = true;
        QSize size = (m_atFullSize * factor()).toSize();
        if (const QScreen* screen = m_window->screen()) {
            size = size.boundedTo(screen->availableGeometry().size() * largestPartOfScreen);
        }
        m_given = size;
        if (!m_window->isMaximized()) {
            m_window->resize(size);
        }
        m_given = m_window->size();
        m_isFitting = false;
    }

    QWidget* m_window;
    QSizeF m_atFullSize;
    QSize m_given{};
    bool m_isFitting = false;
};

// Keeps the width of a column as it would be at 100%.
class SectionWidth : public QObject
{
public:
    SectionWidth(QHeaderView* header, int section, int width)
        : QObject(header)
        , m_header(header)
        , m_section(section)
        , m_atFullSize(width)
    {
        connect(header, &QHeaderView::sectionResized, this, [this](int resized, int, int size) {
            if (resized == m_section && !m_isFitting) {
                m_atFullSize = size / factor();
            }
        });
        whenScaled(this, [this] {
            m_isFitting = true;
            m_header->resizeSection(m_section, scaledSize(m_atFullSize));
            m_isFitting = false;
        });
    }

private:
    QHeaderView* m_header;
    int m_section;
    double m_atFullSize;
    bool m_isFitting = false;
};

} // namespace

void setScaledMargins(QLayout* layout, const QMargins& margins)
{
    whenScaled(layout, [layout, margins] { layout->setContentsMargins(scaledMargins(margins)); });
}

void setScaledMargins(QWidget* widget, const QMargins& margins)
{
    whenScaled(widget, [widget, margins] { widget->setContentsMargins(scaledMargins(margins)); });
}

void setScaledSpacing(QLayout* layout, int spacing)
{
    whenScaled(layout, [layout, spacing] { layout->setSpacing(scaledSize(spacing)); });
}

void addScaledSpacing(QBoxLayout* layout, int size)
{
    auto* spacer = new QSpacerItem(0, 0);
    layout->addSpacerItem(spacer);
    whenScaled(layout, [layout, spacer, size] {
        const bool across = layout->direction() == QBoxLayout::LeftToRight
                            || layout->direction() == QBoxLayout::RightToLeft;
        const int scaled = scaledSize(size);
        spacer->changeSize(across ? scaled : 0, across ? 0 : scaled, across ? QSizePolicy::Fixed : QSizePolicy::Minimum,
                           across ? QSizePolicy::Minimum : QSizePolicy::Fixed);
        layout->invalidate();
    });
}

void setScaledColumnMinimumWidth(QGridLayout* layout, int column, int width)
{
    whenScaled(layout, [layout, column, width] { layout->setColumnMinimumWidth(column, scaledSize(width)); });
}

void setScaledFixedWidth(QWidget* widget, int width)
{
    whenScaled(widget, [widget, width] { widget->setFixedWidth(scaledSize(width)); });
}

void setScaledFixedSize(QWidget* widget, const QSize& size)
{
    whenScaled(widget, [widget, size] { widget->setFixedSize(scaledSize(size.width()), scaledSize(size.height())); });
}

void setScaledMinimumWidth(QWidget* widget, int width)
{
    whenScaled(widget, [widget, width] { widget->setMinimumWidth(scaledSize(width)); });
}

void setScaledMinimumHeight(QWidget* widget, int height)
{
    whenScaled(widget, [widget, height] { widget->setMinimumHeight(scaledSize(height)); });
}

void setScaledMaximumWidth(QWidget* widget, int width)
{
    whenScaled(widget, [widget, width] { widget->setMaximumWidth(scaledSize(width)); });
}

void setScaledIconSize(QAbstractButton* button, int size)
{
    whenScaled(button, [button, size] { button->setIconSize(QSize(scaledSize(size), scaledSize(size))); });
}

void setScaledIconSize(QToolBar* bar, int size)
{
    whenScaled(bar, [bar, size] { bar->setIconSize(QSize(scaledSize(size), scaledSize(size))); });
}

void setScaledWindowSize(QWidget* window, const QSize& size)
{
    new WindowSize(window, size);
}

void setScaledSection(QHeaderView* header, int section, int width)
{
    new SectionWidth(header, section, width);
}

} // namespace chrono_compare
