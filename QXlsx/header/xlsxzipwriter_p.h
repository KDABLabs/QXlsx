// xlsxzipwriter_p.h

#ifndef QXLSX_ZIPWRITER_H
#define QXLSX_ZIPWRITER_H

#include "xlsxglobal.h"

#include <QIODevice>
#include <QScopedPointer>
#include <QString>

QT_BEGIN_NAMESPACE_XLSX

struct ZipWriterPrivate;

class ZipWriter
{
public:
    explicit ZipWriter(const QString &filePath);
    explicit ZipWriter(QIODevice *device);
    ~ZipWriter();

    void addFile(const QString &filePath, QIODevice *device);
    void addFile(const QString &filePath, const QByteArray &data);
    bool error() const;
    void close();

private:
    Q_DISABLE_COPY(ZipWriter)
    void init(QIODevice *device);
    QScopedPointer<ZipWriterPrivate> d;
};

QT_END_NAMESPACE_XLSX

#endif // QXLSX_ZIPWRITER_H
