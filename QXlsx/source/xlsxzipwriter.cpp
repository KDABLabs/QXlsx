// xlsxzipwriter.cpp

#include "xlsxzipwriter_p.h"

#include <QDir>
#include <QFile>

#include <memory>

#include <miniz.h>

QT_BEGIN_NAMESPACE_XLSX

struct ZipWriterPrivate
{
    std::unique_ptr<QFile> ownedFile;
    QIODevice *device = nullptr;
    mz_zip_archive zip{};
    bool initialized = false;
    bool closed      = false;
    bool error       = false;
};

namespace {

size_t writeToDevice(void *opaque, mz_uint64 offset, const void *buffer, size_t size)
{
    auto *device = static_cast<QIODevice *>(opaque);
    if (device->pos() != static_cast<qint64>(offset) &&
        !device->seek(static_cast<qint64>(offset)))
        return 0;
    const qint64 written =
        device->write(static_cast<const char *>(buffer), static_cast<qint64>(size));
    return written < 0 ? 0 : static_cast<size_t>(written);
}

} // namespace

ZipWriter::ZipWriter(const QString &filePath)
    : d(new ZipWriterPrivate)
{
    d->ownedFile.reset(new QFile(filePath));
    d->ownedFile->open(QIODevice::WriteOnly);
    init(d->ownedFile.get());
}

ZipWriter::ZipWriter(QIODevice *device)
    : d(new ZipWriterPrivate)
{
    Q_ASSERT(device);
    init(device);
}

ZipWriter::~ZipWriter()
{
    close();
}

void ZipWriter::init(QIODevice *device)
{
    d->device = device;
    if (!device->isOpen())
        device->open(QIODevice::WriteOnly);
    if (!device->isWritable()) {
        d->error = true;
        return;
    }

    d->zip.m_pWrite     = writeToDevice;
    d->zip.m_pIO_opaque = device;
    d->initialized      = mz_zip_writer_init_v2(&d->zip, 0, 0);
    d->error            = !d->initialized;
}

bool ZipWriter::error() const
{
    return d->error;
}

void ZipWriter::addFile(const QString &filePath, QIODevice *device)
{
    Q_ASSERT(device);
    bool opened = false;
    if (!(device->openMode() & QIODevice::ReadOnly)) {
        if (!device->open(QIODevice::ReadOnly)) {
            d->error = true;
            return;
        }
        opened = true;
    }
    addFile(filePath, device->readAll());
    if (opened)
        device->close();
}

void ZipWriter::addFile(const QString &filePath, const QByteArray &data)
{
    if (!d->initialized || d->closed) {
        d->error = true;
        return;
    }

    const QByteArray name = QDir::fromNativeSeparators(filePath).toUtf8();
    if (!mz_zip_writer_add_mem(&d->zip,
                               name.constData(),
                               data.constData(),
                               static_cast<size_t>(data.size()),
                               MZ_DEFAULT_LEVEL))
        d->error = true;
}

void ZipWriter::close()
{
    if (d->closed)
        return;
    d->closed = true;

    if (d->initialized) {
        if (!mz_zip_writer_finalize_archive(&d->zip))
            d->error = true;
        mz_zip_writer_end(&d->zip);
    }
    d->device->close();
}

QT_END_NAMESPACE_XLSX
