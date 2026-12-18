#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>

#include <string_view>

#include "database.h"

namespace {

constexpr std::string_view schema[] {
    "CREATE TABLE receiver("
        "ic INTEGER PRIMARY KEY, "
        "name TEXT NOT NULL, "
        "street TEXT NOT NULL, "
        "city TEXT NOT NULL, "
        "zip TEXT NOT NULL"
    ") STRICT",

    "CREATE INDEX receiver_name ON receiver(name ASC)",

    "CREATE TABLE invoice("
        "id INTEGER PRIMARY KEY, "
        "receiver INTEGER NOT NULL REFERENCES receiver(ic), "
        "issuance INTEGER NOT NULL, "
        "due INTEGER NOT NULL"
    ") STRICT",

    /* UNIQUE creates an index on name */
    "CREATE TABLE item("
        "id INTEGER PRIMARY KEY, "
        "name TEXT NOT NULL UNIQUE, "
        "price REAL"
    ") STRICT",

    "CREATE TABLE invoice_item("
        "id_invoice INTEGER NOT NULL REFERENCES invoice(id), "
        "id_item INTEGER NOT NULL REFERENCES item(id), "
        "count INTEGER NOT NULL, "
        "price REAL NOT NULL, "
        "note TEXT, "
        "UNIQUE(id_invoice, id_item, note)"
    ") STRICT",

    "CREATE VIEW invoice_view AS "
        "SELECT invoice.id, "
        "strftime('%d. %m. %Y', invoice.issuance, 'unixepoch', 'localtime') AS issuance, "
        "strftime('%d. %m. %Y', invoice.due, 'unixepoch', 'localtime') AS due, "
        "receiver.* FROM invoice "
        "LEFT JOIN receiver ON invoice.receiver = receiver.ic",

    "CREATE VIEW invoice_item_view AS "
        "SELECT invoice.id, "
        "strftime('%d. %m. %Y', invoice.issuance, 'unixepoch', 'localtime') AS issuance, "
        "strftime('%d. %m. %Y', invoice.due, 'unixepoch', 'localtime') AS due, "
        "receiver.ic, receiver.name, item.name, "
        "invoice_item.count, invoice_item.price, "
        "invoice_item.count * invoice_item.price AS total "
        "FROM invoice "
        "LEFT JOIN receiver ON invoice.receiver = receiver.ic "
        "LEFT JOIN invoice_item ON invoice.id = invoice_item.id_invoice "
        "LEFT JOIN item ON invoice_item.id_item = item.id",
};

void setError(QString *error, const QString &str)
{
    if (error)
        *error = str;
}

bool openConnection(const QString &path, QString *error)
{
    QSqlDatabase db = QSqlDatabase::database(QSqlDatabase::defaultConnection, false);
    if (!db.isValid())
        db = QSqlDatabase::addDatabase("QSQLITE");
    db.close();
    db.setDatabaseName(path);
    if (!db.open()) {
        setError(error, db.lastError().text());
        return false;
    }

    QSqlQuery query(db);
    if (!query.exec("PRAGMA foreign_keys = ON") ||
            !query.exec("PRAGMA foreign_keys") || !query.next() ||
            query.value(0).toInt() != 1) {
        setError(error, QCoreApplication::translate("Database", "cannot enable foreign keys: %1")
                 .arg(query.lastError().text()));
        db.close();
        return false;
    }

    return true;
}

} // namespace

QString Database::defaultPath()
{
    const QDir confDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation));
    return confDir.absoluteFilePath("slucto.db");
}

bool Database::open(const QString &path, QString *error)
{
    if (!QFileInfo::exists(path)) {
        setError(error, QCoreApplication::translate("Database", "database file %1 does not exist").arg(path));
        return false;
    }

    return openConnection(path, error);
}

bool Database::create(const QString &path, QString *error)
{
    if (QFileInfo::exists(path)) {
        setError(error, QCoreApplication::translate("Database", "database file %1 already exists").arg(path));
        return false;
    }

    const QFileInfo fi(path);
    if (!QDir().mkpath(fi.absolutePath())) {
        setError(error, QCoreApplication::translate("Database", "cannot create directory %1")
                 .arg(fi.absolutePath()));
        return false;
    }

    if (!openConnection(path, error))
        return false;

    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();
    QSqlQuery query(db);
    for (const std::string_view stmt : schema) {
        if (!query.exec(QString::fromLatin1(stmt.data(), stmt.size()))) {
            setError(error, QString("%1: %2").arg(query.lastQuery(), query.lastError().text()));
            db.rollback();
            db.close();
            QFile::remove(path);
            return false;
        }
    }
    if (!db.commit()) {
        setError(error, db.lastError().text());
        db.close();
        QFile::remove(path);
        return false;
    }

    return true;
}

QString Database::formatIC(const QVariant &ic)
{
    bool ok;
    const qlonglong val = ic.toLongLong(&ok);
    if (!ok || val < 0)
        return ic.toString();

    return QString("%1").arg(val, 8, 10, QChar('0'));
}
