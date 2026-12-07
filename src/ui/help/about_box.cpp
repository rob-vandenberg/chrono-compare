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
#include "help/about_colors.h"
#include "help/licence_scroll_bar.h"
#include "help/licence_text.h"

#include "app_setup.h"
#include "frame/fixed_dialog.h"
#include "frame/translated_texts.h"
#include "update/release_check.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"
#include "update/updater.h"
#include "version.h"

#include <QApplication>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QIcon>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QScrollBar>
#include <QVBoxLayout>
#include <QtConcurrent>

#include <algorithm>
#include <array>

// --- Version ------------------------------------------------------------
// about_box.cpp 0.4.50

// --- Version history ----------------------------------------------------
// v0.4.50: As the changed section 6: 11 pt, the buttons exactly 150 and 100 wide, the answer 16 after Check for update
//          in 360 pixels that wrap
// v0.4.49: 12 pixels between the buttons and the update check's answer (the owner)
// v0.4.48: Check for update at least 150 pixels wide, Close at least 100 (the owner)
// v0.4.47: As section 6 of the application requirements: sizes, colours of both themes, a scroll bar beside the
//          licence, the licence file the package installs, the focus on the licence
// v0.4.46: 15 pixels between the icon and the text, 17 between the icon and the licence, as in Chrono IP Scanner
// v0.4.45: 13 pixels between the icon and the licence text, as in Chrono Vault
// v0.4.44: The three lines beside the icon are exactly as high as the icon, as in Chrono Vault
// v0.4.40: Initial release

namespace chrono_compare {

namespace {

const QString geometryKey = QStringLiteral("about/geometry");
// Pixels at 100% (the application requirements, 6.1); they follow the UI scale.
constexpr int margin = 18;
constexpr int iconSize = 80;
constexpr int iconToText = 18;
constexpr int iconToLicence = 18;
constexpr int licenceWidth = 629;
constexpr int licenceHeight = 302;
constexpr int licenceToScrollBar = 6;
constexpr int scrollBarWidth = 18;
constexpr int insideLicence = 12;
constexpr int licenceToButtons = 24;
constexpr int buttonHeight = 36;
constexpr int buttonPadding = 12;
// The owner, 7 December 2026; a longer label (a translation) makes a button wider.
constexpr int checkWidth = 150;
constexpr int closeWidth = 100;
constexpr int buttonToAnswer = 16;
constexpr int answerWidth = 360;
// The whole window's font, at 100%.
constexpr double fontPoints = 11.0;
// 18 + 629 + 6 + 18 + 18 wide, 18 + 80 + 18 + 302 + 24 + 36 + 18 high.
constexpr int contentWidth = margin + licenceWidth + licenceToScrollBar + scrollBarWidth + margin;
constexpr int contentHeight = margin + iconSize + iconToLicence + licenceHeight + licenceToButtons + buttonHeight + margin;
constexpr double nameSize = 1.4;

// The name at the top of the icon, the link at its bottom, the copyright exactly halfway between them.
class Heading : public QWidget
{
public:
    Heading(QLabel* name, QLabel* copyright, QLabel* link)
        : m_lines{name, copyright, link}
    {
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
        return {width, scaledSize(iconSize)};
    }

    QSize minimumSizeHint() const override { return {0, scaledSize(iconSize)}; }

