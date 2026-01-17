#ifndef TPDECODER_H
#define TPDECODER_H

#include <QByteArray>
#include <QString>
#include <QList>
#include <QDebug>
#include <QtEndian> // Thư viện quan trọng để xử lý Big Endian

struct TpFileEntry {
    QString fileName;
    QByteArray data;
};

class TpDecoder
{
public:
    TpDecoder();

    // Hàm chính: Đưa vào đường dẫn file .arc, trả về danh sách các file đã giải nén (bao gồm BMG)
    static QList<TpFileEntry> extractArc(const QString &filePath);

private:
    // Xử lý Yaz0 (Nén)
    static bool isYaz0(const QByteArray &data);
    static QByteArray decompressYaz0(const QByteArray &data);
    static quint32 readUInt32BE(const char* data); // Hàm đọc 4 byte Big Endian an toàn

    // Xử lý RARC (File hệ thống)
    static QList<TpFileEntry> parseRarc(const QByteArray &rarcData);
};

#endif // TPDECODER_H
