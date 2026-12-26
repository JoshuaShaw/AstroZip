#include "qt_window.hpp"
#include "language.hpp"
#include "../gui/gui_command_line.hpp"
#include <QApplication>
#include <QDir>
#include <QFileOpenEvent>
#include <QMessageBox>
#include <QPushButton>

class AstroZipApplication : public QApplication {
  public:
    using QApplication::QApplication;
    AstroZipWindow *window = nullptr;
    QString openedPath;
    bool event(QEvent *event) override {
        if (event->type() == QEvent::FileOpen) {
            const auto path = static_cast<QFileOpenEvent *>(event)->file();
            if (window) { window->selectPath(path); window->show(); window->raise(); }
            else openedPath = path;
            return true;
        }
        return QApplication::event(event);
    }
};

int main(int argc, char **argv) {
    AstroZipApplication app(argc, argv);
    app.setApplicationName("AstroZip");
    app.setOrganizationName("AstroZip");
    app.setApplicationVersion("1.4.0-dev");
    try {
        UiLanguage::instance();
#ifdef Q_OS_WIN
        const auto cli = QDir(app.applicationDirPath()).filePath("astrozip.exe");
#elif defined(Q_OS_MACOS)
        // Distinct names are required on the default case-insensitive Mac filesystem.
        const auto cli = QDir(app.applicationDirPath()).filePath("astrozip-cli");
#else
        const auto cli = QDir(app.applicationDirPath()).filePath("astrozip");
#endif
        // Packaging verifies both the GUI runtime and the adjacent real CLI after relocation.
        if (app.arguments().size() == 2 && app.arguments()[1] == "--self-test") {
            QProcess probe;
            probe.start(cli, {"--version"});
            if (!probe.waitForFinished(15000) || probe.exitStatus() != QProcess::NormalExit ||
                probe.exitCode() != 0 || !probe.readAllStandardOutput().startsWith("AstroZip ")) return 2;
            AstroZipWindow window(cli);
            window.show();
            QTimer::singleShot(200, &app, &QApplication::quit);
            return app.exec();
        }
        std::vector<std::wstring> arguments;
        const auto values = app.arguments();
        for (int i = 1; i < values.size(); ++i) {
            // Finder may supply a legacy process serial number rather than an input path.
            if (!values[i].startsWith("-psn_")) arguments.push_back(values[i].toStdWString());
        }
        const auto options = gui_parse_arguments(arguments);
        AstroZipWindow window(cli);
        app.window = &window;
        if (!options.path.empty()) window.selectPath(QString::fromStdWString(options.path), int(options.operation));
        else if (!app.openedPath.isEmpty()) window.selectPath(app.openedPath);
        window.show();
        if (options.auto_start)
            QTimer::singleShot(0, &window, [&window] { window.startJob(true); });
        const int result = app.exec();
        app.window = nullptr;
        return result;
    } catch (const std::exception &error) {
        QMessageBox::critical(nullptr, "AstroZip", QString::fromUtf8(error.what()));
        return 1;
    }
}
