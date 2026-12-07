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

#include "folders/quick_compare_dialog.h"

#include "settings/scaled_sizes.h"

#include <QDialogButtonBox>
#include <QFutureWatcher>
#include <QLabel>
#include <QRadioButton>
#include <QVBoxLayout>
#include <QtConcurrentRun>

// --- Version ------------------------------------------------------------
// quick_compare_dialog.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

QString textOf(const ContentOutcome& outcome)
{
    switch (outcome.result) {
    case ContentResult::BinarySame:
        return QuickCompareDialog::tr("The files are the same.");
    case ContentResult::RulesSame:
        return QuickCompareDialog::tr("The files are the same by the rules, but not byte by byte.");
    case ContentResult::Unimportant:
        return QuickCompareDialog::tr("The files only have unimportant differences.");
    case ContentResult::Important:
        return QuickCompareDialog::tr("The files have important differences.");
    case ContentResult::BinaryDifferent:
        return QuickCompareDialog::tr("The files are different.");
    case ContentResult::Error:
        return QuickCompareDialog::tr("The files could not be compared: %1").arg(outcome.error);
    case ContentResult::NotCompared:
    case ContentResult::Cancelled:
        break;
    }
    return QuickCompareDialog::tr("The files were not compared.");
}

} // namespace

QuickCompareDialog::QuickCompareDialog(const ContentFile& first, const QString& firstName, const ContentFile& second,
                                       const QString& secondName, ContentMethod method,
                                       std::shared_ptr<const RulesComparer> rules, QWidget* parent)
    : QDialog(parent)
    , m_first(first)
    , m_second(second)
    , m_rules(std::move(rules))
    , m_crc(new QRadioButton(tr("&CRC comparison")))
    , m_binary(new QRadioButton(tr("&Binary comparison")))
    , m_rulesBased(new QRadioButton(tr("&Rules-based comparison")))
    , m_result(new QLabel)
{
    setWindowTitle(tr("Quick Compare"));
    m_crc->setChecked(method == ContentMethod::Crc);
    m_binary->setChecked(method == ContentMethod::Binary);
    m_rulesBased->setChecked(method == ContentMethod::Rules);
    m_result->setWordWrap(true);
    QFont bold = m_result->font();
    bold.setBold(true);
    m_result->setFont(bold);
    const auto pathLabel = [](const QString& text) {
        auto* label = new QLabel(text);
        label->setTextFormat(Qt::PlainText);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        label->setWordWrap(true);
        return label;
    };
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(pathLabel(firstName));
    layout->addWidget(pathLabel(secondName));
    layout->addWidget(m_crc);
    layout->addWidget(m_binary);
    layout->addWidget(m_rulesBased);
    layout->addWidget(m_result);
    layout->addWidget(buttons);
    setScaledMinimumWidth(this, 420);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    for (const QRadioButton* button : {m_crc, m_binary, m_rulesBased}) {
        connect(button, &QRadioButton::toggled, this, [this](bool on) {
            if (on) {
                compare();
            }
        });
    }
    compare();
}

QuickCompareDialog::~QuickCompareDialog()
{
    m_token->cancel();
}

QString QuickCompareDialog::resultText() const
{
    return m_result->text();
}

ContentMethod QuickCompareDialog::method() const
{
    if (m_crc->isChecked()) {
        return ContentMethod::Crc;
    }
    return m_binary->isChecked() ? ContentMethod::Binary : ContentMethod::Rules;
}

void QuickCompareDialog::compare()
{
    if (m_token) {
        m_token->cancel();
    }
    m_token = std::make_shared<JobToken>();
    m_result->setText(tr("Comparing..."));
    auto* watcher = new QFutureWatcher<ContentOutcome>(this);
    connect(watcher, &QFutureWatcher<ContentOutcome>::finished, this, [this, watcher, token = m_token] {
        if (!token->isCancelled()) {
            m_result->setText(textOf(watcher->result()));
            emit compared();
        }
        watcher->deleteLater();
    });
    watcher->setFuture(QtConcurrent::run([first = m_first, second = m_second, chosen = method(), rules = m_rules,
                                          token = m_token] {
        return folders::compareContents(first, second, chosen, rules.get(), *token);
    }));
}

} // namespace chrono_compare
