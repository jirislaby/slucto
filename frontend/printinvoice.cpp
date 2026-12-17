#include <QApplication>
#include <QDebug>
#include <QMessageBox>
#include <QScreen>

#include "invoiceprinter.h"
#include "printinvoice.h"
#include "ui_printinvoice.h"

PrintInvoice::PrintInvoice(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::PrintInvoice)
{
    ui->setupUi(this);
    setGeometry(QStyle::alignedRect(Qt::LeftToRight, Qt::AlignCenter,
	    size(), qApp->primaryScreen()->availableGeometry()));

    model.setQuery("SELECT invoice.id, receiver.name, "
                   "strftime('%d. %m. %Y', invoice.issuance, 'unixepoch', 'localtime') issuance, "
                   "strftime('%d. %m. %Y', invoice.due, 'unixepoch', 'localtime') due "
                   "FROM invoice, receiver ON invoice.receiver = receiver.ic "
                   "ORDER BY invoice.id");
    model.setHeaderData(0, Qt::Horizontal, "Číslo");
    model.setHeaderData(1, Qt::Horizontal, "Příjemce");
    model.setHeaderData(2, Qt::Horizontal, "Datum vystavení");
    model.setHeaderData(3, Qt::Horizontal, "Datum splatnosti");
    ui->invView->setModel(&model);
    ui->invView->resizeColumnsToContents();

    connect(ui->pdfButton, &QPushButton::clicked, this, &PrintInvoice::savePdf);
}

PrintInvoice::~PrintInvoice()
{
    delete ui;
}

QList<int> PrintInvoice::selectedIds()
{
    QList<int> ids;
    const QItemSelectionModel *sm = ui->invView->selectionModel();
    if (!sm->hasSelection()) {
        QMessageBox::critical(this, "Chyba", "Není zvolena žádná faktura k tisku!");
        return ids;
    }
    const QModelIndexList rows = sm->selectedRows();
    for (const QModelIndex &i : rows)
        ids << model.record(i.row()).value("id").toInt();

    return ids;
}

void PrintInvoice::printInvoice()
{
    const QList<int> ids = selectedIds();
    for (int id : ids)
        InvoicePrinter::preview(id, this);
}

void PrintInvoice::savePdf()
{
    const QList<int> ids = selectedIds();
    for (int id : ids)
        InvoicePrinter::savePdf(id, this);
}
