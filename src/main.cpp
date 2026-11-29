#include "MainWindow.h"

#include <QLocalSocket>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setOrganizationName("2RX");
    app.setApplicationName("2RXOptimizer");
    app.setApplicationDisplayName(kAppName);
    app.setFont(QFont("Segoe UI", 10));
    app.setWindowIcon(makeIcon());
    app.setQuitOnLastWindowClosed(false);  // работаем в фоне, пока не нажат «Выход» в трее

    // Уже запущено? Просим прежний экземпляр показать окно и выходим.
    {
        QLocalSocket probe;
        probe.connectToServer("RX2OptimizerSingleton");
        if (probe.waitForConnected(300)) {
            probe.write("show");
            probe.waitForBytesWritten(300);
            return 0;
        }
    }

    const bool startInTray = app.arguments().contains("--tray") || QSettings().value("startMin", false).toBool();
    MainWindow w;
    if (!(startInTray && w.trayAvailable())) w.show();
    return app.exec();
}
