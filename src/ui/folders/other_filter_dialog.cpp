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

#include "folders/other_filter_dialog.h"

#include "folders/folder_columns.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTimeEdit>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <limits>

// --- Version ------------------------------------------------------------
// other_filter_dialog.cpp 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

using Kind = OtherFilter::Kind;

struct TypeChoice
{
    EntryType type;
    const char* caption;
};

constexpr TypeChoice typeChoices[] = {
    {EntryType::File, QT_TRANSLATE_NOOP("OtherFilterDialog", "regular file")},
    {EntryType::SymbolicLink, QT_TRANSLATE_NOOP("OtherFilterDialog", "symbolic link")},
    {EntryType::Fifo, QT_TRANSLATE_NOOP("OtherFilterDialog", "named pipe")},
    {EntryType::Socket, QT_TRANSLATE_NOOP("OtherFilterDialog", "socket")},
    {EntryType::BlockDevice, QT_TRANSLATE_NOOP("OtherFilterDialog", "block device")},
    {EntryType::CharacterDevice, QT_TRANSLATE_NOOP("OtherFilterDialog", "character device")},
};

QString typeCaption(EntryType type)
{
    for (const TypeChoice& choice : typeChoices) {
        if (choice.type == type) {
            return QCoreApplication::translate("OtherFilterDialog", choice.caption);
        }
    }
    return {};
}

bool isDate(Kind kind)
{
    return kind == Kind::OlderThan || kind == Kind::NewerThan;
}

bool isSize(Kind kind)
{
    return kind == Kind::SmallerThan || kind == Kind::LargerThan;
}

bool isText(Kind kind)
{
    return kind == Kind::Containing || kind == Kind::NotContaining;
}

} // namespace

QString describeOtherFilter(const OtherFilter& filter)
{
    const auto text = [](const char* source) { return QCoreApplication::translate("OtherFilterDialog", source); };
    const QString moment = filter.daysAgo
                             ? QCoreApplication::translate("OtherFilterDialog", "%n day(s)", nullptr, filter.days)
                             : folderTimeText(filter.date.toMSecsSinceEpoch());
    switch (filter.kind) {
    case Kind::OlderThan:
        return text(QT_TRANSLATE_NOOP("OtherFilterDialog", "Exclude files older than %1")).arg(moment);
    case Kind::NewerThan:
        return text(QT_TRANSLATE_NOOP("OtherFilterDialog", "Exclude files newer than %1")).arg(moment);
    case Kind::SmallerThan:
        return text(QT_TRANSLATE_NOOP("OtherFilterDialog", "Exclude files smaller than %1"))
            .arg(shortSizeText(filter.bytes));
    case Kind::LargerThan:
        return text(QT_TRANSLATE_NOOP("OtherFilterDialog", "Exclude files larger than %1"))
            .arg(shortSizeText(filter.bytes));
    case Kind::Containing:
        return text(QT_TRANSLATE_NOOP("OtherFilterDialog", "Exclude files containing \"%1\"")).arg(filter.text);
    case Kind::NotContaining:
        return text(QT_TRANSLATE_NOOP("OtherFilterDialog", "Exclude files not containing \"%1\"")).arg(filter.text);
    case Kind::IsType:
        return text(QT_TRANSLATE_NOOP("OtherFilterDialog", "Exclude if type is %1")).arg(typeCaption(filter.type));
    case Kind::IsNotType:
        return text(QT_TRANSLATE_NOOP("OtherFilterDialog", "Exclude if type is not %1")).arg(typeCaption(filter.type));
    }
    return {};
}

