#ifndef TBLMANAGER_H
#define TBLMANAGER_H

#include <QString>
#include <QByteArray>
#include <QVector>
#include <QPair>
#include <QMap>

class TblManager
{
public:
    // Nạp file TBL với encoding tùy chọn (UTF-8, UTF-16...)
    static void loadTbl(const QString &filePath, const char* encodingName = "UTF-8");
    static void clear();

    // GAME -> TOOL (Hiển thị Text + Tag)
    static QString decode(const QByteArray &data);

    // TOOL -> GAME (Chuyển Text về Hex)
    static QByteArray encode(const QString &text);

private:
    static QVector<QPair<QByteArray, QString>> m_hexToText;
    static QMap<QString, QByteArray> m_textToHex;
};

#endif // TBLMANAGER_H
