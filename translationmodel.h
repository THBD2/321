#ifndef TRANSLATIONMODEL_H
#define TRANSLATIONMODEL_H

#include <QAbstractTableModel>
#include <vector>
#include <QString>
#include <QJsonArray>  // Thêm cái này
#include <QJsonObject> // Thêm cái này
#include <QByteArray> //

struct TranslationEntry {
    QString id;
    QString original;
    QString translated;
    int dataOffset = 0; // Đã thêm dataOffset
     QByteArray attributes;
     quint32 realId = 0; // Lưu ID gốc của game (từ MID1)
};

class TranslationModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    explicit TranslationModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    void setEntries(const std::vector<TranslationEntry> &entries);
    void appendEntry(const TranslationEntry &entry);
    const TranslationEntry& getEntry(int row) const; // Chú ý: trả về tham chiếu const
    void updateTranslation(int row, const QString &text);

    QJsonArray toJson() const;
    void fromJson(const QJsonArray &array);
   std::vector<TranslationEntry> getEntries() const;
private:
    std::vector<TranslationEntry> m_entries; // Tên biến chuẩn là m_entries
};

#endif // TRANSLATIONMODEL_H
