#include "translationmodel.h"
#include <QJsonArray>
#include <QJsonObject>

TranslationModel::TranslationModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int TranslationModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return static_cast<int>(m_entries.size()); // Sửa m_data -> m_entries
}

int TranslationModel::columnCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return 3; // ID, Original, Status
}

QVariant TranslationModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_entries.size()) // Sửa m_data -> m_entries
        return QVariant();

    const auto& item = m_entries[index.row()]; // Sửa m_data -> m_entries

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case 0: return item.id;
        case 1: return item.original;
        case 2: // Status
            if (item.original.isEmpty()) return "---";
            if (item.translated.isEmpty()) return "Mới";
            if (item.translated == item.original) return "Gốc";
            return "Đã dịch";
        }
    }
    return QVariant();
}

QVariant TranslationModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole || orientation != Qt::Horizontal)
        return QVariant();

    switch (section) {
    case 0: return "ID";
    case 1: return "Original Text";
    case 2: return "Status";
    default: return QVariant();
    }
}

void TranslationModel::setEntries(const std::vector<TranslationEntry> &entries)
{
    beginResetModel();
    m_entries = entries; // Sửa m_data -> m_entries
    endResetModel();
}

void TranslationModel::appendEntry(const TranslationEntry &entry)
{
    int newRow = m_entries.size(); // Sửa m_data -> m_entries
    beginInsertRows(QModelIndex(), newRow, newRow);
    m_entries.push_back(entry); // Sửa m_data -> m_entries
    endInsertRows();
}

// Hàm này phải khớp signature với file .h
const TranslationEntry& TranslationModel::getEntry(int row) const
{
    // Thêm kiểm tra an toàn
    if (row < 0 || row >= m_entries.size()) {
        static TranslationEntry empty;
        return empty;
    }
    return m_entries[row]; // Sửa m_data -> m_entries
}

void TranslationModel::updateTranslation(int row, const QString &text)
{
    if (row < 0 || row >= m_entries.size()) return; // Sửa m_data -> m_entries

    m_entries[row].translated = text; // Sửa m_data -> m_entries

    // Báo cho bảng biết dữ liệu cột Status (2) có thể đã thay đổi
    emit dataChanged(index(row, 2), index(row, 2), {Qt::DisplayRole});
}

QJsonArray TranslationModel::toJson() const
{
    QJsonArray array;
    for (const auto& item : m_entries) { // Sửa m_data -> m_entries
        QJsonObject obj;
        obj["id"] = item.id;
        obj["o"] = item.original;
        obj["t"] = item.translated;
        obj["off"] = item.dataOffset;
        array.append(obj);
    }
    return array;
}

void TranslationModel::fromJson(const QJsonArray &array)
{
    std::vector<TranslationEntry> newEntries;
    for (const auto& val : array) {
        QJsonObject obj = val.toObject();
        TranslationEntry item;
        item.id = obj["id"].toString();
        item.original = obj["o"].toString();
        item.translated = obj["t"].toString();
        item.dataOffset = obj["off"].toInt();
        // Bỏ dòng item.isDone đi vì struct không có

        newEntries.push_back(item);
    }
    setEntries(newEntries);
}

std::vector<TranslationEntry> TranslationModel::getEntries() const
{
    return m_entries; // Trả về toàn bộ danh sách câu thoại cho Mainwindow dùng
}
