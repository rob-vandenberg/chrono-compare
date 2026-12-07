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


#include "settings/scaled_style.h"

#include "frame/command_icon.h"
#include "settings/exact_font.h"
#include "settings/program_scale.h"

#include <QApplication>
#include <QPainter>
#include <QStyleOption>
#include <QToolBar>
#include <QToolButton>
#include <QTransform>
#include <QWidget>

// --- Version ------------------------------------------------------------
// scaled_style.cpp 0.2.34

// --- Version history ----------------------------------------------------
// v0.2.34: The background of menus
// v0.1.24: The arrow of a toolbar that does not fit
// v0.1.23: Exact sizes of text and sharp icons
// v0.1.22: The buttons of a toolbar are at least square
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

// True while the style is asked at 100% - its sizes, where it puts the parts
// of a control, or how it draws one - to be scaled as a whole afterwards.
thread_local bool measuringAtFullSize = false;

// While a control is drawn scaled: the scale of the painter, and the
// font the words are really drawn in, which the control measured itself with.
thread_local double scaledFactor = 1.0;
thread_local QFont* scaledWords = nullptr;
thread_local QTransform scaledMapping;

// The least height Qt gives the line of words in a dropdown or a field.
constexpr int leastLineHeight = 14;

// How many parts of a tab are rounded: its ends, its icon and its button.
constexpr int roundedParts = 3;

double scaleFactor()
{
    return programScale() / 100.0;
}

QRect scaledRect(const QRect& rect, double factor)
{
    return QRectF(rect.x() * factor, rect.y() * factor, rect.width() * factor, rect.height() * factor)
        .toAlignedRect();
}

QRect atFullSizeRect(const QRect& rect, double factor)
{
    return QRectF(rect.x() / factor, rect.y() / factor, rect.width() / factor, rect.height() / factor)
        .toAlignedRect();
}

QFont atFullSizeFont(const QFont& font, double factor)
{
    return exactFont(font, exactPixelSize(font) / factor);
}

// The style is asked as though the program stood at 100%: the option it
// is given is made the size it would have at 100% - its rectangle, its
// words and its icons - and every size the style looks up is its own,
// unscaled. Everything is put back as it was when this ends. The option is
// the caller's own, made for this one call.
class AsAtFullSize
{
public:
    AsAtFullSize(const QStyleOption* option, double factor, const QWidget* widget)
        : m_option(const_cast<QStyleOption*>(option))
    {
        measuringAtFullSize = true;
        if (m_option == nullptr) {
            return;
        }
        m_rect = m_option->rect;
        m_metrics = m_option->fontMetrics;
        m_option->rect = atFullSizeRect(m_rect, factor);
        m_option->fontMetrics = QFontMetrics(
            atFullSizeFont(widget != nullptr ? widget->font() : QApplication::font(), factor));
        if (auto* button = qstyleoption_cast<QStyleOptionButton*>(m_option)) {
            m_icon = &button->iconSize;
        } else if (auto* box = qstyleoption_cast<QStyleOptionComboBox*>(m_option)) {
            m_icon = &box->iconSize;
        } else if (auto* tool = qstyleoption_cast<QStyleOptionToolButton*>(m_option)) {
            m_icon = &tool->iconSize;
        } else if (auto* tab = qstyleoption_cast<QStyleOptionTab*>(m_option)) {
            m_icon = &tab->iconSize;
            m_tab = tab;
            m_leftButtonWas = tab->leftButtonSize;
            m_rightButtonWas = tab->rightButtonSize;
            tab->leftButtonSize = (QSizeF(m_leftButtonWas) / factor).toSize();
            tab->rightButtonSize = (QSizeF(m_rightButtonWas) / factor).toSize();
        }
        if (m_icon != nullptr) {
            m_iconWas = *m_icon;
            *m_icon = (QSizeF(m_iconWas) / factor).toSize();
        }
    }

