#include <QApplication>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDebug>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QTextStream>
#include <QTranslator>

#include <algorithm>
#include <memory>
#include <string_view>

#include "database.h"
#include "invoicelist.h"
#include "mainwindow.h"

/* the command line modes do not need (and must not require) a display */
static bool isCliMode(int argc, char *argv[])
{
    static constexpr std::string_view cliOpts[] {
        "-l", "--list", "--create-db", "-h", "--help", "-v", "--version",
    };

    return std::any_of(argv + 1, argv + argc, [](std::string_view arg) {
        return std::find(std::begin(cliOpts), std::end(cliOpts), arg) != std::end(cliOpts);
    });
}

int main(int argc, char *argv[])
{
    std::unique_ptr<QCoreApplication> app;
    if (isCliMode(argc, argv))
        app = std::make_unique<QCoreApplication>(argc, argv);
    else
        app = std::make_unique<QApplication>(argc, argv);
    QCoreApplication::setApplicationName("slucto");
    QCoreApplication::setApplicationVersion("1.0.0");
    QGuiApplication::setDesktopFileName("slucto");

    /* Qt's own strings (standard dialogs and buttons) */
    QTranslator qtTranslator;
    if (qtTranslator.load(QLocale(), "qtbase", "_",
                          QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        app->installTranslator(&qtTranslator);

    /*
     * Ours: next to the binary when run from the build directory, otherwise
     * the installed ones.
     */
    QTranslator translator;
    if (translator.load(QLocale(), "slucto", "_", QCoreApplication::applicationDirPath()) ||
            translator.load(QLocale(), "slucto", "_", SLUCTO_TRANSLATIONS_DIR))
        app->installTranslator(&translator);

    QCommandLineParser parser;
    parser.setApplicationDescription(QCoreApplication::translate("main", "Simple invoicing program."));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption dbOpt("database", QCoreApplication::translate("main", "Use database <file>."),
                             QCoreApplication::translate("main", "file"),
                             Database::defaultPath());
    QCommandLineOption listOpt({ "l", "list" },
                               QCoreApplication::translate("main", "List invoices (only <id> if given) and exit."));
    QCommandLineOption createOpt("create-db",
                                 QCoreApplication::translate("main", "Create a new empty database and exit."));
    parser.addOption(dbOpt);
    parser.addOption(listOpt);
    parser.addOption(createOpt);
    parser.addPositionalArgument("id", QCoreApplication::translate("main", "Invoice to list (with --list)."),
                                 "[id]");
    parser.process(*app);

    const QString dbFile = parser.value(dbOpt);
    QTextStream err(stderr);
    QString error;

    if (parser.isSet(createOpt)) {
        if (!Database::create(dbFile, &error)) {
            err << QCoreApplication::translate("main", "cannot create database: %1").arg(error) << "\n";
            return EXIT_FAILURE;
        }
        err << QCoreApplication::translate("main", "created database %1").arg(dbFile) << "\n";
        return EXIT_SUCCESS;
    }

    if (parser.isSet(listOpt)) {
        if (!Database::open(dbFile, &error)) {
            err << QCoreApplication::translate("main", "cannot open database: %1").arg(error) << "\n";
            if (!QFileInfo::exists(dbFile))
                err << QCoreApplication::translate("main", "create one using --create-db") << "\n";
            return EXIT_FAILURE;
        }

        const QStringList args = parser.positionalArguments();
        long long id = -1;
        if (!args.isEmpty()) {
            bool ok;
            id = args.first().toLongLong(&ok);
            if (!ok || id < 0) {
                err << QCoreApplication::translate("main", "invalid invoice number: %1").arg(args.first()) << "\n";
                return EXIT_FAILURE;
            }
        }
        return listInvoices(id);
    }

    if (!QFileInfo::exists(dbFile)) {
        QMessageBox box(QMessageBox::Question, "SlUcto",
                        QCoreApplication::translate("main", "Database %1 does not exist.\n\n"
                                "Create a new empty database?").arg(dbFile));
        QPushButton *createButton = box.addButton(QCoreApplication::translate("main", "&Create"),
                                                  QMessageBox::AcceptRole);
        box.addButton(QCoreApplication::translate("main", "&Quit"), QMessageBox::RejectRole);
        box.setDefaultButton(createButton);
        box.exec();
        if (box.clickedButton() != createButton)
            return EXIT_SUCCESS;

        if (!Database::create(dbFile, &error)) {
            QMessageBox::critical(nullptr, "SlUcto",
                                  QCoreApplication::translate("main", "Cannot create database:\n%1").arg(error));
            return EXIT_FAILURE;
        }
    } else if (!Database::open(dbFile, &error)) {
        QMessageBox::critical(nullptr, "SlUcto",
                              QCoreApplication::translate("main", "Cannot open database:\n%1").arg(error));
        return EXIT_FAILURE;
    }

    qDebug() << "using database at" << dbFile;

    MainWindow w;
    w.show();

    return app->exec();
}
