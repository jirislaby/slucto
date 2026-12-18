#include <QApplication>
#include <QDebug>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLocale>
#include <QScreen>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStyle>

#include "invoiceprinter.h"
#include "mainwindow.h"
#include "newinvoice.h"
#include "ui_mainwindow.h"

namespace {
const int totalColumn = 4;
}

QVariant InvoiceListModel::data(const QModelIndex &index, int role) const
{
    if (index.column() == totalColumn) {
        if (role == Qt::TextAlignmentRole)
            return int(Qt::AlignRight | Qt::AlignVCenter);
        if (role == Qt::DisplayRole)
            return QLocale(QLocale::Czech).toString(
                        QSqlQueryModel::data(index, role).toDouble(), 'f', 2);
    }

    return QSqlQueryModel::data(index, role);
}

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setGeometry(QStyle::alignedRect(Qt::LeftToRight, Qt::AlignCenter,
	    size(), qApp->primaryScreen()->availableGeometry()));

    ui->invView->setModel(&model);
    refresh();

    connect(ui->newButton, &QPushButton::clicked, this, &MainWindow::newInvoice);
    connect(ui->prnButton, &QPushButton::clicked, this, &MainWindow::printInvoice);
    connect(ui->pdfButton, &QPushButton::clicked, this, &MainWindow::savePdf);
    connect(ui->exitButton, &QPushButton::clicked, this, &MainWindow::close);
    connect(ui->invView, &QTableView::doubleClicked, this, &MainWindow::printInvoice);
    connect(ui->invView->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &MainWindow::selectionChanged);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::refresh(int selectId)
{
    QSqlQuery query("SELECT invoice.id, receiver.name, "
                    "strftime('%d. %m. %Y', invoice.issuance, 'unixepoch', 'localtime'), "
                    "strftime('%d. %m. %Y', invoice.due, 'unixepoch', 'localtime'), "
                    "(SELECT total(count * price) FROM invoice_item "
                        "WHERE id_invoice = invoice.id) "
                    "FROM invoice LEFT JOIN receiver ON invoice.receiver = receiver.ic "
                    "ORDER BY invoice.id DESC");
    if (query.lastError().isValid())
        qWarning() << "cannot list invoices" << query.lastError();
#if QT_VERSION >= QT_VERSION_CHECK(6, 2, 0)
    model.setQuery(std::move(query));
#else
    model.setQuery(query);
#endif
    model.setHeaderData(0, Qt::Horizontal, "Číslo");
    model.setHeaderData(1, Qt::Horizontal, "Příjemce");
    model.setHeaderData(2, Qt::Horizontal, "Datum vystavení");
    model.setHeaderData(3, Qt::Horizontal, "Datum splatnosti");
    model.setHeaderData(totalColumn, Qt::Horizontal, "Celkem Kč");
    model.setHeaderData(totalColumn, Qt::Horizontal,
                        int(Qt::AlignRight | Qt::AlignVCenter), Qt::TextAlignmentRole);
    ui->invView->resizeColumnsToContents();
    ui->invView->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);

    if (selectId >= 0) {
        while (model.canFetchMore())
            model.fetchMore();
        for (int row = 0; row < model.rowCount(); row++) {
            if (model.record(row).value(0).toInt() == selectId) {
                ui->invView->selectRow(row);
                ui->invView->scrollTo(model.index(row, 0));
                break;
            }
        }
    }

    selectionChanged();
}

void MainWindow::selectionChanged()
{
    const bool sel = ui->invView->selectionModel()->hasSelection();
    ui->prnButton->setEnabled(sel);
    ui->pdfButton->setEnabled(sel);
}

QList<int> MainWindow::selectedIds() const
{
    QList<int> ids;
    const QModelIndexList rows = ui->invView->selectionModel()->selectedRows();
    for (const QModelIndex &i : rows)
        ids << model.record(i.row()).value(0).toInt();

    return ids;
}

void MainWindow::newInvoice()
{
    NewInvoice *ni = new NewInvoice(this);
    ni->setAttribute(Qt::WA_DeleteOnClose);
    ni->setWindowModality(Qt::ApplicationModal);
    connect(ni, &NewInvoice::invoiceCreated, this, &MainWindow::refresh);
    ni->show();
}

void MainWindow::printInvoice()
{
    const QList<int> ids = selectedIds();
    for (int id : ids)
        InvoicePrinter::preview(id, this);
}

void MainWindow::savePdf()
{
    const QList<int> ids = selectedIds();
    for (int id : ids)
        InvoicePrinter::savePdf(id, this);
}
