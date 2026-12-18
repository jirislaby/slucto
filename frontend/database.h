#ifndef DATABASE_H
#define DATABASE_H

#include <QString>

namespace Database {

/* ~/.config/slucto/slucto.db */
QString defaultPath();

/* opens an existing database @path and enables foreign keys */
bool open(const QString &path, QString *error = nullptr);

/* creates a new empty database at @path (which must not exist) and opens it */
bool create(const QString &path, QString *error = nullptr);

}

#endif // DATABASE_H
