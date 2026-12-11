#include "MainWindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("QtNotes"));
    QCoreApplication::setApplicationName(QStringLiteral("QtNotes"));
    app.setStyle(QStringLiteral("Fusion"));

    // Optional: qtnotes /path/to/vault
    MainWindow window(QCoreApplication::arguments().value(1));
    window.show();
    return app.exec();
}
