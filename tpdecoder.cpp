#include "TpDecoder.h"
#include <QFile>
#include <QFileInfo>

// Định nghĩa cấu trúc Header theo chuẩn Nintendo (Big Endian)
#pragma pack(push, 1)

struct RarcHeader {
    char magic[4];          // "RARC"
    quint32 fileSize;       // BE
    quint32 headerSize;     // BE (thường là 32)
    quint32 dataOffset;     // BE (Offset bắt đầu vùng data file)
    quint32 unknown[4];
};

struct RarcNodeBlockHeader {
    quint32 dirCount;       // BE
    quint32 dirOffset;      // BE
    quint32 fileCount;      // BE <--- ĐÂY LÀ SỐ LƯỢNG FILE CẦN ĐỌC
    quint32 fileOffset;     // BE (Offset bắt đầu danh sách file entry)
    quint32 strTableSize;   // BE
    quint32 strTableOffset; // BE
    quint16 nextFreeFileIndex;
    quint8 keepInRam;
    quint8 pad;
};

struct RarcFileEntry {
    quint16 fileId;         // BE
    quint16 nameHash;       // BE
    quint8  type;           // 0x02 = File, 0x11 = Directory
    quint8  pad;
    quint16 nameOffset;     // BE (Vị trí tên trong String Table)
    quint32 dataOffset;     // BE (Vị trí data tính từ RarcHeader->dataOffset)
    quint32 dataSize;       // BE
    quint32 padding;
};

#pragma pack(pop)

TpDecoder::TpDecoder() {}

quint32 TpDecoder::readUInt32BE(const char *data) {
    // Đọc 4 byte và đảo ngược thứ tự (Big Endian -> Little Endian của PC)
    return qFromBigEndian(*reinterpret_cast<const quint32*>(data));
}

bool TpDecoder::isYaz0(const QByteArray &data) {
    if (data.size() < 4) return false;
    return data.startsWith("Yaz0");
}

// Hàm giải nén Yaz0 cơ bản (Nếu bạn đã có thư viện oead/yaz0 thì có thể thay thế)
QByteArray TpDecoder::decompressYaz0(const QByteArray &data) {
    if (data.size() < 16) return QByteArray();

    // Đọc kích thước thật (Uncompressed Size) tại offset 4
    quint32 uncompressedSize = readUInt32BE(data.constData() + 4);

    // Log kiểm tra xem size đọc đúng chưa (Fix lỗi size 192)
    qDebug() << ">> Yaz0 Detected. Real Uncompressed Size:" << uncompressedSize;

    QByteArray result(uncompressedSize, 0);
    const quint8* src = reinterpret_cast<const quint8*>(data.constData()) + 16;
    quint8* dst = reinterpret_cast<quint8*>(result.data());

    int srcPos = 0;
    int dstPos = 0;
    quint32 validBitCount = 0;
    quint8 currCodeByte = 0;

    while (dstPos < uncompressedSize && srcPos < data.size() - 16) {
        if (validBitCount == 0) {
            currCodeByte = src[srcPos++];
            validBitCount = 8;
        }

        if ((currCodeByte & 0x80) != 0) {
            // Copy trực tiếp 1 byte
            if (dstPos >= uncompressedSize) break;
            dst[dstPos++] = src[srcPos++];
        } else {
            // RLE nén
            quint8 byte1 = src[srcPos++];
            quint8 byte2 = src[srcPos++];

            quint32 dist = ((byte1 & 0x0F) << 8) | byte2;
            quint32 numBytes = (byte1 >> 4) + 2;

            if (byte1 >> 4 == 0) {
                numBytes = src[srcPos++] + 0x12;
            }

            // Copy từ vùng đã giải nén
            for (int i = 0; i < numBytes; ++i) {
                if (dstPos >= uncompressedSize) break;
                dst[dstPos] = dst[dstPos - dist - 1];
                dstPos++;
            }
        }
        currCodeByte <<= 1;
        validBitCount--;
    }

    return result;
}

QList<TpFileEntry> TpDecoder::parseRarc(const QByteArray &rarcData) {
    QList<TpFileEntry> extractedFiles;

    if (rarcData.size() < sizeof(RarcHeader)) {
        qDebug() << "Error: File too small to be RARC.";
        return extractedFiles;
    }

    const char* raw = rarcData.constData();
    const RarcHeader* header = reinterpret_cast<const RarcHeader*>(raw);

    if (QByteArray(header->magic, 4) != "RARC") {
        qDebug() << "Error: Invalid RARC Magic.";
        return extractedFiles;
    }

    // Đọc các thông số Header (QUAN TRỌNG: DÙNG qFromBigEndian)
    quint32 headerSize = qFromBigEndian(header->headerSize);
    quint32 dataStartOffset = qFromBigEndian(header->dataOffset) + 0x20; // Base offset cho file data

    // Node Block nằm ngay sau Header
    const RarcNodeBlockHeader* nodeBlock = reinterpret_cast<const RarcNodeBlockHeader*>(raw + headerSize);

    quint32 fileCount = qFromBigEndian(nodeBlock->fileCount);
    quint32 fileListOffset = qFromBigEndian(nodeBlock->fileOffset) + headerSize;
    quint32 stringTableOffset = qFromBigEndian(nodeBlock->strTableOffset) + headerSize;

    qDebug() << ">> RARC Parsed Successfully.";
    qDebug() << "   Header Size:" << headerSize;
    qDebug() << "   File Count:" << fileCount; // Hy vọng không còn là 8272 nữa

    // Loop qua danh sách file
    for (quint32 i = 0; i < fileCount; ++i) {
        quint32 currentEntryOffset = fileListOffset + (i * sizeof(RarcFileEntry));
        const RarcFileEntry* entry = reinterpret_cast<const RarcFileEntry*>(raw + currentEntryOffset);

        // Lấy tên file
        quint16 nameOffset = qFromBigEndian(entry->nameOffset);
        QString fileName = QString::fromLatin1(raw + stringTableOffset + nameOffset);

        // Bỏ qua các thư mục (Type 0x02 là file)
        // Lưu ý: Đừng check type vội nếu không chắc, cứ check tên file
        if (fileName == "." || fileName == "..") continue;

        // Lấy dữ liệu file
        quint32 fileDataOffset = qFromBigEndian(entry->dataOffset);
        quint32 fileDataSize = qFromBigEndian(entry->dataSize);

        // Offset data của file tính từ base data offset
        quint32 absoluteOffset = dataStartOffset + fileDataOffset;

        if (absoluteOffset + fileDataSize <= (quint32)rarcData.size()) {
            QByteArray fileContent = rarcData.mid(absoluteOffset, fileDataSize);

            // Log file tìm thấy
            // qDebug() << "   Found:" << fileName << "Size:" << fileDataSize;

            extractedFiles.append({fileName, fileContent});
        }
    }

    return extractedFiles;
}

QList<TpFileEntry> TpDecoder::extractArc(const QString &filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qDebug() << "Cannot open file:" << filePath;
        return {};
    }

    QByteArray data = file.readAll();
    file.close();

    qDebug() << "Processing:" << filePath;

    // Bước 1: Kiểm tra và giải nén Yaz0 nếu cần
    if (isYaz0(data)) {
        data = decompressYaz0(data);
        if (data.isEmpty()) {
            qDebug() << "Yaz0 Decompression Failed!";
            return {};
        }
    }

    // Bước 2: Parse RARC
    return parseRarc(data);
}
