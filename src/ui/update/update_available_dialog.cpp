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

#include "update/update_available_dialog.h"
#include "frame/window_spacing.h"

#include "settings/program_scale.h"
#include "update/updater.h"
#include "frame/translated_texts.h"

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// update_available_dialog.cpp 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release

namespace chrono_compare {

namespace {

// The width of its text, in pixels at 100%, so the box keeps its width from step to step.
constexpr int textWidth = 420;
constexpr int progressSteps = 1000;

QString link(const QString& address, const QString& text)
{
    return QStringLiteral("<a href=\"%1\">%2</a>").arg(address.toHtmlEscaped(), text.toHtmlEscaped());
}

} // namespace

UpdateAvailableDialog::UpdateAvailableDialog(Updater& updater, QWidget* parent)
    : FixedDialog(parent)
    , m_updater(updater)
    , m_message(new QLabel)
    , m_notes(new QLabel)
    , m_folder(new QLabel)
    , m_progress(new QProgressBar)
    , m_problem(new QLabel)
    , m_buttons(new QDialogButtonBox)
    , m_skip(new QPushButton)
    , m_download(new QPushButton)
    , m_stop(new QPushButton)
    , m_install(new QPushButton)
    , m_restart(new QPushButton)
    , m_close(nullptr)
{
    for (QLabel* label : {m_message, m_problem}) {
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
    }
    for (QLabel* label : {m_notes, m_folder}) {
        label->setTextFormat(Qt::RichText);
        label->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
        connect(label, &QLabel::linkActivated, this, [](const QString& address) {
            QDesktopServices::openUrl(address.startsWith(QLatin1String("https://")) ? QUrl(address)
                                                                                     : QUrl::fromLocalFile(address));
        });
    }
    whenScaled(this, [this] {
        for (QLabel* label : {m_message, m_problem}) {
            label->setFixedWidth(scaledSize(textWidth));
        }
    });
    m_progress->setRange(0, progressSteps);

    m_buttons->addButton(m_skip, QDialogButtonBox::ResetRole);
    m_buttons->addButton(m_download, QDialogButtonBox::AcceptRole);
    m_buttons->addButton(m_stop, QDialogButtonBox::ActionRole);
    m_buttons->addButton(m_install, QDialogButtonBox::AcceptRole);
    m_buttons->addButton(m_restart, QDialogButtonBox::AcceptRole);
    m_close = m_buttons->addButton(QDialogButtonBox::Cancel);
    connect(m_skip, &QPushButton::clicked, this, [this] {
        m_updater.skipThisVersion();
        hide();
    });
    connect(m_download, &QPushButton::clicked, &m_updater, &Updater::download);
    connect(m_stop, &QPushButton::clicked, &m_updater, &Updater::stopDownload);
    connect(m_install, &QPushButton::clicked, &m_updater, &Updater::install);
    connect(m_restart, &QPushButton::clicked, this, [this] { m_updater.restart(); });
    connect(m_close, &QPushButton::clicked, this, &UpdateAvailableDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_message);
    layout->addWidget(m_notes);
    layout->addWidget(m_folder);
    layout->addWidget(m_progress);
    layout->addWidget(m_problem);
    layout->addWidget(m_buttons);
    // 12 pixels around, 24 above the buttons.
    applySpacingStandard(layout);

    connect(&m_updater, &Updater::stateChanged, this, &UpdateAvailableDialog::showState);
    connect(&m_updater, &Updater::progressChanged, this,
            [this] { m_progress->setValue(static_cast<int>(m_updater.progress() * progressSteps)); });
    // In the language in use, also after a change while it is open.
    showTranslated(this, [this] {
        m_skip->setText(tr("Skip this update"));
        m_download->setText(tr("Download"));
        m_stop->setText(tr("Stop"));
        m_install->setText(tr("Install"));
        m_restart->setText(tr("Restart"));
        showState();
    });
}

void UpdateAvailableDialog::showQuietly()
{
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    show();
    setAttribute(Qt::WA_ShowWithoutActivating, false);
}

void UpdateAvailableDialog::showState()
{
    using State = Updater::State;
    const State state = m_updater.state();
    if (state != State::Available && state != State::Downloading && state != State::Downloaded
        && state != State::Installing && state != State::Installed) {
        hide();
        return;
    }
    const QString version = m_updater.newVersion();
    setWindowTitle(state == State::Installed    ? tr("Chrono Compare was updated")
                   : state == State::Downloaded || state == State::Installing ? tr("Update downloaded")
                                                                              : tr("Update available"));
    m_message->setText(m_updater.message());
    const QString page = m_updater.releasePage();
    m_notes->setText(page.isEmpty() ? QString() : link(page, tr("What is new in Chrono Compare %1 (on GitHub)").arg(version)));
    m_notes->setVisible(!page.isEmpty() && (state == State::Available || state == State::Downloading));
    const QString folder = m_updater.downloadFolder();
    m_folder->setText(link(folder, tr("Saved in %1").arg(folder)));
    m_folder->setVisible(!folder.isEmpty() && (state == State::Downloaded || state == State::Installing));
    m_progress->setVisible(state == State::Downloading);
    m_problem->setText(m_updater.problem());
    m_problem->setVisible(!m_updater.problem().isEmpty());

    m_skip->setVisible(state == State::Available);
    m_download->setVisible(state == State::Available);
    m_stop->setVisible(state == State::Downloading);
    m_install->setVisible(state == State::Downloaded || state == State::Installing);
    m_install->setEnabled(state == State::Downloaded);
    m_restart->setVisible(state == State::Installed);
    // Cancel before the download is done, Close after; nothing to close while the system installs.
    const bool cancel = state == State::Available || state == State::Downloading;
    m_close->setText(cancel ? tr("Cancel") : tr("Close"));
    m_close->setIcon(style()->standardIcon(cancel ? QStyle::SP_DialogCancelButton : QStyle::SP_DialogCloseButton));
    m_close->setEnabled(state != State::Installing);
    QPushButton* first = state == State::Available    ? m_download
                         : state == State::Downloaded ? m_install
                         : state == State::Installed  ? m_restart
                                                      : nullptr;
    for (QPushButton* button : {m_download, m_install, m_restart}) {
        button->setDefault(button == first);
        button->setAutoDefault(button == first);
    }
    if (first != nullptr && isActiveWindow()) {
        first->setFocus();
    }
    refit();
}

void UpdateAvailableDialog::refit()
{
    if (!isVisible()) {
        return; // FixedDialog fits and centres it when it shows
    }
    layout()->activate();
    setFixedSize(sizeHint());
}

void UpdateAvailableDialog::reject()
{
    switch (m_updater.state()) {
    case Updater::State::Installing:
        return; // the system's installer is at work
    case Updater::State::Installed:
        break; // the new version runs after a restart; until then this one goes on
    default:
        m_updater.putAside();
        break;
    }
    QDialog::reject();
}

} // namespace chrono_compare