    ~AsAtFullSize()
    {
        measuringAtFullSize = false;
        if (m_option == nullptr) {
            return;
        }
        m_option->rect = m_rect;
        m_option->fontMetrics = m_metrics;
        if (m_icon != nullptr) {
            *m_icon = m_iconWas;
        }
        if (m_tab != nullptr) {
            m_tab->leftButtonSize = m_leftButtonWas;
            m_tab->rightButtonSize = m_rightButtonWas;
        }
    }

    AsAtFullSize(const AsAtFullSize&) = delete;
    AsAtFullSize& operator=(const AsAtFullSize&) = delete;

    // The rectangle as it really is, and as the style is told it is at 100%.
    QRect real() const { return m_rect; }
    QRect atFullSize() const { return m_option != nullptr ? m_option->rect : QRect(); }

private:
    QStyleOption* m_option;
    QRect m_rect;
    QFontMetrics m_metrics{QFont()};
    QSize* m_icon = nullptr;
    QSize m_iconWas;
    QStyleOptionTab* m_tab = nullptr;
    QSize m_leftButtonWas;
    QSize m_rightButtonWas;
};

// The style draws the control at its 100% size
// into a painter enlarged or reduced by the scale, so every line, arrow,
// circle and gap of it is as large as the program draws itself, and keeps
// its shape. The words in it are drawn at their 100% size into that painter,
// so they come out at the size of the words around them.
class DrawnScaled
{
public:
    DrawnScaled(const QStyleOption* option, QPainter* painter, double factor, const QWidget* widget)
        : m_atFullSize(option, factor, widget)
        , m_painter(painter)
    {
        if (m_painter == nullptr) {
            return;
        }
        m_words = m_painter->font();
        m_wordsWere = scaledWords;
        m_factorWas = scaledFactor;
        m_mappingWas = scaledMapping;

        // The 100% rectangle is laid exactly onto the real one, across
        // and down each by its own measure: by the bare percentage, the
        // rounding of the 100% rectangle drew a control a pixel or more
        // larger than its place, and its right and bottom edge were cut off.
        QTransform mapping = QTransform::fromScale(factor, factor);
        const QRect real = m_atFullSize.real();
        const QRect atFullSize = m_atFullSize.atFullSize();
        if (atFullSize.width() > 0 && atFullSize.height() > 0) {
            const double across = static_cast<double>(real.width()) / atFullSize.width();
            const double down = static_cast<double>(real.height()) / atFullSize.height();
            mapping = QTransform(across, 0, 0, down, real.x() - atFullSize.x() * across,
                                 real.y() - atFullSize.y() * down);
        }
        scaledWords = &m_words;
        scaledFactor = factor;
        scaledMapping = mapping;
        m_painter->save();
        m_painter->setTransform(mapping, true);
        m_painter->setRenderHint(QPainter::SmoothPixmapTransform);
        m_painter->setFont(atFullSizeFont(m_words, factor));
    }

    ~DrawnScaled()
    {
        if (m_painter == nullptr) {
            return;
        }
        m_painter->restore();
        scaledWords = m_wordsWere;
        scaledFactor = m_factorWas;
        scaledMapping = m_mappingWas;
    }

    DrawnScaled(const DrawnScaled&) = delete;
    DrawnScaled& operator=(const DrawnScaled&) = delete;

private:
    AsAtFullSize m_atFullSize;
    QPainter* m_painter;
    QFont m_words;
    QFont* m_wordsWere = nullptr;
    double m_factorWas = 1.0;
    QTransform m_mappingWas;
};

// Rows of lists and menus are the exception: Qt works out and draws them
// from the words and the sizes of this style, which are already as large as
// the program draws them, and they carry a font of their own that would
// be reduced a second time.
bool isDrawnDirectly(QStyle::PrimitiveElement element)
{
    switch (element) {
    // Tick boxes and round buttons are drawn at their scaled size
    // directly: drawn at 100% into a reduced painter their one-pixel
    // outlines became half a pixel and faded out.
    case QStyle::PE_IndicatorCheckBox:
    case QStyle::PE_IndicatorRadioButton:
    case QStyle::PE_IndicatorItemViewItemCheck:
    case QStyle::PE_FrameFocusRect:
    case QStyle::PE_PanelItemViewItem:
    case QStyle::PE_PanelItemViewRow:
    case QStyle::PE_PanelMenu:
    case QStyle::PE_FrameMenu:
    case QStyle::PE_PanelMenuBar:
        return true;
    default:
        return false;
    }
}

