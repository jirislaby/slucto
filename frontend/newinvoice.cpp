#include <QApplication>
#include <QDebug>
#include <QScreen>
#include <QStyledItemDelegate>

#include "database.h"
#include "newinvoice.h"
#include "invoiceprinter.h"
#include "ui_newinvoice.h"

namespace {

/* shows IČ with leading zeros */
class ICDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QString displayText(const QVariant &value, const QLocale &) const override
    {
        return Database::formatIC(value);
    }
};

}

NewInvoice::NewInvoice(QWidget *parent) :
    QMainWindow(parent),
    ui(std::make_unique<Ui::NewInvoice>())
{
    ui->setupUi(this);
    setGeometry(QStyle::alignedRect(Qt::LeftToRight, Qt::AlignCenter,
	    size(), qApp->primaryScreen()->availableGeometry()));

    connect(ui->pdfInvButton, &QPushButton::clicked, this, &NewInvoice::savePdf);

    buttonsEnable();
    setupModels();
}

void NewInvoice::setupModels()
{
    rcvModel.setTable("receiver");
    rcvModel.setSort(rcvModel.fieldIndex("name"), Qt::AscendingOrder);
    rcvModel.select();
    rcvModel.setHeaderData(0, Qt::Horizontal, tr("Company ID"));
    rcvModel.setHeaderData(1, Qt::Horizontal, tr("Name"));
    rcvModel.setHeaderData(2, Qt::Horizontal, tr("Street"));
    rcvModel.setHeaderData(3, Qt::Horizontal, tr("City"));
    rcvModel.setHeaderData(4, Qt::Horizontal, tr("ZIP"));
    ui->rcvView->setModel(&rcvModel);
    ui->rcvView->setItemDelegateForColumn(rcvModel.fieldIndex("ic"),
                                          new ICDelegate(ui->rcvView));
    ui->rcvView->resizeColumnsToContents();

    itmModel.setTable("item");
    itmModel.setSort(1, Qt::AscendingOrder);
    itmModel.select();
    itmModel.setHeaderData(1, Qt::Horizontal, tr("Name"));
    itmModel.setHeaderData(2, Qt::Horizontal, tr("Price"));
    const int first = 3;
    itmModel.setFirst(first);
    itmModel.insertColumn(first);
    itmModel.setHeaderData(first, Qt::Horizontal, tr("Count"));
    itmModel.insertColumn(first + 1);
    itmModel.setHeaderData(first + 1, Qt::Horizontal, tr("Note"));
    ui->itmView->setModel(&itmModel);
    ui->itmView->setColumnHidden(0, true);
    for (int c = 0; c <= first; c++)
        ui->itmView->resizeColumnToContents(c);
    ui->itmView->setColumnWidth(first, ui->itmView->columnWidth(first) + 20);

    relModel.setEditStrategy(QSqlRelationalTableModel::OnManualSubmit);
    relModel.setTable("invoice_item");
    relModel.setRelation(relModel.fieldIndex("id_item"),
                         QSqlRelation("item", "id", "name"));
    relModel.setFilter(QString("id_invoice = %1").arg(-1));
    relModel.select();
    relModel.setHeaderData(0, Qt::Horizontal, tr("ID"));
    relModel.setHeaderData(1, Qt::Horizontal, tr("Name"));
    relModel.setHeaderData(2, Qt::Horizontal, tr("Count"));
    relModel.setHeaderData(3, Qt::Horizontal, tr("Price"));
    relModel.setHeaderData(4, Qt::Horizontal, tr("Note"));
    ui->sumItemView->setModel(&relModel);
}

/* here, as Ui::NewInvoice is incomplete in the header */
NewInvoice::~NewInvoice() = default;

void NewInvoice::buttonsEnable()
{
    int idx = ui->tabWidget->currentIndex();

    ui->backButton->setDisabled(idx == 0);
    ui->fwdButton->setDisabled(idx == ui->tabWidget->count() - 1);
}

