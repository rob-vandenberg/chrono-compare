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

#include "remote/cloud_service.h"
#include "remote/profile_page.h"
#include "settings/path_edit.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QSpinBox>

// --- Version ------------------------------------------------------------
// service_profile_page.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare {

using remote::Profile;
using remote::ServiceType;

QLineEdit* newSecretEdit(const QString& objectName)
{
    auto* edit = new QLineEdit;
    edit->setObjectName(objectName);
    edit->setEchoMode(QLineEdit::Password);
    edit->setPlaceholderText(QCoreApplication::translate("chrono_compare::ProfilePage", "Asked when it is needed"));
    return edit;
}

QCheckBox* newSaveBox()
{
    auto* box = new QCheckBox(
        QCoreApplication::translate("chrono_compare::ProfilePage", "&Save password in the password store"));
    box->setObjectName(QStringLiteral("savePassword"));
    box->setToolTip(QCoreApplication::translate("chrono_compare::ProfilePage",
                                                "In the password store of the desktop, such as KWallet. Without one, "
                                                "the password is asked each time the program runs."));
    return box;
}

namespace {

class WithDescription : public ProfilePage
{
public:
    explicit WithDescription(QWidget* parent) : ProfilePage(parent) { m_description->setTabChangesFocus(true); }

    void load(const Profile& profile) override { m_description->setPlainText(profile.description); }
    void store(Profile& profile) const override { profile.description = m_description->toPlainText(); }

protected:
    QFormLayout* m_form = new QFormLayout(this);
    QPlainTextEdit* m_description = new QPlainTextEdit;
};

class S3ProfilePage : public WithDescription
{
    Q_OBJECT

public:
    explicit S3ProfilePage(QWidget* parent) : WithDescription(parent)
    {
        m_authentication->addItems({tr("Saved S3 credentials"), tr("Load from credentials file"),
                                    tr("Load from environment variables")});
        m_endpoint->setPlaceholderText(tr("Amazon"));
        m_region->setPlaceholderText(QStringLiteral("us-east-1"));
        m_profile->setPlaceholderText(QStringLiteral("default"));
        m_form->addRow(tr("&Authentication type:"), m_authentication);
        m_form->addRow(tr("Access key &ID:"), m_accessKey);
        m_form->addRow(tr("&Secret access key:"), m_secret);
        m_form->addRow(QString(), m_save);
        m_form->addRow(tr("Credentials &file:"), m_file);
        m_form->addRow(tr("&Profile in the file:"), m_profile);
        m_form->addRow(tr("&Bucket (optional):"), m_bucket);
        m_form->addRow(tr("&Endpoint of a compatible service:"), m_endpoint);
        m_form->addRow(tr("&Region:"), m_region);
        m_form->addRow(tr("&Description:"), m_description);
        connect(m_authentication, &QComboBox::currentIndexChanged, this, &S3ProfilePage::showState);
    }

    void load(const Profile& profile) override
    {
        WithDescription::load(profile);
        m_authentication->setCurrentIndex(int(profile.s3Authentication));
        m_accessKey->setText(profile.accessKey);
        m_secret->clear();
        m_save->setChecked(profile.savePassword);
        m_file->setPath(profile.credentialsFile);
        m_profile->setText(profile.credentialsProfile);
        m_bucket->setText(profile.bucket);
        m_endpoint->setText(profile.endpoint);
        m_region->setText(profile.region);
        showState();
    }

    void store(Profile& profile) const override
    {
        WithDescription::store(profile);
        profile.s3Authentication = remote::S3Authentication(m_authentication->currentIndex());
        profile.accessKey = m_accessKey->text().trimmed();
        profile.savePassword = m_save->isChecked();
        profile.credentialsFile = m_file->path();
        profile.credentialsProfile = m_profile->text().trimmed();
        profile.bucket = m_bucket->text().trimmed();
        profile.endpoint = m_endpoint->text().trimmed();
        profile.region = m_region->text().trimmed();
    }

    QString password() const override { return m_secret->text(); }

private:
    void showState()
    {
        const auto type = remote::S3Authentication(m_authentication->currentIndex());
        for (QWidget* widget : std::initializer_list<QWidget*>{m_accessKey, m_secret, m_save}) {
            m_form->setRowVisible(widget, type == remote::S3Authentication::Saved);
        }
        for (QWidget* widget : std::initializer_list<QWidget*>{m_file, m_profile}) {
            m_form->setRowVisible(widget, type == remote::S3Authentication::CredentialsFile);
        }
    }

