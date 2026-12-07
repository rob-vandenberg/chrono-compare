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

#include "remote/trust_dialog.h"

#include "settings/scaled_sizes.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// trust_dialog.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare {

using remote::trust::Answer;
using remote::trust::Kind;

TrustDialog::TrustDialog(const remote::trust::Question& question, QWidget* parent)
    : QDialog(parent)
{
    const bool isKey = question.kind == Kind::HostKey;
    const bool hasChanged = !question.knownFingerprint.isEmpty();
    setWindowTitle(isKey ? tr("SSH Host Key") : tr("Server Certificate"));
    const auto plain = [](const QString& text) {
        auto* label = new QLabel(text);
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
        return label;
    };
    auto* layout = new QVBoxLayout(this);
    if (hasChanged) {
        auto* warning = plain(tr("WARNING: the server does not show what it showed before. It may have been set up anew, "
                                 "or somebody may be between you and the server and read your password and your files. "
                                 "Ask whoever runs the server before you go on."));
        QFont bold = warning->font();
        bold.setBold(true);
        warning->setFont(bold);
        warning->setObjectName(QStringLiteral("changedWarning"));
        layout->addWidget(warning);
    } else {
        layout->addWidget(plain(isKey ? tr("This server is not known yet. Compare its key with what whoever runs the "
                                           "server has told you.")
                                      : tr("The certificate of this server cannot be checked. Compare its fingerprint "
                                           "with what whoever runs the server has told you.")));
    }
    auto* form = new QFormLayout;
    const auto add = [form, &plain](const QString& caption, const QString& text) {
        if (text.isEmpty()) {
            return;
        }
        QLabel* label = plain(text);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        form->addRow(caption, label);
    };
    // Long ones may be broken at each colon.
    const auto broken = [](QString text) { return text.replace(QLatin1Char(':'), QStringLiteral(":​")); };
    add(tr("Server:"), question.server);
    add(tr("Problem:"), question.problem);
    add(tr("Belongs to:"), question.subject);
    add(tr("Issued by:"), question.issuer);
    add(tr("Valid:"), question.valid);
    add(tr("Type:"), question.type);
    add(isKey ? tr("Fingerprint:") : tr("SHA-256 fingerprint:"), broken(question.fingerprint));
    add(tr("Known until now:"), broken(question.knownFingerprint));
    layout->addLayout(form);
    auto* buttons = new QDialogButtonBox;
    auto* always = buttons->addButton(hasChanged ? tr("Trust the &New One") : tr("&Always Trust"),
                                      QDialogButtonBox::AcceptRole);
    auto* once = buttons->addButton(tr("Trust &This Time"), QDialogButtonBox::AcceptRole);
    auto* refuse = buttons->addButton(QDialogButtonBox::Cancel);
    always->setObjectName(QStringLiteral("always"));
    once->setObjectName(QStringLiteral("once"));
    connect(always, &QPushButton::clicked, this, [this] { m_answer = Answer::Always; });
    connect(once, &QPushButton::clicked, this, [this] { m_answer = Answer::Once; });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    for (QPushButton* button : {always, once}) {
        button->setAutoDefault(false);
    }
    refuse->setDefault(true);
    refuse->setFocus();
    layout->addWidget(buttons);
    setScaledMinimumWidth(this, 560);
}

} // namespace chrono_compare
