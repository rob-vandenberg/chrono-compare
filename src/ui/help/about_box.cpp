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

#include "help/about_box.h"
#include "frame/window_spacing.h"

#include "app_setup.h"
#include "frame/fixed_dialog.h"
#include "frame/translated_texts.h"
#include "update/release_check.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"
#include "update/updater.h"
#include "version.h"

#include <QFile>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

#include <algorithm>
#include <array>

// --- Version ------------------------------------------------------------
// about_box.cpp 0.4.46

// --- Version history ----------------------------------------------------
// v0.4.46: 15 pixels between the icon and the text, 17 between the icon and the licence, as in Chrono IP Scanner
// v0.4.45: 13 pixels between the icon and the licence text, as in Chrono Vault
// v0.4.44: The three lines beside the icon are exactly as high as the icon, as in Chrono Vault
// v0.4.40: Initial release

namespace chrono_compare {

namespace {

const QString geometryKey = QStringLiteral("about/geometry");
// Its first size, in pixels at 100% (the example of the chrono programs).
constexpr int firstWidth = 560;
constexpr int firstHeight = 440;
constexpr int iconSize = 64;
// Measured in Chrono IP Scanner's About box, in pixels at 100%.
constexpr int iconToText = 15;
constexpr int iconToLicence = 17;

// The icon, and beside it the name at the top, the link at the bottom and the copyright exactly in the middle between
// them; the icon stands in the middle of the three lines (as Chrono IP Scanner). Below them the room to the licence.
class Heading : public QWidget
{
public:
    Heading(QLabel* icon, QLabel* name, QLabel* copyright, QLabel* link)
        : m_icon(icon)
        , m_lines{name, copyright, link}
    {
        m_icon->setParent(this);
        for (QLabel* line : m_lines) {
            line->setParent(this);
        }
    }

    QSize sizeHint() const override
    {
        int width = 0;
        for (const QLabel* line : m_lines) {
            width = std::max(width, line->sizeHint().width());
        }
        const int icon = scaledSize(iconSize);
        const int row = rowHeight();
        const int belowIcon = row - iconTop() - icon;
        return {icon + scaledSize(iconToText) + width, row + std::max(0, scaledSize(iconToLicence) - belowIcon)};
    }

    QSize minimumSizeHint() const override { return {0, sizeHint().height()}; }

    void refresh()
    {
        updateGeometry();
        place();
    }

protected:
    bool event(QEvent* event) override
    {
        // A line's words changed (another language): measured and placed again.
        if (event->type() == QEvent::LayoutRequest) {
            updateGeometry();
            place();
        }
        return QWidget::event(event);
    }

    void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        place();
    }

private:
    // The three lines, or the icon when it is taller.
    int rowHeight() const
    {
        int height = 0;
        for (const QLabel* line : m_lines) {
            height += line->sizeHint().height();
        }
        return std::max(height, scaledSize(iconSize));
    }

    int iconTop() const { return (rowHeight() - scaledSize(iconSize)) / 2; }

    void place()
    {
        const int icon = scaledSize(iconSize);
        m_icon->setGeometry(0, iconTop(), icon, icon);
        const int left = icon + scaledSize(iconToText);
        const int lineWidth = std::max(0, width() - left);
        const int nameHeight = m_lines[0]->sizeHint().height();
        const int copyrightHeight = m_lines[1]->sizeHint().height();
        const int linkHeight = m_lines[2]->sizeHint().height();
        const int linkTop = rowHeight() - linkHeight;
        const double middle = (nameHeight / 2.0 + linkTop + linkHeight / 2.0) / 2.0;
        m_lines[0]->setGeometry(left, 0, lineWidth, nameHeight);
        m_lines[1]->setGeometry(left, qRound(middle - copyrightHeight / 2.0), lineWidth, copyrightHeight);
        m_lines[2]->setGeometry(left, linkTop, lineWidth, linkHeight);
    }

    QLabel* m_icon;
    std::array<QLabel*, 3> m_lines;
};

} // namespace

