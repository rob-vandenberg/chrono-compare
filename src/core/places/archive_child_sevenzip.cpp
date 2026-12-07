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


#include "places/archive_child.h"

#include "files/file_descriptor.h"

#include <QFile>
#include <QSet>

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include <fcntl.h>
#include <sys/stat.h>

// The library's own interfaces, which are written for many compilers.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#include <CPP/Common/MyInitGuid.h>

#include <CPP/7zip/Archive/IArchive.h>
#include <CPP/7zip/IPassword.h>
#include <CPP/Common/MyCom.h>
#pragma GCC diagnostic pop

// --- Version ------------------------------------------------------------
// archive_child_sevenzip.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

extern "C" HRESULT CreateObject(const GUID* classId, const GUID* interfaceId, void** object);

namespace chrono_compare::places {

namespace {

using namespace NArchive;

// {23170F69-40C1-278A-1000-000110070000}
constexpr GUID sevenZipFormat = {0x23170F69, 0x40C1, 0x278A, {0x10, 0x00, 0x00, 0x01, 0x10, 0x07, 0x00, 0x00}};
constexpr quint32 hasUnixMode = 0x8000;
constexpr qint64 from1601To1970 = 11'644'473'600'000;

// The library frees it as it would its own: the size in front, then the text.
BSTR newBstr(const std::wstring& text)
{
    const UINT size = UINT(text.size() * sizeof(wchar_t));
    auto* block = static_cast<char*>(std::malloc(sizeof size + size + sizeof(wchar_t)));
    if (!block) {
        return nullptr;
    }
    std::memcpy(block, &size, sizeof size);
    std::memcpy(block + sizeof size, text.c_str(), size + sizeof(wchar_t));
    return reinterpret_cast<BSTR>(block + sizeof size);
}

class Property
{
public:
    Property(IInArchive* archive, UInt32 index, PROPID id)
    {
        std::memset(&m_value, 0, sizeof m_value);
        archive->GetProperty(index, id, &m_value);
    }
    ~Property()
    {
        if (m_value.vt == VT_BSTR && m_value.bstrVal) {
            std::free(reinterpret_cast<char*>(m_value.bstrVal) - sizeof(UINT));
        }
    }
    Property(const Property&) = delete;
    Property& operator=(const Property&) = delete;

    QString text() const { return m_value.vt == VT_BSTR ? QString::fromWCharArray(m_value.bstrVal) : QString(); }
    bool isTrue() const { return m_value.vt == VT_BOOL && m_value.boolVal != VARIANT_FALSE; }
    bool isThere() const { return m_value.vt != VT_EMPTY; }
    quint64 number() const
    {
        return m_value.vt == VT_UI8 ? m_value.uhVal.QuadPart : m_value.vt == VT_UI4 ? m_value.ulVal : 0;
    }
    qint64 milliseconds() const
    {
        if (m_value.vt != VT_FILETIME) {
            return 0;
        }
        const quint64 ticks = quint64(m_value.filetime.dwHighDateTime) << 32 | m_value.filetime.dwLowDateTime;
        return qint64(ticks / 10'000) - from1601To1970;
    }

private:
    PROPVARIANT m_value;
};

class InFile final : public IInStream, public CMyUnknownImp
{
    Z7_COM_UNKNOWN_IMP_2(ISequentialInStream, IInStream)

public:
    explicit InFile(const QByteArray& path) : m_file(::open(path.constData(), O_RDONLY | O_CLOEXEC))
    {
        struct stat status;
        m_size = m_file.valid() && ::fstat(m_file.get(), &status) == 0 ? status.st_size : -1;
    }
    virtual ~InFile() = default;
    bool isOpen() const { return m_size >= 0; }

    STDMETHOD(Read)(void* data, UInt32 size, UInt32* processed) throw() override
    {
        QByteArray bytes;
        if (readFullyAt(m_file.get(), m_at, size, bytes) != 0) {
            return E_FAIL;
        }
        std::memcpy(data, bytes.constData(), size_t(bytes.size()));
        m_at += bytes.size();
        if (processed) {
            *processed = UInt32(bytes.size());
        }
        return S_OK;
    }

    STDMETHOD(Seek)(Int64 offset, UInt32 origin, UInt64* position) throw() override
    {
        const qint64 from = origin == STREAM_SEEK_SET ? 0 : origin == STREAM_SEEK_CUR ? m_at : m_size;
        if (offset < -from) {
            return STG_E_INVALIDFUNCTION;
        }
        m_at = from + offset;
        if (position) {
            *position = UInt64(m_at);
        }
        return S_OK;
    }

private:
    FileDescriptor m_file;
    qint64 m_size = -1;
    qint64 m_at = 0;
};

// Knows the password, and whether it was asked for.
struct Password
{
    QString text;
    bool wasAsked = false;

    HRESULT give(BSTR* into)
    {
        wasAsked = true;
        if (text.isNull()) {
            return E_ABORT;
        }
        *into = newBstr(text.toStdWString());
        return *into ? S_OK : E_OUTOFMEMORY;
    }
};

class OpenCallback final : public IArchiveOpenCallback, public ICryptoGetTextPassword, public CMyUnknownImp
{
    Z7_COM_UNKNOWN_IMP_2(IArchiveOpenCallback, ICryptoGetTextPassword)

public:
    explicit OpenCallback(Password& password) : m_password(password) {}
    virtual ~OpenCallback() = default;

