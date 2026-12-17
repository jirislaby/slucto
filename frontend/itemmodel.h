#ifndef ITEMMODEL_H
#define ITEMMODEL_H

#include <QMap>
#include <QModelIndex>
#include <QSqlTableModel>
#include <QString>
#include <Qt>

class ItemModel : public QSqlTableModel
{
private:
    /* indexed by item ID, so that they survive filtering/sorting */
    QMap<int, int> counts;
    QMap<int, QString> comments;
    int first;

    QVariant itemId(int row) const;

public:
    ItemModel() : counts(), comments(), first(0) {}

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const;
    bool setData(const QModelIndex &index, const QVariant &value,
                            int role = Qt::EditRole);
    Qt::ItemFlags flags(const QModelIndex &index) const;

    void setFirst(int first) { this->first = first; }
    const QMap<int, int> &getCounts() const { return counts; }
    QString getComment(int id) const { return comments.value(id); }
};

#endif // ITEMMODEL_H