bool isDrawnDirectly(QStyle::ControlElement element)
{
    switch (element) {
    case QStyle::CE_CheckBox:
    case QStyle::CE_CheckBoxLabel:
    case QStyle::CE_RadioButton:
    case QStyle::CE_RadioButtonLabel:
    case QStyle::CE_ItemViewItem:
    case QStyle::CE_MenuItem:
    case QStyle::CE_MenuBarItem:
    case QStyle::CE_MenuBarEmptyArea:
    case QStyle::CE_MenuEmptyArea:
    case QStyle::CE_MenuScroller:
    case QStyle::CE_MenuTearoff:
        return true;
    default:
        return false;
    }
}

bool isMeasuredDirectly(QStyle::ContentsType type)
{
    switch (type) {
    case QStyle::CT_ItemViewItem:
    case QStyle::CT_Menu:
    case QStyle::CT_MenuItem:
    case QStyle::CT_MenuBar:
    case QStyle::CT_MenuBarItem:
        return true;
    default:
        return false;
    }
}

bool isPlacedDirectly(QStyle::SubElement element)
{
    switch (element) {
    case QStyle::SE_ItemViewItemCheckIndicator:
    case QStyle::SE_ItemViewItemDecoration:
    case QStyle::SE_ItemViewItemText:
    case QStyle::SE_ItemViewItemFocusRect:
        return true;
    default:
        return false;
    }
}

} // namespace

namespace {

// Fusion outlines boxes darker than the window, which cannot be seen on a dark one.
void outlineIndicator(QStyle::PrimitiveElement element, const QStyleOption& option, QPainter& painter)
{
    const bool round = element == QStyle::PE_IndicatorRadioButton;
    if ((!round && element != QStyle::PE_IndicatorCheckBox && element != QStyle::PE_IndicatorItemViewItemCheck)
        || option.palette.window().color().lightness() > 127) {
        return;
    }
    QColor color = option.palette.text().color();
    color.setAlphaF((option.state & QStyle::State_Enabled) != 0 ? 0.5F : 0.25F);
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(color);
    const QRectF outline = QRectF(option.rect).adjusted(0.5, 0.5, -0.5, -0.5);
    if (round) {
        painter.drawEllipse(outline);
    } else {
        painter.drawRoundedRect(outline, 2, 2);
    }
    painter.restore();
}

} // namespace

namespace {

// A button of a toolbar's own, not the one that shows what does not fit.
bool isToolbarButton(const QWidget* widget)
{
    return qobject_cast<const QToolButton*>(widget) != nullptr
           && qobject_cast<const QToolBar*>(widget->parentWidget()) != nullptr
           && widget->objectName() != QLatin1String("qt_toolbar_ext_button");
}

} // namespace

bool isMeasuringAtFullSize()
{
    return measuringAtFullSize;
}

double drawnScale()
{
    return scaledWords == nullptr ? 1.0 : scaledFactor;
}

ScaledStyle::ScaledStyle(QStyle* underneath)
    : QProxyStyle(underneath)
{
}

void ScaledStyle::setMenuBackground(const QColor& color)
{
    m_menuBackground = color;
}

int ScaledStyle::pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const
{
    // Every metric of a style is a size in pixels, and every one of them is
    // drawn larger or smaller with the program.
    // It is asked unscaled, because the style works out some from others, which would be scaled twice.
    if (measuringAtFullSize) {
        return QProxyStyle::pixelMetric(metric, option, widget);
    }
    measuringAtFullSize = true;
    const int atFullSize = QProxyStyle::pixelMetric(metric, option, widget);
    measuringAtFullSize = false;
    return scaledSize(atFullSize);
}