AboutBox::AboutBox(QSettings& settings, Updater& updater, QWidget* parent)
    : QDialog(parent)
    , m_settings(settings)
    , m_updater(updater)
    , m_licence(new QPlainTextEdit)
    , m_check(new QPushButton)
    , m_answer(new QLabel)
{
    // A window with its own frame buttons, as every resizable window.
    setWindowFlags(Qt::Window | Qt::WindowTitleHint | Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint);
    auto* icon = new QLabel;
    whenScaled(icon, [icon] { icon->setPixmap(programIcon().pixmap(scaledSize(iconSize), scaledSize(iconSize))); });
    auto* name = new QLabel(QStringLiteral("Chrono Compare %1").arg(programVersion()));
    QFont large = name->font();
    large.setBold(true);
    large.setPointSizeF(large.pointSizeF() * 1.3);
    name->setFont(large);
    auto* copyright = new QLabel;
    auto* link = new QLabel(QStringLiteral("<a href=\"%1\">%1</a>").arg(repositoryPage.toString()));
    link->setTextFormat(Qt::RichText);
    link->setOpenExternalLinks(true);
    icon->setObjectName(QStringLiteral("program-icon"));
    name->setObjectName(QStringLiteral("name-line"));
    copyright->setObjectName(QStringLiteral("copyright-line"));
    link->setObjectName(QStringLiteral("link-line"));
    auto* heading = new Heading(icon, name, copyright, link);
    // Measured and placed again at every scale.
    whenScaled(heading, [heading] { heading->refresh(); });

    m_licence->setReadOnly(true);
    auto* close = new QPushButton;
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    // It always checks, even when Settings > General says Never.
    connect(m_check, &QPushButton::clicked, &m_updater, &Updater::checkNow);
    connect(&m_updater, &Updater::stateChanged, this, &AboutBox::showAnswer);
    m_answer->setTextFormat(Qt::PlainText);
    m_answer->setWordWrap(true);
    // In the language in use, also after a change while it is open.
    showTranslated(this, [this, copyright, close] {
        setWindowTitle(tr("About Chrono Compare"));
        copyright->setText(tr("Copyright © 2026 Rob Vandenberg"));
        m_licence->setPlainText(licenceText());
        m_check->setText(tr("Check for update"));
        close->setText(tr("Close"));
        showAnswer();
    });
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(m_check);
    buttons->addWidget(m_answer, 1);
    buttons->addWidget(close);

    // The heading holds the room down to the licence text.
    auto* upper = new QVBoxLayout;
    upper->setSpacing(0);
    upper->addWidget(heading);
    upper->addWidget(m_licence, 1);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(upper, 1);
    layout->addLayout(buttons);
    // 12 pixels around, 24 above the buttons.
    applySpacingStandard(layout);
    setScaledWindowSize(this, QSize(firstWidth, firstHeight));
    // Its size and place as it was left; the first time centred on the main window.
    if (!restoreGeometry(m_settings.value(geometryKey).toByteArray())) {
        centreOnMainWindow(this);
    }
}

QString AboutBox::licenceText() const
{
    QFile file(QStringLiteral(":/LICENSE"));
    const QString text = file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
    // The file breaks every line; each paragraph flows here, so it wraps with the window (the owner, 2 December 2026).
    QStringList paragraphs;
    QStringList lines;
    for (const QString& line : text.split(QLatin1Char('\n'))) {
        if (line.trimmed().isEmpty()) {
            if (!lines.isEmpty()) {
                paragraphs.append(lines.join(QLatin1Char(' ')));
                lines.clear();
            }
            continue;
        }
        lines.append(line.trimmed());
    }
    if (!lines.isEmpty()) {
        paragraphs.append(lines.join(QLatin1Char(' ')));
    }
    return tr("Chrono Compare %1: GNU Affero General Public License, version 3").arg(programVersion())
           + QStringLiteral("\n\n") + paragraphs.join(QStringLiteral("\n\n"));
}

void AboutBox::done(int result)
{
    m_settings.setValue(geometryKey, saveGeometry());
    QDialog::done(result);
}

void AboutBox::showAnswer()
{
    using State = Updater::State;
    const State state = m_updater.state();
    m_check->setEnabled(state != State::Checking);
    // A found update is offered in its own box; the box shows the other answers itself.
    const bool own = state == State::Checking || state == State::Current || state == State::Unreachable
                     || state == State::NotInstalled;
    m_answer->setText(own ? m_updater.message() : QString());
}

} // namespace chrono_compare
