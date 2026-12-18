#include <QApplication>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDebug>
#include <QTextStream>

#include <cstring>
#include <memory>

#include "database.h"
#include "invoicelist.h"
#include "picker.h"

/* the command line modes do not need (and must not require) a display */
static bool isCliMode(int argc, char *argv[])
{
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-l") || !strcmp(argv[i], "--list") ||
                !strcmp(argv[i], "--create-db") ||
                !strcmp(argv[i], "-h") || !strcmp(argv[i], "--help") ||
                !strcmp(argv[i], "-v") || !strcmp(argv[i], "--version"))
            return true;
    }
    return false;
}

int main(int argc, char *argv[])
{
    std::unique_ptr<QCoreApplication> app;
    if (isCliMode(argc, argv))
        app.reset(new QCoreApplication(argc, argv));
    else
        app.reset(new QApplication(argc, argv));
    QCoreApplication::setApplicationName("slucto");
    QCoreApplication::setApplicationVersion("1.0.0");

    QCommandLineParser parser;
    parser.setApplicationDescription("Simple invoicing program.");
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption dbOpt("database", "Use database <file>.", "file",
                             Database::defaultPath());
    QCommandLineOption listOpt(QStringList() << "l" << "list",
                               "List invoices (only <id> if given) and exit.");
    QCommandLineOption createOpt("create-db",
                                 "Create a new empty database and exit.");
    parser.addOption(dbOpt);
    parser.addOption(listOpt);
    parser.addOption(createOpt);
    parser.addPositionalArgument("id", "Invoice to list (with --list).", "[id]");
    parser.process(*app);

    const QString dbFile = parser.value(dbOpt);
    QTextStream err(stderr);
    QString error;

    if (parser.isSet(createOpt)) {
        if (!Database::create(dbFile, &error)) {
            err << "cannot create database: " << error << "\n";
            return EXIT_FAILURE;
        }
        err << "created database " << dbFile << "\n";
        return EXIT_SUCCESS;
    }

    if (!Database::open(dbFile, &error)) {
        err << "cannot open database: " << error << "\n";
        if (dbFile == Database::defaultPath())
            err << "create one using --create-db\n";
        return EXIT_FAILURE;
    }

    if (parser.isSet(listOpt)) {
        const QStringList args = parser.positionalArguments();
        long long id = -1;
        if (!args.isEmpty()) {
            bool ok;
            id = args.first().toLongLong(&ok);
            if (!ok || id < 0) {
                err << "invalid invoice number: " << args.first() << "\n";
                return EXIT_FAILURE;
            }
        }
        return listInvoices(id);
    }

    qDebug() << "using database at" << dbFile;

    Picker p;
    p.show();

    return app->exec();
}