    void refresh()
    {
        updateGeometry();
        place();
    }

protected:
    bool event(QEvent* event) override
    {
        // A line's words or font changed: measured and placed again.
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
    void place()
    {
        const int nameHeight = m_lines[0]->sizeHint().height();
        const int copyrightHeight = m_lines[1]->sizeHint().height();
        const int linkHeight = m_lines[2]->sizeHint().height();
        const int linkTop = height() - linkHeight;
        const double middle = (nameHeight / 2.0 + linkTop + linkHeight / 2.0) / 2.0;
        m_lines[0]->setGeometry(0, 0, width(), nameHeight);
        m_lines[1]->setGeometry(0, qRound(middle - copyrightHeight / 2.0), width(), copyrightHeight);
        m_lines[2]->setGeometry(0, linkTop, width(), linkHeight);
    }

    std::array<QLabel*, 3> m_lines;
};

// The licence text: read only, scrolled from the keyboard as the application requirements say.
class LicenceView : public QPlainTextEdit
{
protected:
    void keyPressEvent(QKeyEvent* event) override
    {
        QScrollBar* bar = verticalScrollBar();
        // With Shift or Ctrl the keys keep their usual meaning.
        if (event->modifiers() != Qt::NoModifier && event->modifiers() != Qt::KeypadModifier) {
            QPlainTextEdit::keyPressEvent(event);
            return;
        }
        switch (event->key()) {
        case Qt::Key_Up:
            bar->setValue(bar->value() - bar->singleStep());
            return;
        case Qt::Key_Down:
            bar->setValue(bar->value() + bar->singleStep());
            return;
        case Qt::Key_PageUp:
            bar->setValue(bar->value() - bar->pageStep());
            return;
        case Qt::Key_PageDown:
            bar->setValue(bar->value() + bar->pageStep());
            return;
        // The text is laid out as it is reached: the cursor goes there, so the very end is shown.
        case Qt::Key_Home:
            moveCursor(QTextCursor::Start);
            bar->setValue(bar->minimum());
            return;
        case Qt::Key_End:
            moveCursor(QTextCursor::End);
            ensureCursorVisible();
            bar->setValue(bar->maximum());
            return;
        default:
            QPlainTextEdit::keyPressEvent(event);
        }
    }
};

bool darkTheme()
{
    return QApplication::palette().color(QPalette::Window).lightness() < 128;
}

} // namespace

AboutBox::AboutBox(QSettings& settings, Updater& updater, QWidget* parent)
    : QDialog(parent)
    , m_settings(settings)
    , m_updater(updater)
    , m_licence(new LicenceView)
    , m_close(new QPushButton)
    , m_check(new QPushButton)
    , m_answer(new QLabel)
{
    // A window with its own frame buttons, as every resizable window.
    setWindowFlags(Qt::Window | Qt::WindowTitleHint | Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint);
    setObjectName(QStringLiteral("about-box"));
    auto* icon = new QLabel;
    whenScaled(icon, [icon] {
        icon->setFixedSize(scaledSize(iconSize), scaledSize(iconSize));
        icon->setPixmap(programIcon().pixmap(scaledSize(iconSize), scaledSize(iconSize)));
    });
    auto* name = new QLabel(QStringLiteral("Chrono Compare %1").arg(programVersion()));
    auto* copyright = new QLabel;
    m_link = new QLabel;
    m_link->setTextFormat(Qt::RichText);
    m_link->setOpenExternalLinks(true);
    icon->setObjectName(QStringLiteral("program-icon"));
    name->setObjectName(QStringLiteral("name-line"));
    copyright->setObjectName(QStringLiteral("copyright-line"));
    m_link->setObjectName(QStringLiteral("link-line"));
    auto* heading = new Heading(name, copyright, m_link);
    auto* top = new QHBoxLayout;
    top->setContentsMargins(0, 0, 0, 0);
    top->addWidget(icon, 0, Qt::AlignTop);
    top->addWidget(heading, 1, Qt::AlignTop);

    m_licence->setObjectName(QStringLiteral("licence"));
    m_licence->setReadOnly(true);
    m_licence->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_licence->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scrollBar = new LicenceScrollBar(m_licence->verticalScrollBar());
    m_scrollBar->setObjectName(QStringLiteral("licence-scroll-bar"));
    auto* licenceRow = new QHBoxLayout;
    licenceRow->setContentsMargins(0, 0, 0, 0);
    licenceRow->addWidget(m_licence, 1);
    licenceRow->addWidget(m_scrollBar);

    connect(m_close, &QPushButton::clicked, this, &QDialog::accept);
    m_close->setDefault(true);
    m_check->setAutoDefault(false);
    // It always checks, even when Settings > General says Never.
    connect(m_check, &QPushButton::clicked, &m_updater, &Updater::checkNow);
    connect(&m_updater, &Updater::stateChanged, this, &AboutBox::showAnswer);
    m_answer->setTextFormat(Qt::PlainText);
    m_answer->setWordWrap(true);
    // In the language in use, also after a change while it is open.
    showTranslated(this, [this, copyright] {
        setWindowTitle(tr("About Chrono Compare"));
        copyright->setText(tr("Copyright © 2026 Rob Vandenberg"));
        m_check->setText(tr("Check for update"));
        m_close->setText(tr("Close"));
        showAnswer();
    });
    auto* buttons = new QHBoxLayout;
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->addWidget(m_check);
    buttons->addWidget(m_answer);
    buttons->addStretch(1);
    buttons->addWidget(m_close);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addLayout(licenceRow, 1);
    layout->addLayout(buttons);
    whenScaled(this, [this, layout, top, licenceRow, heading, name, buttons] {
        buttons->setSpacing(scaledSize(buttonToAnswer));
        const int edge = scaledSize(margin);
        layout->setContentsMargins(edge, edge, edge, edge);
        top->setSpacing(scaledSize(iconToText));
        licenceRow->setSpacing(scaledSize(licenceToScrollBar));
        // The space under the icon row and the space above the buttons differ: each is its own.
        layout->setSpacing(0);
        top->setContentsMargins(0, 0, 0, scaledSize(iconToLicence));
        licenceRow->setContentsMargins(0, 0, 0, scaledSize(licenceToButtons));
        m_licence->setMinimumSize(scaledSize(licenceWidth), scaledSize(licenceHeight));
        m_licence->document()->setDocumentMargin(scaledSize(insideLicence));
        m_scrollBar->setFixedWidth(scaledSize(scrollBarWidth));
        m_check->setFixedHeight(scaledSize(buttonHeight));
        m_close->setFixedHeight(scaledSize(buttonHeight));
        m_check->setFixedWidth(scaledSize(checkWidth));
        m_close->setFixedWidth(scaledSize(closeWidth));
        m_answer->setFixedWidth(scaledSize(answerWidth));
        setMinimumSize(scaledSize(contentWidth), scaledSize(contentHeight));
        // 11 pt and the name bold at 1.4 times that, following the UI scale.
        QFont font = QApplication::font();
        font.setPointSizeF(fontPoints);
        font = scaledFont(font);
        for (QWidget* part : findChildren<QWidget*>()) {
            part->setFont(font);
        }
        setFont(font);
        QFont large = font;
        large.setBold(true);
        large.setPointSizeF(large.pointSizeF() * nameSize);
        name->setFont(large);
        heading->refresh();
        showColors();
    });
    setScaledWindowSize(this, QSize(contentWidth, contentHeight));
    readLicence();
    // The licence has the keyboard; Escape closes the window.
    m_licence->setFocus();
    // Its size and place as it was left; the first time centred on the main window.
    if (!restoreGeometry(m_settings.value(geometryKey).toByteArray())) {
        centreOnMainWindow(this);
    }
}

QString AboutBox::licenceText() const
{
    return m_licence->toPlainText();
}

void AboutBox::readLicence()
{
    // A file on the disk: read beside the thread that draws the window.
    auto* watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher] {
        m_licence->setPlainText(watcher->result());
        watcher->deleteLater();
        emit licenceShown();
    });
    watcher->setFuture(QtConcurrent::run(&readFlowingLicence, licenceFilePath()));
}