OtherFilterDialog::OtherFilterDialog(const OtherFilter& filter, QWidget* parent)
    : QDialog(parent)
    , m_kind(new QComboBox)
    , m_pages(new QStackedWidget)
    , m_buttons(new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel))
{
    setWindowTitle(tr("Other Filter"));
    m_kind->addItems({tr("Older than"), tr("Newer than"), tr("Smaller than"), tr("Larger than"), tr("Containing"),
                      tr("Not containing"), tr("Type is"), tr("Type is not")});
    m_kind->setCurrentIndex(static_cast<int>(filter.kind));
    m_pages->addWidget(createDatePage(filter));
    m_pages->addWidget(createSizePage(filter));
    m_pages->addWidget(createTextPage(filter));
    m_pages->addWidget(createTypePage(filter));
    auto* top = new QFormLayout;
    top->addRow(tr("&Exclude files:"), m_kind);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(m_pages, 1);
    layout->addWidget(m_buttons);
    connect(m_buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(m_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_kind, &QComboBox::currentIndexChanged, this, &OtherFilterDialog::update);
    connect(m_daysAgo, &QCheckBox::toggled, this, &OtherFilterDialog::update);
    connect(m_text, &QLineEdit::textChanged, this, &OtherFilterDialog::update);
    connect(m_regularExpression, &QCheckBox::toggled, this, &OtherFilterDialog::update);
    update();
}

QWidget* OtherFilterDialog::createDatePage(const OtherFilter& filter)
{
    auto* page = new QWidget;
    auto* layout = new QFormLayout(page);
    m_daysAgo = new QCheckBox(tr("&Day(s) ago:"));
    m_days = new QSpinBox;
    m_days->setRange(0, 99999);
    m_date = new QDateTimeEdit;
    m_date->setCalendarPopup(true);
    m_daysAgo->setChecked(filter.daysAgo);
    m_days->setValue(filter.days);
    m_date->setDateTime(filter.date.isValid() ? filter.date.toLocalTime()
                                              : QDateTime(QDate::currentDate(), QTime(0, 0)));
    layout->addRow(m_daysAgo, m_days);
    layout->addRow(tr("Date and &time:"), m_date);
    return page;
}

QWidget* OtherFilterDialog::createSizePage(const OtherFilter& filter)
{
    auto* page = new QWidget;
    auto* layout = new QHBoxLayout(page);
    m_size = new QSpinBox;
    m_size->setRange(0, std::numeric_limits<int>::max());
    m_sizeUnit = new QComboBox;
    m_sizeUnit->addItems({tr("bytes"), tr("KB"), tr("MB"), tr("GB")});
    qint64 value = filter.bytes;
    int unit = 0;
    while (value > 0 && value % 1024 == 0 && unit < 3) {
        value /= 1024;
        ++unit;
    }
    m_size->setValue(static_cast<int>(std::min<qint64>(value, std::numeric_limits<int>::max())));
    m_sizeUnit->setCurrentIndex(unit);
    layout->addWidget(m_size, 1);
    layout->addWidget(m_sizeUnit);
    return page;
}

QWidget* OtherFilterDialog::createTextPage(const OtherFilter& filter)
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    m_text = new QLineEdit(filter.text);
    m_matchCase = new QCheckBox(tr("&Match character case"));
    m_wholeWords = new QCheckBox(tr("&Whole words only"));
    m_regularExpression = new QCheckBox(tr("&Regular expression"));
    m_matchCase->setChecked(filter.matchCase);
    m_wholeWords->setChecked(filter.wholeWords);
    m_regularExpression->setChecked(filter.regularExpression);
    layout->addWidget(m_text);
    layout->addWidget(m_matchCase);
    layout->addWidget(m_wholeWords);
    layout->addWidget(m_regularExpression);
    layout->addStretch();
    return page;
}

QWidget* OtherFilterDialog::createTypePage(const OtherFilter& filter)
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    m_type = new QComboBox;
    for (const TypeChoice& choice : typeChoices) {
        m_type->addItem(tr(choice.caption), static_cast<int>(choice.type));
    }
    m_type->setCurrentIndex(std::max(0, m_type->findData(static_cast<int>(filter.type))));
    layout->addWidget(m_type);
    layout->addStretch();
    return page;
}

Kind OtherFilterDialog::kind() const
{
    return static_cast<Kind>(m_kind->currentIndex());
}

void OtherFilterDialog::update()
{
    m_pages->setCurrentIndex(isDate(kind()) ? 0 : isSize(kind()) ? 1 : isText(kind()) ? 2 : 3);
    m_days->setEnabled(m_daysAgo->isChecked());
    m_date->setEnabled(!m_daysAgo->isChecked());
    const bool textIsGood = !m_text->text().isEmpty()
                         && (!m_regularExpression->isChecked() || QRegularExpression(m_text->text()).isValid());
    m_buttons->button(QDialogButtonBox::Ok)->setEnabled(!isText(kind()) || textIsGood);
}

OtherFilter OtherFilterDialog::filter() const
{
    OtherFilter filter;
    filter.kind = kind();
    if (isDate(filter.kind)) {
        filter.daysAgo = m_daysAgo->isChecked();
        filter.days = m_days->value();
        filter.date = m_date->dateTime();
    } else if (isSize(filter.kind)) {
        filter.bytes = qint64(m_size->value()) << (10 * m_sizeUnit->currentIndex());
    } else if (isText(filter.kind)) {
        filter.text = m_text->text();
        filter.matchCase = m_matchCase->isChecked();
        filter.wholeWords = m_wholeWords->isChecked();
        filter.regularExpression = m_regularExpression->isChecked();
    } else {
        filter.type = static_cast<EntryType>(m_type->currentData().toInt());
    }
    return filter;
}

} // namespace chrono_compare
