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

#include "remote/trust.h"

#include <QDialog>

// --- Version ------------------------------------------------------------
// trust_dialog.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare {

// Shows a certificate or a host key that is not known, or not the one that was, and asks whether to go on.
class TrustDialog : public QDialog
{
    Q_OBJECT

public:
    TrustDialog(const remote::trust::Question& question, QWidget* parent);

    remote::trust::Answer answer() const { return m_answer; }

private:
    remote::trust::Answer m_answer = remote::trust::Answer::Refused;
};

} // namespace chrono_compare
