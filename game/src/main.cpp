#include "ui/main_window.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QTimer>
#include <QMessageBox>
#include <exception>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setOrganizationName("CppCourse");
    app.setApplicationName("BandidoDesktop");
    app.setFont(QFont("Microsoft YaHei", 10));
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({"screenshot", "Capture a playable game window and exit.", "path"});
    parser.addOption({"menu-screenshot", "Capture the menu and exit.", "path"});
    parser.process(app);
    try {
        const bool capture = parser.isSet("screenshot") || parser.isSet("menu-screenshot");
        bandido::MainWindow window(!capture);
        window.show();
        if (parser.isSet("screenshot"))
            window.beginGame({QStringLiteral("玩家 1")}, 5, 42);
        if (capture) {
            const QString path =
                parser.isSet("screenshot") ? parser.value("screenshot") : parser.value("menu-screenshot");
            QTimer::singleShot(parser.isSet("screenshot") ? 2700 : 700, &window,
                               [&window, &app, path] { app.exit(window.grab().save(path) ? 0 : 1); });
        }
        return app.exec();
    } catch (const std::exception &error) {
        QMessageBox::critical(nullptr, QStringLiteral("程序无法启动"), QString::fromUtf8(error.what()));
        return 1;
    }
}
