#include <QCoreApplication>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QTextStream>
#include <QVariant>

#include <algorithm>
#include <cstdio>
#include <unistd.h>

#include "invoicelist.h"

namespace {

constexpr int nameWidth = 75;

bool listItems(QTextStream &out, long long invoice, double &total)
{
    QSqlQuery query;
    query.prepare("SELECT item.name, invoice_item.note, invoice_item.count, "
                  "invoice_item.price "
                  "FROM invoice_item JOIN item ON item.id = invoice_item.id_item "
                  "WHERE invoice_item.id_invoice = :id "
                  "ORDER BY invoice_item.rowid");
    query.bindValue(":id", invoice);
    if (!query.exec()) {
        QTextStream(stderr) << QCoreApplication::translate("InvoiceList", "cannot list items: %1")
                                .arg(query.lastError().text()) << "\n";
        return false;
    }

    total = 0;
    while (query.next()) {
        QString name = query.value(0).toString();
        const QString note = query.value(1).toString();
        if (!note.isEmpty())
            name += ", " + note;
        const int count = query.value(2).toInt();
        const double price = query.value(3).toDouble();
        const double sum = count * price;
        /* pad by characters, not by UTF-16 units */
        const int pad = std::max(0, nameWidth - int(name.toUcs4().size()));

        out << "    " << name << QString(pad, ' ')
            << QString::asprintf(" %4d * %6.2f = %6.2f\n", count, price, sum);
        total += sum;
    }

    return true;
}

} // namespace

int listInvoices(long long id)
{
    QTextStream out(stdout);
    const bool color = isatty(fileno(stdout));
    const bool one = id >= 0;

    QSqlQuery query;
    query.prepare(QString("SELECT invoice.id, "
                  "strftime('%d. %m. %Y', invoice.issuance, 'unixepoch', 'localtime'), "
                  "strftime('%d. %m. %Y', invoice.due, 'unixepoch', 'localtime'), "
                  "receiver.name "
                  "FROM invoice JOIN receiver ON invoice.receiver = receiver.ic "
                  "%1 ORDER BY invoice.id").arg(one ? "WHERE invoice.id = :id" : ""));
    if (one)
        query.bindValue(":id", id);
    if (!query.exec()) {
        QTextStream(stderr) << QCoreApplication::translate("InvoiceList", "cannot list invoices: %1")
                                .arg(query.lastError().text()) << "\n";
        return EXIT_FAILURE;
    }

    bool found = false;
    while (query.next()) {
        found = true;
        const long long invId = query.value(0).toLongLong();
        if (color)
            out << "\033[32m";
        out << "ID(" << invId << ") V(" << query.value(1).toString()
            << ") S(" << query.value(2).toString()
            << ") RCV(" << query.value(3).toString() << ")";
        if (color)
            out << "\033[0m";
        out << "\n";

        double total;
        if (!listItems(out, invId, total))
            return EXIT_FAILURE;
        if (one)
            out << "    " << QCoreApplication::translate("InvoiceList", "Total: %1").arg(total, 0, 'f', 2) << "\n";
    }

    if (one && !found) {
        QTextStream(stderr) << QCoreApplication::translate("InvoiceList", "invoice %1 not found").arg(id) << "\n";
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
