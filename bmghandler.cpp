#include "bmghandler.h"
#include "tblmanager.h"
#include <QFile>
#include <QDebug>
#include <QDataStream>
#include <QtEndian>
#include <cstring>

// ======================= Helper ==========================
void writeU8(QByteArray &data, quint8 val) { data.append((char)val); }
void writeU16(QByteArray &data, quint16 val) { val = qToBigEndian(val); data.append((const char*)&val, 2); }
void writeU32(QByteArray &data, quint32 val) { val = qToBigEndian(val); data.append((const char*)&val, 4); }
void pad4(QByteArray &data) { while (data.size() % 4 != 0) data.append((char)0x00); }
void pad32(QByteArray &data) { while (data.size() % 32 != 0) data.append((char)0x00); }

BmgHandler::BmgHandler() {}

// =========================================================
// 1️⃣ ENCODE TEXT (giữ nguyên control code {1A...})
// =========================================================
QByteArray BmgHandler::encodeText(const QString &text) {
    QByteArray data;
    int i = 0;

    while (i < text.length()) {
        QChar c = text[i];

        // Tag dạng {1A...}
        if (c == '{') {
            int close = text.indexOf('}', i);
            if (close != -1) {
                QString tag = text.mid(i + 1, close - i - 1).trimmed();

                // --- RAW HEX tag ---
                if (tag.startsWith("1A") || tag.startsWith("1a")) {
                    QByteArray raw = QByteArray::fromHex(tag.toLatin1());
                    if (!raw.isEmpty()) {
                        data.append(raw);
                        i = close + 1;
                        continue;
                    }
                }

                // --- Tag chữ thông thường ---
                QByteArray encodedTag = TblManager::encode("{" + tag + "}");
                if (encodedTag.endsWith('\0')) encodedTag.chop(1);
                data.append(encodedTag);
                i = close + 1;
                continue;
            }
        }

        // Xuống dòng
        if (c == '\n') {
            data.append((char)0x0A);
            i++;
            continue;
        }

        // Ký tự thường
        QString s;
        s.append(c);
        QByteArray enc = TblManager::encode(s);
        if (enc.endsWith('\0')) enc.chop(1);
        data.append(enc);
        i++;
    }

    data.append((char)0x00);
    return data;
}

QString BmgHandler::sanitizeText(const QByteArray &data) {
    return TblManager::decode(data);
}

std::vector<TranslationEntry> BmgHandler::loadBmg(const QString &filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return loadBmgFromData(file.readAll());
}

// =========================================================
// 2️⃣ LOAD (giữ nguyên FLW1/FLI1 với padding thật)
// =========================================================
std::vector<TranslationEntry> BmgHandler::loadBmgFromData(const QByteArray &data) {
    std::vector<TranslationEntry> entries;
    m_otherSections.clear();

    if (data.size() < 32) return entries;
    const char* raw = data.constData();

    if (strncmp(raw, "MESGbmg1", 8) != 0) return entries;

    quint32 numSections = qFromBigEndian(*(quint32*)(raw + 12));
    m_originalEncoding = qFromBigEndian(*(quint32*)(raw + 16));

    quint32 currentOffset = 32;
    const char* inf1Base = nullptr;
    quint16 entryCount = 0;
    const char* dat1Data = nullptr;
    quint32 dat1Size = 0;
    const char* mid1Base = nullptr;

    for (quint32 i = 0; i < numSections; ++i) {
        if (currentOffset + 8 > (quint32)data.size()) break;

        const char* magic = raw + currentOffset;
        quint32 secSize = qFromBigEndian(*(quint32*)(raw + currentOffset + 4));

        // Căn lề 32 byte
        quint32 alignedSize = secSize;
        while (alignedSize % 32 != 0) alignedSize++;

        // --- NEW FIX ---
        quint32 endOffset;
        if (i == numSections - 1) {
            endOffset = data.size(); // Section cuối cùng lấy hết file
        } else {
            endOffset = currentOffset + alignedSize;
            // Nuốt luôn padding sau section nếu có
            while (endOffset < (quint32)data.size() && raw[endOffset] == 0x00)
                endOffset++;
        }
        quint32 blobSize = endOffset - currentOffset;

        // Xử lý từng section
        if (strncmp(magic, "INF1", 4) == 0) {
            entryCount = qFromBigEndian(*(quint16*)(raw + currentOffset + 8));
            m_infEntrySize = qFromBigEndian(*(quint16*)(raw + currentOffset + 10));
            inf1Base = raw + currentOffset + 16;
        } else if (strncmp(magic, "DAT1", 4) == 0) {
            dat1Data = raw + currentOffset + 8;
            dat1Size = secSize - 8;
        } else if (strncmp(magic, "MID1", 4) == 0) {
            m_mid1Unknown = qFromBigEndian(*(quint16*)(raw + currentOffset + 10));
            mid1Base = raw + currentOffset + 16;
        } else {
            QByteArray secBlob = data.mid(currentOffset, blobSize);
            m_otherSections.push_back(secBlob);
            qDebug() << "→ Saved raw section:" << QByteArray(magic, 4)
                     << "start=0x" << QString::number(currentOffset,16)
                     << "end=0x" << QString::number(endOffset,16)
                     << "size=" << secBlob.size();
        }

        currentOffset = endOffset;
    }

    if (!inf1Base || !dat1Data) return entries;

    // Parse INF1
    struct TempInfo { quint32 offset; QByteArray attr; };
    QList<TempInfo> info;
    for (int i = 0; i < entryCount; ++i) {
        const char* ptr = inf1Base + (i * m_infEntrySize);
        quint32 off; memcpy(&off, ptr, 4);
        QByteArray attr;
        if (m_infEntrySize > 4) attr = QByteArray(ptr + 4, m_infEntrySize - 4);
        info.append({ qFromBigEndian(off), attr });
    }
    info.append({ dat1Size, QByteArray() });

    // Parse MID1
    QList<quint32> ids;
    if (mid1Base) {
        for (int i = 0; i < entryCount; ++i) {
            quint32 id; memcpy(&id, mid1Base + (i * 4), 4);
            ids.append(qFromBigEndian(id));
        }
    }

    // Parse DAT1
    for (int i = 0; i < entryCount; ++i) {
        quint32 start = info[i].offset;
        quint32 next = info[i+1].offset;
        if (start >= dat1Size) continue;
        quint32 limit = (next > start) ? next : dat1Size;
        if (limit > dat1Size) limit = dat1Size;

        quint32 cur = start;
        while (cur < limit) {
            if ((uchar)dat1Data[cur] == 0x00) break;
            if ((uchar)dat1Data[cur] == 0x1A) {
                if (cur + 1 >= limit) { cur++; break; }
                quint8 cmd = (uchar)dat1Data[cur+1];
                int skip = 2;
                if (cmd == 0x05) skip = 5;
                else if (cmd == 0x06) skip = 6;
                else if (cmd == 0x07 || cmd == 0x08 || cmd == 0x09)
                    skip = 3 + (uchar)dat1Data[cur+2];
                cur += skip;
            } else cur++;
        }

        QByteArray rawText(dat1Data + start, cur - start);
        TranslationEntry e;
        e.realId = (i < ids.size()) ? ids[i] : i;
        e.id = QString("%1").arg(e.realId, 4, 16, QChar('0')).toUpper();
        e.original = sanitizeText(rawText);
        e.translated = "";
        e.dataOffset = start;
        e.attributes = info[i].attr;
        entries.push_back(e);
    }
    return entries;
}