int ScaledStyle::layoutSpacing(QSizePolicy::ControlType first, QSizePolicy::ControlType second,
                               Qt::Orientation orientation, const QStyleOption* option,
                               const QWidget* widget) const
{
    return scaledSize(QProxyStyle::layoutSpacing(first, second, orientation, option, widget));
}

QSize ScaledStyle::sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& contents,
                                    const QWidget* widget) const
{
    const QSize size = scaledSizeFromContents(type, option, contents, widget);
    const auto* button = qstyleoption_cast<const QStyleOptionToolButton*>(option);
    if (type != CT_ToolButton || button == nullptr || !isToolbarButton(widget)) {
        return size;
    }
    // At least a square; the arrow of a button with a menu of its own comes on top of it.
    const bool hasArrow = (button->features & QStyleOptionToolButton::MenuButtonPopup) != 0;
    const int arrow = hasArrow ? pixelMetric(PM_MenuButtonIndicator, option, widget) : 0;
    return {qMax(size.width(), size.height() + arrow), size.height()};
}

QSize ScaledStyle::scaledSizeFromContents(ContentsType type, const QStyleOption* option, const QSize& contents,
                                          const QWidget* widget) const
{
    // A control is its words - already as large as the program draws them
    // - plus the room the style puts around them, part of it fixed in the
    // style itself. That room is measured at 100% and scaled as a whole, in
    // both directions.
    if (programScale() == 100 || measuringAtFullSize || isMeasuredDirectly(type)) {
        return QProxyStyle::sizeFromContents(type, option, contents, widget);
    }

    // Qt holds the line of words in a dropdown or a field at least 14
    // pixels high, a height made for 100%, so that least height is scaled
    // with the words. A number box is a field inside, and its field has
    // already been measured this way.
    QSize inside = contents;
    if (widget != nullptr && (type == CT_ComboBox || type == CT_LineEdit)) {
        const int words = widget->fontMetrics().height();
        if (words < leastLineHeight) {
            inside.rheight() -= leastLineHeight - qMax(words, scaledSize(leastLineHeight));
        }
    }

    QSize atFullSize;
    {
        const AsAtFullSize asked(option, scaleFactor(), widget);
        atFullSize = QProxyStyle::sizeFromContents(type, option, inside, widget);
    }
    if (!atFullSize.isValid()) {
        return atFullSize;
    }

    // A side the style makes smaller than its contents is the style's own
    // business and is left as it says.
    QSize around = atFullSize - inside;
    if (type == CT_TabBarTab) {
        // Its text, icon and buttons are placed one after the other at 100%, each rounded there.
        around.rwidth() += scaledSize(roundedParts);
    }
    return QSize(around.width() > 0 ? inside.width() + scaledSize(around.width()) : atFullSize.width(),
                 around.height() > 0 ? inside.height() + scaledSize(around.height()) : atFullSize.height());
}

QRect ScaledStyle::subControlRect(ComplexControl control, const QStyleOptionComplex* option, SubControl part,
                                  const QWidget* widget) const
{
    // Where the style puts the parts of a control - the arrow of a
    // dropdown, the buttons of a number box, the handle of a slider - is
    // asked at 100% and scaled, so it matches what is drawn.
    const double factor = scaleFactor();
    if (factor == 1.0 || measuringAtFullSize) {
        return QProxyStyle::subControlRect(control, option, part, widget);
    }
    QRect atFullSize;
    {
        const AsAtFullSize asked(option, factor, widget);
        atFullSize = QProxyStyle::subControlRect(control, option, part, widget);
    }
    return scaledRect(atFullSize, factor);
}

QRect ScaledStyle::subElementRect(SubElement element, const QStyleOption* option, const QWidget* widget) const
{
    const double factor = scaleFactor();
    if (factor == 1.0 || measuringAtFullSize || isPlacedDirectly(element)) {
        return QProxyStyle::subElementRect(element, option, widget);
    }
    QRect atFullSize;
    {
        const AsAtFullSize asked(option, factor, widget);
        atFullSize = QProxyStyle::subElementRect(element, option, widget);
    }
    return scaledRect(atFullSize, factor);
}

