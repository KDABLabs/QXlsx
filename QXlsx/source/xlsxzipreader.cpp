// xlsxzipreader.cpp

#include "xlsxzipreader_p.h"

#include <QFile>

#include <limits>
#include <memory>

#include <miniz.h>

QT_BEGIN_NAMESPACE_XLSX

struct ZipReaderPrivate
{
    std::unique_ptr<QFile> ownedFile;
    QIODevice *device = nullptr;
    mz_zip_archive zip{};
    bool valid = false;
};

namespace {

size_t readFromDevice(void *opaque, mz_uint64 offset, void *buffer, size_t size)
{
    auto *device = static_cast<QIODevice *>(opaque);
    if (!device->seek(static_cast<qint64>(offset)))
        return 0;
    const qint64 read = device->read(static_cast<char *>(buffer), static_cast<qint64>(size));
    return read < 0 ? 0 : static_cast<size_t>(read);
}

} // namespace

ZipReader::ZipReader(const QString &filePath)
    : d(new ZipReaderPrivate)
{
    d->ownedFile.reset(new QFile(filePath));
    d->ownedFile->open(QIODevice::ReadOnly);
    init(d->ownedFile.get());
}

ZipReader::ZipReader(QIODevice *device)
    : d(new ZipReaderPrivate)
{
    Q_ASSERT(device);
    init(device);
}

ZipReader::~ZipReader()
{
    if (d->valid)
        mz_zip_reader_end(&d->zip);
    d->device->close();
}

void ZipReader::init(QIODevice *device)
{
    d->device = device;
    if (!device->isReadable())
        return;

    d->zip.m_pRead      = readFromDevice;
    d->zip.m_pIO_opaque = device;
    d->valid            = mz_zip_reader_init(&d->zip, static_cast<mz_uint64>(device->size()), 0);
    if (!d->valid)
        return;

    const mz_uint count = mz_zip_reader_get_num_files(&d->zip);
    for (mz_uint i = 0; i < count; ++i) {
        mz_zip_archive_file_stat stat;
        if (mz_zip_reader_file_stat(&d->zip, i, &stat) && !stat.m_is_directory)
            m_filePaths.append(QString::fromUtf8(stat.m_filename));
    }
}

bool ZipReader::exists() const
{
    return !d->ownedFile || d->ownedFile->exists();
}

QStringList ZipReader::filePaths() const
{
    return m_filePaths;
}

QByteArray ZipReader::fileData(const QString &fileName) const
{
    if (!d->valid)
        return QByteArray();

    const int index = mz_zip_reader_locate_file(
        &d->zip, fileName.toUtf8().constData(), nullptr, MZ_ZIP_FLAG_CASE_SENSITIVE);
    if (index < 0)
        return QByteArray();

    mz_zip_archive_file_stat stat;
    if (!mz_zip_reader_file_stat(&d->zip, static_cast<mz_uint>(index), &stat))
        return QByteArray();

    using SizeType = decltype(QByteArray().size());
    if (stat.m_uncomp_size == 0 ||
        stat.m_uncomp_size > static_cast<mz_uint64>(std::numeric_limits<SizeType>::max()))
        return QByteArray();

    QByteArray data(static_cast<SizeType>(stat.m_uncomp_size), Qt::Uninitialized);
    if (!mz_zip_reader_extract_to_mem(
            &d->zip, static_cast<mz_uint>(index), data.data(), static_cast<size_t>(data.size()), 0))
        return QByteArray();
    return data;
}

QT_END_NAMESPACE_XLSX