    STDMETHOD(SetTotal)(const UInt64*, const UInt64*) throw() override { return S_OK; }
    STDMETHOD(SetCompleted)(const UInt64*, const UInt64*) throw() override { return S_OK; }
    STDMETHOD(CryptoGetTextPassword)(BSTR* password) throw() override { return m_password.give(password); }

private:
    Password& m_password;
};

class OutFile final : public ISequentialOutStream, public CMyUnknownImp
{
    Z7_COM_UNKNOWN_IMP_1(ISequentialOutStream)

public:
    explicit OutFile(ChildOutput& out) : m_out(out) {}
    virtual ~OutFile() = default;

    STDMETHOD(Write)(const void* data, UInt32 size, UInt32* processed) throw() override
    {
        if (!m_out.bytes(data, size)) {
            return E_FAIL;
        }
        if (processed) {
            *processed = size;
        }
        return S_OK;
    }

private:
    ChildOutput& m_out;
};

class ExtractCallback final : public IArchiveExtractCallback, public ICryptoGetTextPassword, public CMyUnknownImp
{
    Z7_COM_UNKNOWN_IMP_2(IArchiveExtractCallback, ICryptoGetTextPassword)

public:
    ExtractCallback(IInArchive* archive, Password& password, ChildOutput& out)
        : m_archive(archive)
        , m_password(password)
        , m_out(out)
    {
    }
    virtual ~ExtractCallback() = default;
    bool isGood() const { return m_isGood; }

    STDMETHOD(SetTotal)(UInt64) throw() override { return S_OK; }
    STDMETHOD(SetCompleted)(const UInt64*) throw() override { return S_OK; }
    STDMETHOD(GetStream)(UInt32 index, ISequentialOutStream** stream, Int32 mode) throw() override
    {
        *stream = nullptr;
        m_isWanted = mode == NExtract::NAskMode::kExtract;
        if (!m_isWanted) {
            return S_OK;
        }
        if (!m_out.beginFile(index, Property(m_archive, index, kpidSize).number())) {
            return E_FAIL;
        }
        *stream = new OutFile(m_out);
        (*stream)->AddRef();
        return S_OK;
    }
    STDMETHOD(PrepareOperation)(Int32) throw() override { return S_OK; }
    STDMETHOD(SetOperationResult)(Int32 result) throw() override
    {
        if (m_isWanted && (result != NExtract::NOperationResult::kOK || !m_out.endFile())) {
            m_isGood = false;
            return E_ABORT;
        }
        return S_OK;
    }
    STDMETHOD(CryptoGetTextPassword)(BSTR* password) throw() override { return m_password.give(password); }

private:
    IInArchive* m_archive;
    Password& m_password;
    ChildOutput& m_out;
    bool m_isGood = true;
    bool m_isWanted = false;
};

void list(IInArchive* archive, ChildOutput& out)
{
    UInt32 count = 0;
    archive->GetNumberOfItems(&count);
    for (UInt32 i = 0; i < count; ++i) {
        ChildItem item;
        item.path = Property(archive, i, kpidPath).text();
        item.isFolder = Property(archive, i, kpidIsDir).isTrue();
        item.isEncrypted = Property(archive, i, kpidEncrypted).isTrue();
        item.size = item.isFolder ? 0 : qint64(Property(archive, i, kpidSize).number());
        item.modified = Property(archive, i, kpidMTime).milliseconds();
        const quint32 attributes = quint32(Property(archive, i, kpidAttrib).number());
        item.permissions = item.isFolder ? 0755 : 0644;
        if (attributes & hasUnixMode) {
            item.permissions = (attributes >> 16) & 07777;
            item.isLink = S_ISLNK(attributes >> 16);
        }
        const Property crc(archive, i, kpidCRC);
        item.hasCrc = crc.isThere() && !item.isFolder;
        item.crc = quint32(crc.number());
        item.number = i;
        out.item(item);
    }
}

} // namespace

ArchiveChildEnd readSevenZip(const QByteArray& path, const QString& passwordText, const QList<quint32>& numbers,
                             bool extracts, ChildOutput& out)
{
    Password password{passwordText};
    const auto refused = [&password] {
        return !password.wasAsked           ? ArchiveChildEnd::Damaged
            : password.text.isNull() ? ArchiveChildEnd::NeedsPassword
                                            : ArchiveChildEnd::WrongPassword;
    };
    CMyComPtr<IInArchive> archive;
    if (CreateObject(&sevenZipFormat, &IID_IInArchive, reinterpret_cast<void**>(&archive)) != S_OK) {
        return ArchiveChildEnd::Damaged;
    }
    auto* file = new InFile(path);
    const CMyComPtr<IInStream> stream(file);
    const CMyComPtr<IArchiveOpenCallback> opening(new OpenCallback(password));
    const UInt64 searched = 1 << 16;
    if (!file->isOpen() || archive->Open(stream, &searched, opening) != S_OK) {
        return refused();
    }
    if (!extracts) {
        list(archive, out);
        return out.finishList() ? ArchiveChildEnd::Good : ArchiveChildEnd::Damaged;
    }
    QList<quint32> sorted = numbers;
    std::sort(sorted.begin(), sorted.end());
    auto* extracting = new ExtractCallback(archive, password, out);
    const CMyComPtr<IArchiveExtractCallback> callback(extracting);
    const HRESULT result = archive->Extract(sorted.constData(), UInt32(sorted.size()), 0, callback);
    return result == S_OK && extracting->isGood() ? ArchiveChildEnd::Good : refused();
}

} // namespace chrono_compare::places