// =========================================================
// 3️⃣ EXPORT
// =========================================================
bool BmgHandler::exportBmg(const QString &filePath, const std::vector<TranslationEntry> &entries) {
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;

    QByteArray inf, dat, mid;
    dat.append((char)0x00);
    QList<quint32> offsets;

    // --- DAT1 ---
    for (const auto &e : entries) {
        offsets.append(dat.size());
        QString txt = e.translated.isEmpty() ? e.original : e.translated;
        QByteArray encoded = encodeText(txt);
        qDebug() << QString("ID %1 | EncLen=%2").arg(e.id).arg(encoded.size());
        dat.append(encoded);
        if (dat.size() % 2 != 0) dat.append((char)0x00);
    }

    // --- INF1 ---
    writeU16(inf, entries.size());
    writeU16(inf, m_infEntrySize);
    writeU32(inf, 0);
    for (int i = 0; i < entries.size(); ++i) {
        writeU32(inf, offsets[i]);
        if (m_infEntrySize > 4) {
            if (entries[i].attributes.size() == (m_infEntrySize - 4))
                inf.append(entries[i].attributes);
            else
                for (int k = 0; k < m_infEntrySize - 4; k++) writeU8(inf, 0);
        }
    }

    // --- MID1 ---
    writeU16(mid, entries.size());
    writeU16(mid, m_mid1Unknown != 0 ? m_mid1Unknown : 0x1001);
    writeU32(mid, 0);
    for (const auto &e : entries) writeU32(mid, e.realId);

    pad32(inf);
    pad32(dat);
    pad32(mid);

    // Tính kích thước thật của từng section (bao gồm header 8 byte)
    quint32 infSize = 8 + inf.size();
    quint32 datSize = 8 + dat.size();
    quint32 midSize = 8 + mid.size();

    // Tổng kích thước các section còn lại
    quint32 others = 0;
    for (auto &b : m_otherSections)
        others += b.size();

    // Tổng kích thước file (header + tất cả section)
    quint32 fileSize = 32 + infSize + datSize + midSize + others;

    // --- GHI HEADER ---
    QDataStream out(&file);
    out.writeRawData("MESGbmg1", 8);

    // Header
    QByteArray hdr;
    writeU32(hdr, fileSize);
    writeU32(hdr, 3 + m_otherSections.size());  // tổng số section thật
    writeU32(hdr, m_originalEncoding != 0 ? m_originalEncoding : 1);
    for (int i = 0; i < 12; i++) writeU8(hdr, 0);
    out.writeRawData(hdr.constData(), hdr.size());

    // --- GHI SECTION ---
    auto writeSec = [&](const char *m, quint32 s, const QByteArray &c) {
        out.writeRawData(m, 4);
        QByteArray sz; writeU32(sz, s);
        out.writeRawData(sz.constData(), 4);
        out.writeRawData(c.constData(), c.size());
    };

    writeSec("INF1", infSize, inf);
    writeSec("DAT1", datSize, dat);
    writeSec("MID1", midSize, mid);

    // --- GHI FLW1/FLI1 GIỮ NGUYÊN ---
    for (auto &b : m_otherSections) {
        // đảm bảo chúng cũng 32-aligned
        QByteArray temp = b;
        pad32(temp);
        out.writeRawData(temp.constData(), temp.size());
        qDebug() << "→ wrote extra section block:" << temp.size();
    }

    file.close();

    // Debug alignment
    qDebug() << "INF1=" << infSize << "DAT1=" << datSize
             << "MID1=" << midSize << "OTHERS=" << others
             << "TOTAL=" << fileSize;

    return true;
}
