#include <QAbstractTextDocumentLayout>
#include <QCoreApplication>
#include <QDebug>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QImage>
#include <QLocale>
#include <QMessageBox>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPrintPreviewDialog>
#include <QPrinter>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QTextBlock>
#include <QTextDocument>
#include <QUrl>
#include <QVariant>

#include <optional>

#include "database.h"
#include "invoiceprinter.h"

namespace {

/* everything after this marker in the template is put to the page bottom */
constexpr QLatin1StringView footerMarker("<!--PATICKA-->");

/* the documents are laid out at this resolution and scaled to the printer */
constexpr qreal docDpi = 96;

struct Invoice {
    int id = 0;
    QString var;
    QString issuance;
    QString due;
    QString rcvName;
    QString rcvStreet;
    QString rcvCity;
    QString rcvZip;
    QString rcvIC;
    QString itemRows;
    double total = 0;
};

QString money(double value)
{
    return QLocale(QLocale::Czech).toString(value, 'f', 2);
}

/* old data contain TeX dashes, convert them */
QString cleanText(const QString &str)
{
    QString res(str);
    res.replace("---", QChar(0x2014));
    res.replace("--", QChar(0x2013));
    return res.toHtmlEscaped();
}

std::optional<Invoice> loadInvoice(int id, QString &error)
{
    Invoice inv;
    QSqlQuery query;
    query.prepare("SELECT invoice.id, "
                  "strftime('%d. %m. %Y', invoice.issuance, 'unixepoch', 'localtime'), "
                  "strftime('%d. %m. %Y', invoice.due, 'unixepoch', 'localtime'), "
                  "receiver.name, receiver.street, receiver.city, receiver.zip, "
                  "receiver.ic "
                  "FROM invoice JOIN receiver ON invoice.receiver = receiver.ic "
                  "WHERE invoice.id = :id");
    query.bindValue(":id", id);
    if (!query.exec()) {
        error = query.lastError().text();
        return std::nullopt;
    }
    if (!query.next()) {
        error = QCoreApplication::translate("InvoicePrinter", "Invoice %1 does not exist.").arg(id);
        return std::nullopt;
    }

    inv.id = query.value(0).toInt();
    inv.var = QString("%1").arg(inv.id, 10, 10, QChar('0'));
    inv.issuance = query.value(1).toString();
    inv.due = query.value(2).toString();
    inv.rcvName = query.value(3).toString();
    inv.rcvStreet = query.value(4).toString();
    inv.rcvCity = query.value(5).toString();
    inv.rcvZip = query.value(6).toString();
    inv.rcvIC = Database::formatIC(query.value(7));

    query.prepare("SELECT item.name, invoice_item.note, invoice_item.count, "
                  "invoice_item.price "
                  "FROM invoice_item JOIN item ON item.id = invoice_item.id_item "
                  "WHERE invoice_item.id_invoice = :id "
                  "ORDER BY invoice_item.rowid");
    query.bindValue(":id", id);
    if (!query.exec()) {
        error = query.lastError().text();
        return std::nullopt;
    }

    for (int row = 0; query.next(); row++) {
        QString name = query.value(0).toString();
        const QString note = query.value(1).toString();
        if (!note.isEmpty())
            name += ", " + note;
        const int count = query.value(2).toInt();
        const double price = query.value(3).toDouble();
        const double sum = count * price;
        const char *cls = row % 2 ? "odd" : "even";

        inv.itemRows += QString("<tr>"
                "<td class=\"%1\">%2</td>"
                "<td class=\"%1 num\">%3</td>"
                "<td class=\"%1 num\">%4</td>"
                "<td class=\"%1 num\">%5</td>"
                "</tr>\n")
                .arg(cls, cleanText(name), QString::number(count),
                     money(price), money(sum));
        inv.total += sum;
    }

    return inv;
}

QString loadTemplate()
{
    const QDir confDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation));
    QFile file(confDir.filePath("faktura.html"));
    if (!file.exists())
        file.setFileName(":/faktura.html");

    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "cannot open template" << file.fileName();
        return QString();
    }

    return QString::fromUtf8(file.readAll());
}

QString fillTemplate(QString html, const Invoice &inv)
{
    html.replace("@FAKTURA@", QString::number(inv.id));
    html.replace("@VARIABILNI@", inv.var);
    html.replace("@VYSTAVENI@", inv.issuance);
    html.replace("@SPLATNOST@", inv.due);
    html.replace("@PRIJEMCENAZEV@", cleanText(inv.rcvName));
    html.replace("@PRIJEMCEADR1@", cleanText(inv.rcvStreet));
    html.replace("@PRIJEMCEADR2@", cleanText(inv.rcvCity));
    html.replace("@PRIJEMCEADR3@", cleanText(inv.rcvZip));
    html.replace("@PRIJEMCEIC@", cleanText(inv.rcvIC));
    html.replace("@POLOZKY@", inv.itemRows);
    html.replace("@CELKEM@", money(inv.total));

    return html;
}

void setupDocument(QTextDocument &doc, QPaintDevice *dev, const QString &html)
{
    QFont font;
    font.setPointSizeF(10);
    doc.setDefaultFont(font);
    doc.setDocumentMargin(0);
    /* lay out at a fixed resolution, independent of the screen */
    doc.documentLayout()->setPaintDevice(dev);
    doc.setHtml(html);
}

