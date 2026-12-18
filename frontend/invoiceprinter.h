#ifndef INVOICEPRINTER_H
#define INVOICEPRINTER_H

#include <QString>

class QPrinter;
class QWidget;

/*
 * Renders an invoice using Qt only (QTextDocument + QPrinter).
 *
 * The layout comes from an HTML template. The built-in one (resource
 * :/faktura.html) can be overridden by faktura.html in the config directory
 * (~/.config/slucto/faktura.html).
 */
namespace InvoicePrinter {

/* renders invoice @id to @printer (which may also be a PDF printer) */
[[nodiscard]] bool render(int id, QPrinter *printer, QString *error = nullptr);

/* shows a print preview dialog with a possibility to print */
void preview(int id, QWidget *parent);

/* asks for a file name, saves the invoice as PDF, and opens it */
void savePdf(int id, QWidget *parent);

}

#endif // INVOICEPRINTER_H
