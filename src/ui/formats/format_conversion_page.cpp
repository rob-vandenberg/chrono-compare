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

#include "formats/format_conversion_page.h"

#include "files/text_encoding.h"
#include "formats/format_command_line_edit.h"
#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QtConcurrent>

// --- Version ------------------------------------------------------------
// format_conversion_page.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.6: Initial release

namespace chrono_compare {

FormatConversionPage::FormatConversionPage(FileFormatKind kind, QWidget* parent) : FormatPage(parent)
{
    auto* layout = new QVBoxLayout(this);
    m_method = new QComboBox;
    m_method->setObjectName(QStringLiteral("conversionMethod"));
    m_method->addItem(tr("None"), static_cast<int>(FormatConversion::Method::None));
    m_method->addItem(tr("External program"), static_cast<int>(FormatConversion::Method::ExternalProgram));
    layout->addWidget(m_method);

    auto* program = new QVBoxLayout;
    setScaledMargins(program, {20, 0, 0, 0});
    auto* loadingCaption = new QLabel(tr("&Loading:"));
    m_loading = new FormatCommandLineEdit;
    m_loading->setObjectName(QStringLiteral("conversionLoading"));
    loadingCaption->setBuddy(m_loading);
    m_disableEditing = new QCheckBox(tr("&Disable editing"));
    auto* savingCaption = new QLabel(tr("&Saving:"));
    m_saving = new FormatCommandLineEdit;
    savingCaption->setBuddy(m_saving);
    for (QWidget* widget : std::initializer_list<QWidget*>{loadingCaption, m_loading, m_disableEditing, savingCaption,
                                                           m_saving}) {
        program->addWidget(widget);
    }
    m_loadingWidgets = {loadingCaption, m_loading, m_disableEditing};
    m_savingWidgets = {savingCaption, m_saving};
    layout->addLayout(program);

    connect(m_method, &QComboBox::currentIndexChanged, this, [this] {
        updateEnabled();
        notifyChanged();
    });
    connect(m_disableEditing, &QCheckBox::toggled, this, [this] {
        updateEnabled();
        notifyChanged();
    });
    connect(m_loading, &FormatCommandLineEdit::textChanged, this, &FormatConversionPage::notifyChanged);
    connect(m_saving, &FormatCommandLineEdit::textChanged, this, &FormatConversionPage::notifyChanged);

    if (kind == FileFormatKind::Text || kind == FileFormatKind::Table) {
        auto* line = new QFrame;
        line->setFrameShape(QFrame::HLine);
        line->setFrameShadow(QFrame::Sunken);
        auto* caption = new QLabel(tr("&Encoding:"));
        m_encoding = new QComboBox;
        m_encoding->setObjectName(QStringLiteral("encoding"));
        m_encoding->addItem(tr("Detect"), QString());
        caption->setBuddy(m_encoding);
        m_controlZ = new QCheckBox(tr("Ctrl+&Z indicates end of file"));
        layout->addWidget(line);
        layout->addWidget(caption);
        layout->addWidget(m_encoding);
        layout->addWidget(m_controlZ);
        connect(m_encoding, &QComboBox::currentIndexChanged, this, &FormatConversionPage::notifyChanged);
        connect(m_controlZ, &QCheckBox::toggled, this, &FormatConversionPage::notifyChanged);
        // Asking which encodings the computer has reads the disk.
        QtConcurrent::run(&usualEncodings).then(this, [this](const QStringList& encodings) {
            const QSignalBlocker blocker(m_encoding);
            for (const QString& encoding : encodings) {
                if (m_encoding->findData(encoding) < 0) {
                    m_encoding->addItem(encoding, encoding);
                }
            }
        });
    }
    if (kind == FileFormatKind::Text) {
        auto* limit = new QHBoxLayout;
        m_lineLimit = new QSpinBox;
        m_lineLimit->setRange(0, 1'000'000'000);
        m_lineLimit->setSpecialValueText(tr("No limit"));
        auto* limitCaption = new QLabel(tr("c&haracters per line limit"));
        limitCaption->setBuddy(m_lineLimit);
        limit->addWidget(m_lineLimit);
        limit->addWidget(limitCaption);
        limit->addStretch();
        layout->addLayout(limit);
        layout->addWidget(new QLabel(tr("When saving:")));
        m_trim = new QCheckBox(tr("&Trim trailing whitespace"));
        m_toTabs = new QCheckBox(tr("&Convert leading spaces to tabs"));
        layout->addWidget(m_trim);
        layout->addWidget(m_toTabs);
        connect(m_lineLimit, &QSpinBox::valueChanged, this, &FormatConversionPage::notifyChanged);
        connect(m_trim, &QCheckBox::toggled, this, &FormatConversionPage::notifyChanged);
        connect(m_toTabs, &QCheckBox::toggled, this, &FormatConversionPage::notifyChanged);
    }
    layout->addStretch();
    updateEnabled();
}

QString FormatConversionPage::title() const
{
    return tr("Conversion");
}

void FormatConversionPage::updateEnabled()
{
    const bool external = m_method->currentIndex() > 0;
    for (QWidget* widget : std::as_const(m_loadingWidgets)) {
        widget->setEnabled(external);
    }
    for (QWidget* widget : std::as_const(m_savingWidgets)) {
        widget->setEnabled(external && !m_disableEditing->isChecked());
    }
}

void FormatConversionPage::showEncoding(const QString& encoding)
{
    if (m_encoding->findData(encoding) < 0) {
        m_encoding->addItem(encoding, encoding);
    }
    m_encoding->setCurrentIndex(m_encoding->findData(encoding));
}

void FormatConversionPage::display(const FileFormat& format)
{
    m_method->setCurrentIndex(m_method->findData(static_cast<int>(format.conversion.method)));
    m_loading->setText(format.conversion.loading);
    m_disableEditing->setChecked(format.conversion.disableEditing);
    m_saving->setText(format.conversion.saving);
    if (m_encoding) {
        showEncoding(format.encoding.encoding);
        m_controlZ->setChecked(format.encoding.controlZIsEndOfFile);
    }
    if (m_lineLimit) {
        m_lineLimit->setValue(format.text.charactersPerLineLimit);
        m_trim->setChecked(format.text.trimTrailingWhitespace);
        m_toTabs->setChecked(format.text.leadingSpacesToTabs);
    }
    updateEnabled();
}

void FormatConversionPage::store(FileFormat& format) const
{
    format.conversion.method = static_cast<FormatConversion::Method>(m_method->currentData().toInt());
    format.conversion.loading = m_loading->text();
    format.conversion.disableEditing = m_disableEditing->isChecked();
    format.conversion.saving = m_saving->text();
    if (m_encoding) {
        format.encoding.encoding = m_encoding->currentData().toString();
        format.encoding.controlZIsEndOfFile = m_controlZ->isChecked();
    }
    if (m_lineLimit) {
        format.text.charactersPerLineLimit = m_lineLimit->value();
        format.text.trimTrailingWhitespace = m_trim->isChecked();
        format.text.leadingSpacesToTabs = m_toTabs->isChecked();
    }
}

} // namespace chrono_compare
