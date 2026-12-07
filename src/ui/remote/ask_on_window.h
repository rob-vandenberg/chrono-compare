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

#pragma once

#include "places/place.h"

#include <QApplication>
#include <QDialog>
#include <QPointer>
#include <QTimer>

#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>

// --- Version ------------------------------------------------------------
// ask_on_window.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare {

// A question of a worker thread, which waits for its answer.
template <typename Answer>
class AskedQuestion
{
public:
    explicit AskedQuestion(Answer refused) : m_answer(std::move(refused)) {}

    void finish(Answer given)
    {
        const std::lock_guard lock(m_mutex);
        if (!m_isAnswered) {
            m_answer = std::move(given);
            m_isAnswered = true;
            m_changed.notify_all();
        }
    }

    // Nobody waits for it any more.
    bool isOver()
    {
        const std::lock_guard lock(m_mutex);
        return m_isOver;
    }

    Answer wait(const places::StopRequested& stop)
    {
        std::unique_lock lock(m_mutex);
        while (!m_isAnswered) {
            if (stop && stop()) {
                m_isOver = true;
                break;
            }
            m_changed.wait_for(lock, pollTime);
        }
        return m_answer;
    }

    static constexpr std::chrono::milliseconds pollTime{100};

private:
    std::mutex m_mutex;
    std::condition_variable m_changed;
    Answer m_answer;
    bool m_isAnswered = false;
    bool m_isOver = false;
};

// Asks with a dialog made on the thread of the windows, and waits for the answer. The dialog goes when the work that
// asks is cancelled, and then, or when it goes by itself, the answer is the refusal.
template <typename Answer>
Answer askOnWindow(const Answer& refused, const std::function<QDialog*(QWidget* parent)>& make,
                   const std::function<Answer(QDialog* dialog, int result)>& answerOf,
                   const places::StopRequested& stop)
{
    const auto asked = std::make_shared<AskedQuestion<Answer>>(refused);
    QMetaObject::invokeMethod(
        qApp,
        [asked, make, answerOf, refused] {
            if (asked->isOver()) {
                return;
            }
            QWidget* parent = QApplication::activeModalWidget();
            QDialog* dialog = make(parent != nullptr ? parent : QApplication::activeWindow());
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            auto* watch = new QTimer(dialog);
            QObject::connect(watch, &QTimer::timeout, dialog, [dialog, asked] {
                if (asked->isOver()) {
                    QMetaObject::invokeMethod(dialog, &QDialog::reject, Qt::QueuedConnection);
                }
            });
            watch->start(AskedQuestion<Answer>::pollTime);
            QObject::connect(dialog, &QDialog::finished, dialog,
                             [dialog, asked, answerOf](int result) { asked->finish(answerOf(dialog, result)); });
            // The window may go with its parent, without an answer.
            QObject::connect(dialog, &QObject::destroyed, qApp, [asked, refused] { asked->finish(refused); });
            dialog->open();
        },
        Qt::QueuedConnection);
    return asked->wait(stop);
}

} // namespace chrono_compare