bool AboutBox::event(QEvent* event)
{
    // The theme changed while the box is open.
    if (event->type() == QEvent::ApplicationPaletteChange) {
        showColors();
    }
    return QDialog::event(event);
}

void AboutBox::showColors()
{
    const AboutColors colors = aboutColors(darkTheme());
    QColor disabledText = colors.buttonText;
    disabledText.setAlphaF(0.4);
    const auto px = [](int pixels) { return QString::number(std::max(1, scaledSize(pixels))) + QStringLiteral("px"); };
    setStyleSheet(QStringLiteral(
        "QDialog#about-box { background: %1; }"
        "QDialog#about-box QLabel { color: %2; }"
        "QPlainTextEdit#licence { background: %3; color: %2; border: %4 solid %5;"
        " selection-background-color: %6; selection-color: %7; }"
        "QDialog#about-box QPushButton { color: %8; border: %4 solid %9; border-radius: %10;"
        " background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 %11, stop:1 %12); padding: 0 %13; }"
        // Pressed, with the keyboard on it, and while it cannot be used, as every button shows.
        "QDialog#about-box QPushButton:pressed {"
        " background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 %12, stop:1 %11); }"
        "QDialog#about-box QPushButton:focus { border-color: %14; }"
        "QDialog#about-box QPushButton:disabled { color: %15; }")
                      .arg(colors.window.name(), colors.text.name(), colors.licenceBackground.name(), px(1),
                           colors.border.name(), colors.selection.name(), colors.selectedText.name(),
                           colors.buttonText.name(), colors.buttonOutline.name())
                      .arg(px(3), colors.buttonTop.name(), colors.buttonBottom.name(), px(buttonPadding), colors.selection.name(),
                           disabledText.name(QColor::HexArgb)));
    m_scrollBar->setColors(colors.licenceBackground, colors.border, colors.scrollHandle);
    m_link->setText(QStringLiteral("<a href=\"%1\" style=\"color: %2;\">%1</a>")
                        .arg(repositoryPage.toString(), colors.link.name()));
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
