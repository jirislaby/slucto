#ifndef DATABASE_H
#define DATABASE_H

#include <QString>
#include <QVariant>

namespace Database {

/* ~/.config/slucto/slucto.db */
QString defaultPath();

/* opens an existing database @path and enables foreign keys */
[[nodiscard]] bool open(const QString &path, QString *error = nullptr);

/* creates a new empty database at @path (which must not exist) and opens it */
[[nodiscard]] bool create(const QString &path, QString *error = nullptr);

/* IČ is stored as an integer, format it to 8 digits (with leading zeros) */
QString formatIC(const QVariant &ic);

}

#endif // DATABASE_H
