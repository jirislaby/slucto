#include <QDebug>

#include "itemmodel.h"

QVariant ItemModel::itemId(int row) const
{
    return QSqlTableModel::data(QSqlTableModel::index(row, 0), Qt::EditRole);
}

QVariant ItemModel::data(const QModelIndex &index, int role) const
{
    if (index.column() < first)
        return QSqlTableModel::data(index, role);

    if (role != Qt::DisplayRole && role != Qt::EditRole)
        return QVariant();

    int id = itemId(index.row()).toInt();
    int col = index.column();
    if (col == first) {
        return counts.value(id, 0);
    } else if (col == first + 1) {
        return comments.value(id, QString(""));
    } else {
        qWarning("unhandled column");
        return QVariant();
    }
}

bool ItemModel::setData(const QModelIndex &index, const QVariant &value,
                        int role)
{
    if (index.column() < first || role != Qt::EditRole)
        return QSqlTableModel::setData(index, value, role);

    QVariant idVar = itemId(index.row());
    if (idVar.isNull()) {
        /* the item is not stored in the DB yet */
        return false;
    }
    int id = idVar.toInt();

    int col = index.column();
    if (col == first) {
        int val = value.toInt();
        if (val < 0)
            return false;
        if (val)
            counts[id] = val;
        else
            counts.remove(id);
    } else if (col == first + 1) {
        comments[id] = value.toString();
    } else {
        qWarning("unhandled column");
        return false;
    }

    emit dataChanged(index, index);

    return true;
}

Qt::ItemFlags ItemModel::flags(const QModelIndex &index) const
{
    Qt::ItemFlags flags = QSqlTableModel::flags(index);

    if (index.column() >= first || isDirty(index))
        flags |= Qt::ItemIsEditable;
    else
        flags &= ~Qt::ItemIsEditable;

    return flags;
}