void drawDocument(QPainter &painter, QTextDocument &doc, const QRectF &clip)
{
    QAbstractTextDocumentLayout::PaintContext ctx;
    /* do not use the (possibly dark) application palette */
    ctx.palette.setColor(QPalette::Text, Qt::black);
    ctx.clip = clip;
    painter.save();
    painter.setClipRect(clip);
    doc.documentLayout()->draw(&painter, ctx);
    painter.restore();
}

bool renderInvoice(const Invoice &inv, QPrinter *printer, QString &error)
{
    const QString tmpl = loadTemplate();
    if (tmpl.isEmpty()) {
        error = QCoreApplication::translate("InvoicePrinter", "Cannot load the invoice template.");
        return false;
    }

    QString bodyHtml = fillTemplate(tmpl, inv);
    QString footerHtml;
    if (const qsizetype footerIdx = bodyHtml.indexOf(footerMarker); footerIdx >= 0) {
        footerHtml = bodyHtml.mid(footerIdx + footerMarker.length());
        bodyHtml.truncate(footerIdx);
    }

    QImage dev(1, 1, QImage::Format_RGB32);
    dev.setDotsPerMeterX(qRound(docDpi / 0.0254));
    dev.setDotsPerMeterY(qRound(docDpi / 0.0254));

    const qreal scale = printer->resolution() / docDpi;
    const QRectF paintRect = printer->pageLayout().paintRectPixels(printer->resolution());
    const QSizeF page(paintRect.width() / scale, paintRect.height() / scale);

    QTextDocument body;
    setupDocument(body, &dev, bodyHtml);
    body.setPageSize(page);

    QTextDocument footer;
    setupDocument(footer, &dev, footerHtml);
    footer.setTextWidth(page.width());
    const qreal footerHeight = footerHtml.isEmpty() ? 0 : footer.size().height();

    const int pages = body.pageCount();
    const qreal lastBottom = body.documentLayout()->blockBoundingRect(body.lastBlock()).bottom();
    const qreal usedOnLast = lastBottom - (pages - 1) * page.height();

    QPainter painter;
    if (!painter.begin(printer)) {
        error = QCoreApplication::translate("InvoicePrinter", "Cannot start printing.");
        return false;
    }
    painter.scale(scale, scale);

    for (int i = 0; i < pages; i++) {
        if (i > 0)
            printer->newPage();
        painter.save();
        painter.translate(0, -i * page.height());
        drawDocument(painter, body,
                     QRectF(QPointF(0, i * page.height()), page));
        painter.restore();
    }

    if (footerHeight > 0) {
        if (usedOnLast + footerHeight > page.height())
            printer->newPage();
        painter.translate(0, page.height() - footerHeight);
        drawDocument(painter, footer,
                     QRectF(QPointF(0, 0), QSizeF(page.width(), footerHeight)));
    }

    painter.end();

    return true;
}

void setupPrinter(QPrinter &printer, int id)
{
    printer.setPageSize(QPageSize(QPageSize::A4));
    printer.setPageOrientation(QPageLayout::Portrait);
    printer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
    printer.setDocName(QString("faktura_%1").arg(id));
}

} // namespace

bool InvoicePrinter::render(int id, QPrinter *printer, QString *error)
{
    QString err;
    const std::optional<Invoice> inv = loadInvoice(id, err);

    const bool ok = inv && renderInvoice(*inv, printer, err);
    if (!ok && error)
        *error = err;

    return ok;
}

void InvoicePrinter::preview(int id, QWidget *parent)
{
    QString error;
    const std::optional<Invoice> inv = loadInvoice(id, error);
    if (!inv) {
        QMessageBox::critical(parent, QCoreApplication::translate("InvoicePrinter", "Error"), error);
        return;
    }

    QPrinter printer(QPrinter::HighResolution);
    setupPrinter(printer, id);

    QPrintPreviewDialog dialog(&printer, parent);
    dialog.setWindowTitle(QCoreApplication::translate("InvoicePrinter", "Invoice %1").arg(id));
    QObject::connect(&dialog, &QPrintPreviewDialog::paintRequested,
                     [&inv](QPrinter *p) {
        QString err;
        if (!renderInvoice(*inv, p, err))
            qWarning() << "cannot render invoice" << inv->id << err;
    });
    dialog.exec();
}

void InvoicePrinter::savePdf(int id, QWidget *parent)
{
    QString error;
    const std::optional<Invoice> inv = loadInvoice(id, error);
    if (!inv) {
        QMessageBox::critical(parent, QCoreApplication::translate("InvoicePrinter", "Error"), error);
        return;
    }

    const QDir docDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    const QString fileName = QFileDialog::getSaveFileName(parent,
            QCoreApplication::translate("InvoicePrinter", "Save Invoice as PDF"),
            docDir.filePath(QString("faktura_%1.pdf").arg(id)),
            QCoreApplication::translate("InvoicePrinter", "PDF files (*.pdf)"));
    if (fileName.isEmpty())
        return;

    QPrinter printer(QPrinter::HighResolution);
    setupPrinter(printer, id);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(fileName);

    if (!renderInvoice(*inv, &printer, error)) {
        QMessageBox::critical(parent, QCoreApplication::translate("InvoicePrinter", "Error"), error);
        return;
    }

    /* asynchronous, does not block the application */
    QDesktopServices::openUrl(QUrl::fromLocalFile(fileName));
}
