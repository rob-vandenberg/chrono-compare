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

#include "frame/translated_texts.h"

#include <QEvent>
#include <QObject>
#include <QString>
#include <QWidget>

#include <utility>
#include <vector>

// --- Version ------------------------------------------------------------
// translated_texts.cpp 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release: texts that follow a change of language

namespace chrono_compare {

namespace {

const QString settersName = QStringLiteral("chrono-translated-texts");

// The texts of one widget, set again when Qt tells the widget the language changed.
class TextSetters : public QObject
{
public:
    explicit TextSetters(QWidget* owner)
        : QObject(owner)
    {
        setObjectName(settersName);
        owner->installEventFilter(this);
    }

    void add(std::function<void()> setTexts) { m_setters.push_back(std::move(setTexts)); }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == parent() && event->type() == QEvent::LanguageChange) {
            for (const std::function<void()>& setTexts : m_setters) {
                setTexts();
            }
        }
        return false;
    }

private:
    std::vector<std::function<void()>> m_setters;
};

} // namespace

void showTranslated(QWidget* owner, std::function<void()> setTexts)
{
    setTexts();
    auto* setters = dynamic_cast<TextSetters*>(owner->findChild<QObject*>(settersName, Qt::FindDirectChildrenOnly));
    if (setters == nullptr) {
        setters = new TextSetters(owner);
    }
    setters->add(std::move(setTexts));
}

} // namespace chrono_compare
