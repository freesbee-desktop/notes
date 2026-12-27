#include "notes_controller.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QStandardPaths>
#include <QTranslator>

#include <freesbee/application.h>

namespace {

void installTranslations(QCoreApplication &app)
{
    auto *translator = new QTranslator(&app);
    const QLocale locale = QLocale::system();

    QStringList dirs;
#ifdef NOTES_BUILD_TRANSLATIONS
    dirs.append(QStringLiteral(NOTES_BUILD_TRANSLATIONS));
#endif
#ifdef NOTES_INSTALL_TRANSLATIONS
    dirs.append(QStringLiteral(NOTES_INSTALL_TRANSLATIONS));
#endif
    dirs.append(QStandardPaths::locateAll(
        QStandardPaths::GenericDataLocation,
        QStringLiteral("freesbee-notes/translations"),
        QStandardPaths::LocateDirectory));

    for (const QString &dir : dirs) {
        if (translator->load(locale, QStringLiteral("freesbee-notes"), QStringLiteral("_"), dir)) {
            app.installTranslator(translator);
            return;
        }
    }
    delete translator;
}

} // namespace

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("freesbee-notes"));
    app.setApplicationDisplayName(QCoreApplication::translate("main", "Notes"));
    app.setApplicationVersion(QStringLiteral(NOTES_VERSION));
    app.setOrganizationName(QStringLiteral("Freesbee"));
    app.setOrganizationDomain(QStringLiteral("freesbee.dev"));
    app.setDesktopFileName(QStringLiteral("freesbee-notes"));
    app.setWindowIcon(QIcon(QStringLiteral(":/qt/qml/Freesbee/Notes/assets/icons/freesbee-notes.svg")));

    installTranslations(app);

    QCommandLineParser parser;
    parser.setApplicationDescription(QCoreApplication::translate(
        "main", "Quick local Markdown notes for the Freesbee desktop."));
    parser.addHelpOption();
    parser.addVersionOption();

    const QCommandLineOption newOpt(
        {QStringLiteral("n"), QStringLiteral("new")},
        QCoreApplication::translate("main", "Create a new note immediately on startup."));
    const QCommandLineOption demoOpt(
        QStringLiteral("demo"),
        QCoreApplication::translate("main", "Run with sample offline notes without touching disk."));
    const QCommandLineOption darkOpt(
        QStringLiteral("dark"),
        QCoreApplication::translate("main", "Start in dark mode."));
    const QCommandLineOption previewOpt(
        QStringLiteral("preview"),
        QCoreApplication::translate("main", "Open in formatted Markdown preview mode."));

    parser.addOption(newOpt);
    parser.addOption(demoOpt);
    parser.addOption(darkOpt);
    parser.addOption(previewOpt);
    parser.addPositionalArgument(
        QStringLiteral("title"),
        QCoreApplication::translate("main", "Optional title when used with --new."));
    parser.process(app);

    const bool demoMode = parser.isSet(demoOpt);

    // One window per user: a later launch hands its arguments (--new, a
    // title) to the running one and exits. The demo never touches the
    // user's notes, so it runs on its own.
    if (!demoMode && Freesbee::openedElsewhere(QCoreApplication::arguments().mid(1)))
        return 0;
    const bool startDark = parser.isSet(darkOpt);
    const bool startPreview = parser.isSet(previewOpt);
    const bool createNew = parser.isSet(newOpt);
    const QString initialTitle = (createNew && !parser.positionalArguments().isEmpty())
        ? parser.positionalArguments().join(QLatin1Char(' '))
        : QString();

    NotesController controller(demoMode, startDark, startPreview, createNew, initialTitle);

    QQmlApplicationEngine engine;
    Freesbee::prepareEngine(engine);
    engine.setInitialProperties({{QStringLiteral("controller"), QVariant::fromValue(&controller)}});
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     []() { QCoreApplication::exit(1); }, Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("Freesbee.Notes"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();
}
