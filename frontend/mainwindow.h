#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QList>
#include <QMainWindow>
#include <QSqlQueryModel>

#include <memory>

namespace Ui {
class MainWindow;
}

class InvoiceListModel : public QSqlQueryModel
{
public:
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const;
};

/* the list of invoices */
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

public slots:
    /* reloads the invoices and selects @selectId (if not negative) */
    void refresh(int selectId = -1);

private slots:
    void newInvoice();
    void printInvoice();
    void savePdf();
    void selectionChanged();

private:
    std::unique_ptr<Ui::MainWindow> ui;
    InvoiceListModel model;

    QList<int> selectedIds() const;
};

#endif // MAINWINDOW_H
