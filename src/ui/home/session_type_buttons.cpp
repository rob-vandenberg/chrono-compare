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

#include "home/session_type_buttons.h"

#include "frame/command_icon.h"
#include "frame/session_view_registry.h"
#include "home/dropped_urls.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"

#include <QApplication>
#include <QDrag>
#include <QDragEnterEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMimeData>
#include <QMouseEvent>
#include <QSettings>
#include <QVBoxLayout>

#include <algorithm>

// --- Version ------------------------------------------------------------
// session_type_buttons.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.5: Initial release

namespace chrono_compare {

namespace {

constexpr int largeIconSize = 58;
constexpr int cellWidth = 136;
constexpr int cellHeight = 100;
constexpr const char* pagesKey = "home/types-on-second-page";

const QString typeMimeType = QStringLiteral("application/x-chrono-compare-session-type");

const QList<SessionType>& standardSecondPage()
{
    static const QList<SessionType> types{SessionType::TableCompare, SessionType::HexCompare,
                                          SessionType::MediaCompare, SessionType::PictureCompare};
    return types;
}

} // namespace

SessionTypeButton::SessionTypeButton(SessionType type, QWidget* parent)
    : QToolButton(parent)
    , m_type(type)
{
    setIcon(artIcon(sessionTypeIconName(type)));
    setScaledIconSize(this, largeIconSize);
    setText(sessionTypeCaption(type));
    setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    setAutoRaise(true);
    setScaledFixedSize(this, {cellWidth, cellHeight});
    setAcceptDrops(true);
    setEnabled(SessionViewRegistry::instance().isAvailable(type));
}

void SessionTypeButton::mousePressEvent(QMouseEvent* event)
{
    m_pressedAt = event->position().toPoint();
    QToolButton::mousePressEvent(event);
}

void SessionTypeButton::mouseMoveEvent(QMouseEvent* event)
{
    const int distance = (event->position().toPoint() - m_pressedAt).manhattanLength();
    if (!event->buttons().testFlag(Qt::LeftButton) || distance < QApplication::startDragDistance()) {
        QToolButton::mouseMoveEvent(event);
        return;
    }
    setDown(false);
    auto* mimeData = new QMimeData;
    mimeData->setData(typeMimeType, QByteArray::number(static_cast<int>(m_type)));
    auto* drag = new QDrag(this);
    drag->setMimeData(mimeData);
    drag->setPixmap(icon().pixmap(scaledSize(largeIconSize)));
    drag->exec(Qt::MoveAction);
}

void SessionTypeButton::dragEnterEvent(QDragEnterEvent* event)
{
    if (!localPaths(event->mimeData()).isEmpty()) {
        event->setDropAction(Qt::CopyAction);
        event->accept();
    }
}

void SessionTypeButton::dropEvent(QDropEvent* event)
{
    event->setDropAction(Qt::CopyAction);
    event->accept();
    emit pathsDropped(m_type, localPaths(event->mimeData()));
}

SessionPageArrow::SessionPageArrow(const QString& iconName, QWidget* parent)
    : QToolButton(parent)
{
    setIcon(artIcon(iconName));
    setScaledIconSize(this, 40);
    setAutoRaise(true);
    setAcceptDrops(true);
}

void SessionPageArrow::dragEnterEvent(QDragEnterEvent* event)
{
    if (event->mimeData()->hasFormat(typeMimeType)) {
        event->acceptProposedAction();
    }
}

void SessionPageArrow::dropEvent(QDropEvent* event)
{
    event->acceptProposedAction();
    emit typeDropped(static_cast<SessionType>(event->mimeData()->data(typeMimeType).toInt()));
}

SessionTypeButtons::SessionTypeButtons(QSettings& settings, QWidget* parent)
    : QWidget(parent)
    , m_settings(settings)
    , m_area(new QWidget)
    , m_grid(new QGridLayout)
    , m_hint(new QLabel)
    , m_previous(new SessionPageArrow(QStringLiteral("command-page-previous")))
    , m_next(new SessionPageArrow(QStringLiteral("command-page-next")))
{
    m_previous->setToolTip(tr("Previous page"));
    m_next->setToolTip(tr("Next page"));
    m_hint->setAlignment(Qt::AlignCenter);
    m_hint->setWordWrap(true);
    auto* column = new QVBoxLayout(m_area);
    column->addStretch();
    column->addWidget(m_hint);
    addScaledSpacing(column, 16);
    column->addLayout(m_grid);
    column->addStretch(2);
    m_grid->setAlignment(Qt::AlignHCenter);
    setScaledSpacing(m_grid, 6);
    auto* layout = new QHBoxLayout(this);
    layout->addWidget(m_previous);
    layout->addWidget(m_area, 1);
    layout->addWidget(m_next);
    for (QWidget* arrow : {static_cast<QWidget*>(m_previous), static_cast<QWidget*>(m_next)}) {
        QSizePolicy policy = arrow->sizePolicy();
        policy.setRetainSizeWhenHidden(true);
        arrow->setSizePolicy(policy);
    }

    for (const SessionType type : newSessionTypes()) {
        auto* button = new SessionTypeButton(type, m_area);
        m_buttons.insert(type, button);
        connect(button, &QToolButton::clicked, this, [this, type] { emit startRequested(type); });
        connect(button, &SessionTypeButton::pathsDropped, this, &SessionTypeButtons::pathsDropped);
    }
    connect(m_previous, &QToolButton::clicked, this, [this] { showPage(0); });
    connect(m_next, &QToolButton::clicked, this, [this] { showPage(1); });
    connect(m_previous, &SessionPageArrow::typeDropped, this, [this](SessionType type) { moveToPage(type, 0); });
    connect(m_next, &SessionPageArrow::typeDropped, this, [this](SessionType type) { moveToPage(type, 1); });
    setScaledMinimumHeight(this, cellHeight * 2 + 80);
    showPage(0);
    connect(&ProgramScaleNotifier::instance(), &ProgramScaleNotifier::changed, this, &SessionTypeButtons::arrange);
}

QList<SessionType> SessionTypeButtons::typesOf(int page) const
{
    QStringList second;
    for (const SessionType type : standardSecondPage()) {
        second.append(sessionTypeId(type));
    }
    second = m_settings.value(QLatin1String(pagesKey), second).toStringList();
    QList<SessionType> types = newSessionTypes();
    types.removeIf([&](SessionType type) { return second.contains(sessionTypeId(type)) != (page == 1); });
    return types;
}

void SessionTypeButtons::moveToPage(SessionType type, int page)
{
    QStringList second;
    for (const SessionType each : typesOf(1)) {
        if (each != type) {
            second.append(sessionTypeId(each));
        }
    }
    if (page == 1) {
        second.append(sessionTypeId(type));
    }
    m_settings.setValue(QLatin1String(pagesKey), second);
    arrange();
}

void SessionTypeButtons::showPage(int page)
{
    m_page = page;
    m_previous->setVisible(page == 1);
    m_next->setVisible(page == 0);
    m_hint->setText(page == 0 ? tr("Drag folders or files here\nor click a session icon to begin:")
                              : tr("Drag a session icon onto the arrow to move it to the other page."));
    arrange();
}

// As many columns as fit, and then the rows filled evenly.
void SessionTypeButtons::arrange()
{
    for (SessionTypeButton* button : std::as_const(m_buttons)) {
        m_grid->removeWidget(button);
        button->hide();
    }
    const QList<SessionType> types = typesOf(m_page);
    const int count = static_cast<int>(types.size());
    const int fitting = std::max(1, m_area->width() / (scaledSize(cellWidth) + m_grid->spacing()));
    const int rows = (count + fitting - 1) / fitting;
    const int columns = rows == 0 ? 1 : (count + rows - 1) / rows;
    for (int index = 0; index < count; ++index) {
        SessionTypeButton* button = m_buttons.value(types.at(index));
        m_grid->addWidget(button, index / columns, index % columns);
        button->show();
    }
}

void SessionTypeButtons::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    arrange();
}

} // namespace chrono_compare