QStyle::SubControl ScaledStyle::hitTestComplexControl(ComplexControl control, const QStyleOptionComplex* option,
                                                      const QPoint& position, const QWidget* widget) const
{
    const double factor = scaleFactor();
    if (factor == 1.0 || measuringAtFullSize) {
        return QProxyStyle::hitTestComplexControl(control, option, position, widget);
    }
    const AsAtFullSize asked(option, factor, widget);
    return QProxyStyle::hitTestComplexControl(control, option, (QPointF(position) / factor).toPoint(), widget);
}

void ScaledStyle::drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter,
                                const QWidget* widget) const
{
    const double factor = scaleFactor();
    if (factor == 1.0 || measuringAtFullSize || isDrawnDirectly(element)) {
        QProxyStyle::drawPrimitive(element, option, painter, widget);
        outlineIndicator(element, *option, *painter);
        // The style underneath fills the whole menu here, inside an outline of one pixel; the items draw no
        // background of their own.
        if (element == PE_PanelMenu && m_menuBackground.isValid()) {
            painter->fillRect(option->rect.adjusted(1, 1, -1, -1), m_menuBackground);
        }
        return;
    }
    const DrawnScaled scaled(option, painter, factor, widget);
    QProxyStyle::drawPrimitive(element, option, painter, widget);
}

void ScaledStyle::drawControl(ControlElement element, const QStyleOption* option, QPainter* painter,
                              const QWidget* widget) const
{
    const double factor = scaleFactor();
    if (factor == 1.0 || measuringAtFullSize || isDrawnDirectly(element)) {
        QProxyStyle::drawControl(element, option, painter, widget);
        return;
    }
    const DrawnScaled scaled(option, painter, factor, widget);
    QProxyStyle::drawControl(element, option, painter, widget);
}

void ScaledStyle::drawComplexControl(ComplexControl control, const QStyleOptionComplex* option, QPainter* painter,
                                     const QWidget* widget) const
{
    // A group box is drawn at its scaled parts directly: the tick box in
    // its title would otherwise fade out like any one-pixel outline in a
    // reduced painter. Its frame is a line, its title words, and both are
    // as large as the program draws them already.
    const double factor = scaleFactor();
    if (factor == 1.0 || measuringAtFullSize || control == CC_GroupBox) {
        QProxyStyle::drawComplexControl(control, option, painter, widget);
        return;
    }
    const DrawnScaled scaled(option, painter, factor, widget);
    QProxyStyle::drawComplexControl(control, option, painter, widget);
}

QIcon ScaledStyle::standardIcon(StandardPixmap icon, const QStyleOption* option, const QWidget* widget) const
{
    // Qt's own is black in both themes.
    if (icon == SP_ToolBarHorizontalExtensionButton) {
        return artIcon(QStringLiteral("toolbar-more"));
    }
    return QProxyStyle::standardIcon(icon, option, widget);
}

void ScaledStyle::drawItemText(QPainter* painter, const QRect& rect, int alignment, const QPalette& palette,
                               bool enabled, const QString& text, QPalette::ColorRole textRole) const
{
    // The words in a control drawn scaled are drawn in the font the
    // control measured itself with, at their real size and not reduced:
    // words drawn at 100% and reduced came out a little wider than the same
    // words in the smaller font, and the end of them was cut off.
    if (scaledWords == nullptr || painter == nullptr || scaledFactor == 1.0) {
        QProxyStyle::drawItemText(painter, rect, alignment, palette, enabled, text, textRole);
        return;
    }
    QFont* words = scaledWords;
    const QTransform mapping = scaledMapping;
    scaledWords = nullptr;
    // The copier laid the painter over the control on top of what it was;
    // that alone is taken off again, and the place of the words is laid
    // over the control instead.
    painter->save();
    painter->setTransform(mapping.inverted() * painter->transform());
    painter->setFont(*words);
    QProxyStyle::drawItemText(painter, mapping.mapRect(rect), alignment, palette, enabled, text, textRole);
    painter->restore();
    scaledWords = words;
}

} // namespace chrono_compare