    QComboBox* m_authentication = new QComboBox;
    QLineEdit* m_accessKey = new QLineEdit;
    QLineEdit* m_secret = newSecretEdit(QStringLiteral("password"));
    QCheckBox* m_save = newSaveBox();
    PathEdit* m_file = new PathEdit(PathEdit::Kind::File);
    QLineEdit* m_profile = new QLineEdit;
    QLineEdit* m_bucket = new QLineEdit;
    QLineEdit* m_endpoint = new QLineEdit;
    QLineEdit* m_region = new QLineEdit;
};

class CloudProfilePage : public WithDescription
{
    Q_OBJECT

public:
    CloudProfilePage(ServiceType type, QWidget* parent) : WithDescription(parent)
    {
        auto* words = new QLabel(remote::isAvailable(type)
                                     ? tr("You sign in in your web browser when the profile is used for the first time. "
                                          "What lasts of it is kept in the password store of the desktop.")
                                     : tr("Not available in this build."));
        words->setObjectName(QStringLiteral("availability"));
        words->setWordWrap(true);
        m_form->addRow(words);
        m_form->addRow(tr("&Description:"), m_description);
    }
};

// WebDAV and Subversion
class AddressProfilePage : public WithDescription
{
    Q_OBJECT

public:
    AddressProfilePage(ServiceType type, QWidget* parent) : WithDescription(parent)
    {
        const bool isWebDav = type == ServiceType::WebDav;
        m_url->setObjectName(QStringLiteral("url"));
        m_url->setPlaceholderText(isWebDav ? QStringLiteral("https://") : QStringLiteral("svn://"));
        m_connections->setRange(1, 10);
        m_revision->setPlaceholderText(tr("Newest"));
        m_message->setPlaceholderText(tr("Changed with Chrono Compare"));
        m_form->addRow(isWebDav ? tr("&URL:") : tr("&URL of repository:"), m_url);
        if (!isWebDav) {
            m_form->addRow(tr("&Revision:"), m_revision);
        } else {
            m_revision->setParent(this);
            m_revision->hide();
        }
        m_form->addRow(tr("User&name:"), m_user);
        m_form->addRow(tr("Pass&word:"), m_password);
        m_form->addRow(QString(), m_save);
        if (!isWebDav) {
            m_form->addRow(tr("&Message of changes:"), m_message);
        } else {
            m_message->setParent(this);
            m_message->hide();
        }
        m_form->addRow(tr("&Simultaneous connections:"), m_connections);
        m_form->addRow(tr("&Description:"), m_description);
    }

    void load(const Profile& profile) override
    {
        WithDescription::load(profile);
        m_url->setText(profile.url);
        m_revision->setText(profile.revision);
        m_user->setText(profile.user);
        m_password->clear();
        m_save->setChecked(profile.savePassword);
        m_message->setText(profile.message);
        m_connections->setValue(profile.connections);
    }

    void store(Profile& profile) const override
    {
        WithDescription::store(profile);
        profile.url = m_url->text().trimmed();
        profile.revision = m_revision->text().trimmed();
        profile.user = m_user->text().trimmed();
        profile.savePassword = m_save->isChecked();
        profile.message = m_message->text();
        profile.connections = m_connections->value();
    }

    QString password() const override { return m_password->text(); }

private:
    QLineEdit* m_url = new QLineEdit;
    QLineEdit* m_revision = new QLineEdit;
    QLineEdit* m_user = new QLineEdit;
    QLineEdit* m_password = newSecretEdit(QStringLiteral("password"));
    QCheckBox* m_save = newSaveBox();
    QLineEdit* m_message = new QLineEdit;
    QSpinBox* m_connections = new QSpinBox;
};

} // namespace

ProfilePage* createServiceProfilePage(ServiceType type, QWidget* parent)
{
    switch (type) {
    case ServiceType::AmazonS3:
        return new S3ProfilePage(parent);
    case ServiceType::Dropbox:
    case ServiceType::OneDrive:
        return new CloudProfilePage(type, parent);
    case ServiceType::Subversion:
    case ServiceType::WebDav:
        return new AddressProfilePage(type, parent);
    case ServiceType::Ftp:
        break;
    }
    return createFtpProfilePage(false, parent);
}

} // namespace chrono_compare

#include "service_profile_page.moc"