void NewInvoice::currentChanged()
{
    buttonsEnable();
    ui->printInvButton->setEnabled(false);
    ui->pdfInvButton->setEnabled(false);

    if (ui->tabWidget->currentWidget() == ui->tab_sum) {
        QDate curr = QDate::currentDate();
        ui->issEdit->setDate(curr);
        ui->dueEdit->setDate(curr.addDays(14));

        const QItemSelectionModel *selModel = ui->rcvView->selectionModel();
        if (!selModel || !selModel->selectedRows().count())
            return;
        int row = selModel->selectedRows()[0].row();
        const QSqlRecord rec = rcvModel.record(row);
        ui->ICEdit->setText(Database::formatIC(rec.value("ic")));
        ui->nameEdit->setText(rec.value("name").toString());
        ui->cityEdit->setText(rec.value("city").toString());

        QSqlQuery query;
        query.prepare("SELECT id + 1 FROM invoice WHERE id BETWEEN :min "
                        "AND :max ORDER BY id DESC LIMIT 1");
        int id = curr.year() * 100000 + curr.month() * 1000 + 1;
        query.bindValue(":min", id);
        query.bindValue(":max", id + 998);
        query.exec();
        while (query.next()) {
            id = query.value(0).toInt();
        }
        ui->invNOBox->setValue(id);

        relModel.setFilter(QString("id_invoice = %1").arg(id));

        QSqlQuery priceQuery;
        priceQuery.prepare("SELECT price FROM item WHERE id = :id");
        const QMap<int, int> &cnts = itmModel.getCounts();
        for (auto it = cnts.cbegin(); it != cnts.cend(); ++it)  {
            const int itemId = it.key();
            if (!it.value())
                continue;

            priceQuery.bindValue(":id", itemId);
            if (!priceQuery.exec() || !priceQuery.next()) {
                qWarning() << "cannot find item" << itemId << priceQuery.lastError();
                continue;
            }

            QSqlRecord rec = relModel.record();
            rec.setValue("id_invoice", id);
            rec.setValue("id_item", itemId);
            rec.setValue("name", itemId);
            rec.setValue("count", it.value());
            rec.setValue("price", priceQuery.value(0).toDouble());
            rec.setValue("note", itmModel.getComment(itemId));
            if (!relModel.insertRecord(-1, rec)) {
                qWarning() << relModel.lastError();
                break;
            }
        }
        ui->sumItemView->resizeColumnsToContents();
        ui->sumItemView->setColumnWidth(2, ui->sumItemView->columnWidth(2) + 20);
        ui->createInvButton->setEnabled(true);
    } else {
        relModel.revertAll();
        ui->createInvButton->setEnabled(false);
//      relModel.setFilter(QString());
    }
}

void NewInvoice::prev()
{
    int idx = ui->tabWidget->currentIndex();
    ui->tabWidget->setCurrentIndex(idx - 1);
    buttonsEnable();
}

void NewInvoice::next()
{
    int idx = ui->tabWidget->currentIndex();
    ui->tabWidget->setCurrentIndex(idx + 1);
    buttonsEnable();
}

void NewInvoice::newRcv()
{
    if (!rcvModel.insertRow(rcvModel.rowCount()))
        qWarning() << "cannot create row" << rcvModel.lastError();
}

void NewInvoice::newItm()
{
    if (!itmModel.insertRow(itmModel.rowCount()))
        qWarning() << "cannot create row" << itmModel.lastError();
}

static void setFilter(QSqlTableModel &model, const QString &str)
{
    if (str.length()) {
        /* escape quotes to avoid SQL injection */
        QString escaped(str);
        escaped.replace('\'', "''");
        model.setFilter(QString("name LIKE '%%1%'").arg(escaped));
    } else
        model.setFilter(QString());
}

void NewInvoice::filterRcv(QString str)
{
    if (ui->tabWidget->currentWidget() == ui->tab_rcv)
        setFilter(rcvModel, str);
    else
        setFilter(itmModel, str);
}

void NewInvoice::createInv()
{
    QSqlDatabase db = QSqlDatabase::database();
    QSqlTableModel invoice;
    invoice.setTable("invoice");
    QSqlRecord rec = invoice.record();
    rec.setValue("id", ui->invNOBox->value());
    rec.setValue("receiver", ui->ICEdit->text().toInt());
    rec.setValue("issuance", ui->issEdit->dateTime().toSecsSinceEpoch());
    rec.setValue("due", ui->dueEdit->dateTime().toSecsSinceEpoch());
    qDebug() << rec;

    /* the invoice has to exist before its items (foreign key) */
    db.transaction();
    if (!invoice.insertRecord(-1, rec)) {
        qWarning() << "cannot insert invoice" << invoice.lastError();
        db.rollback();
        return;
    }
    if (!relModel.submitAll()) {
        qWarning() << "cannot insert invoice items" << relModel.lastError();
        db.rollback();
        return;
    }
    if (!db.commit()) {
        qWarning() << "cannot commit invoice" << db.lastError();
        db.rollback();
        return;
    }

    ui->createInvButton->setEnabled(false);
    ui->printInvButton->setEnabled(true);
    ui->pdfInvButton->setEnabled(true);

    emit invoiceCreated(ui->invNOBox->value());
}

void NewInvoice::printInv()
{
    InvoicePrinter::preview(ui->invNOBox->value(), this);
}

void NewInvoice::savePdf()
{
    InvoicePrinter::savePdf(ui->invNOBox->value(), this);
}
