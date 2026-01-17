#include "tblmanager.h"
#include <QFile>
#include <QTextStream>
#include <QDebug>
#include <algorithm>
#include <QStringDecoder>

QVector<QPair<QByteArray, QString>> TblManager::m_hexToText;
QMap<QString, QByteArray> TblManager::m_textToHex;

void TblManager::loadTbl(const QString &filePath, const char* encodingName) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return;

    QByteArray fileData = file.readAll();
    file.close();

    QString content;
    QStringDecoder decoder(encodingName);
    if (decoder.isValid()) content = decoder.decode(fileData);
    else content = QString::fromUtf8(fileData);

    QTextStream in(&content);
    while (!in.atEnd()) {
        QString line = in.readLine();
        if (line.trimmed().isEmpty()) continue; // Bỏ dòng trống

        int eqPos = line.indexOf('=');
        if (eqPos == -1) continue;

        QString hexStr = line.left(eqPos).trimmed();
        QString valStr = line.mid(eqPos + 1); // Không trim value để giữ dấu cách

        // Fix lỗi dấu xuống dòng của Windows
        if (valStr.endsWith('\r')) valStr.chop(1);
        if (hexStr == "20" && valStr.isEmpty()) valStr = " ";

        QByteArray hexData = QByteArray::fromHex(hexStr.toLatin1());
        if (!hexData.isEmpty()) {
            m_hexToText.append({hexData, valStr});
            if (!m_textToHex.contains(valStr)) m_textToHex.insert(valStr, hexData);
        }
    }

    // Sắp xếp mã dài lên trước để ưu tiên khớp lệnh dài
    std::sort(m_hexToText.begin(), m_hexToText.end(),
              [](const QPair<QByteArray, QString> &a, const QPair<QByteArray, QString> &b) {
                  return a.first.size() > b.first.size();
              });
}

void TblManager::clear() {
    m_hexToText.clear();
    m_textToHex.clear();
}

// --- DECODE (Dùng khi Load file) ---
QString TblManager::decode(const QByteArray &data) {
    QString result;
    int i = 0;
    while (i < data.size()) {
        bool found = false;

        // 1. Tra cứu TBL
        for (const auto &pair : m_hexToText) {
            int len = pair.first.size();
            if (i + len <= data.size()) {
                if (memcmp(data.constData() + i, pair.first.constData(), len) == 0) {
                    result += pair.second;
                    i += len;
                    found = true;
                    break;
                }
            }
        }
        if (found) continue;

        // 2. Xử lý mã lệnh 1A chưa có trong TBL (Fallback)
        unsigned char b = (unsigned char)data[i];
        if (b == 0x1A) {
            int len = 2;
            if (i + 1 < data.size()) {
                unsigned char cmd = (unsigned char)data[i+1];
                if (cmd == 0x05) len = 5;
                else if (cmd == 0x06) len = 6;
                else if ((cmd == 0x07 || cmd == 0x08 || cmd == 0x09) && i + 2 < data.size()) {
                    len = 3 + (unsigned char)data[i+2];
                }
            }
            if (i + len > data.size()) len = data.size() - i;

            // Chuyển thành tag Hex thô để không mất dữ liệu: {1A05...}
            QString rawHex = data.mid(i, len).toHex().toUpper();
            result += "{" + rawHex + "}";
            i += len;
            continue;
        }

        // 3. Fallback ký tự thường
        result += (char)b;
        i++;
    }
    return result;
}

// --- ENCODE (Dùng khi Save file) ---
QByteArray TblManager::encode(const QString &text) {
    QByteArray result;
    // Chuẩn hóa xuống dòng về \n
    QString input = text;
    input.replace("\r\n", "\n");
    input.replace("\r", "\n");

    int i = 0;
    while (i < input.length()) {

        // 1. Xử lý Tag {...} hoặc [...]
        if (input[i] == '{' || input[i] == '[') {
            QChar closeChar = (input[i] == '{') ? '}' : ']';
            int closePos = input.indexOf(closeChar, i);

            if (closePos != -1) {
                QString potentialTag = input.mid(i, closePos - i + 1);

                // Tra TBL
                if (m_textToHex.contains(potentialTag)) {
                    result.append(m_textToHex[potentialTag]);
                    i = closePos + 1;
                    continue;
                }

                // Phục hồi Tag Hex thô {1A...}
                if (potentialTag.startsWith("{1A") || potentialTag.startsWith("[1A")) {
                    QString hexStr = potentialTag.mid(1, potentialTag.length() - 2);
                    QByteArray rawBytes = QByteArray::fromHex(hexStr.toLatin1());
                    if (!rawBytes.isEmpty()) {
                        result.append(rawBytes);
                        i = closePos + 1;
                        continue;
                    }
                }
            }
        }

        // 2. Xử lý Enter (Cơ chế Kruptar)
        if (input[i] == '\n') {
            // Nếu 2 Enter liên tiếp -> Mã ngắt trang
            if (i + 1 < input.length() && input[i+1] == '\n') {
                // Mã 1A 09 00 00 (Wait Input)
                result.append(QByteArray::fromHex("1A090000"));
                i += 2;
            } else {
                // Enter thường -> 0A
                result.append((char)0x0A);
                i++;
            }
            continue;
        }

        // 3. Ký tự đơn (Tra TBL)
        QString singleChar = input.mid(i, 1);
        if (m_textToHex.contains(singleChar)) {
            result.append(m_textToHex[singleChar]);
            i++;
            continue;
        }

        // 4. Mặc định
        result.append(input[i].toLatin1());
        i++;
    }

    // Kết thúc chuỗi
    result.append((char)0x00);
    return result;
}
