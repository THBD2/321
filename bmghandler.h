#ifndef BMGHANDLER_H
#define BMGHANDLER_H

#include <QString>
#include <vector>
#include <QByteArray>
#include <QtEndian>
#include "translationmodel.h"

class BmgHandler {
public:
    BmgHandler();
    std::vector<TranslationEntry> loadBmg(const QString &filePath);
    std::vector<TranslationEntry> loadBmgFromData(const QByteArray &data);

    // --- SỬA DÒNG NÀY (CHỈ CÒN 2 THAM SỐ) ---
    bool exportBmg(const QString &filePath, const std::vector<TranslationEntry> &entries);
    // ----------------------------------------

    QByteArray encodeText(const QString &text);

private:
    QString sanitizeText(const QByteArray &data);

    // Các biến lưu trạng thái file gốc
    quint32 m_originalEncoding = 0;
    quint16 m_mid1Unknown = 0;
    quint16 m_infEntrySize = 8;

    // Lưu các section lạ (FLW1, FLI1...)
    std::vector<QByteArray> m_otherSections;
};

#endif // BMGHANDLER_H
