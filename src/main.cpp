#include "ventana.h"

#include <QApplication>
#include <QFile>
#include <QPalette>

int main(int argc, char* argv[]) {
    QApplication aplicacion(argc, argv);
    aplicacion.setApplicationName(QStringLiteral("Arequipa 105"));
    aplicacion.setOrganizationName(QStringLiteral("UNSA"));
    aplicacion.setStyle(QStringLiteral("Fusion"));
    QPalette paleta;
    paleta.setColor(QPalette::Window, QColor("#111c2a"));
    paleta.setColor(QPalette::WindowText, QColor("#dde8f2"));
    paleta.setColor(QPalette::Base, QColor("#0c1622"));
    paleta.setColor(QPalette::Text, QColor("#dde8f2"));
    paleta.setColor(QPalette::Button, QColor("#172638"));
    paleta.setColor(QPalette::ButtonText, QColor("#dde8f2"));
    paleta.setColor(QPalette::Highlight, QColor("#245269"));
    paleta.setColor(QPalette::HighlightedText, QColor("#f5fcff"));
    aplicacion.setPalette(paleta);
    QFile estilo(QStringLiteral(":/tactico.qss"));
    if (estilo.open(QIODevice::ReadOnly)) aplicacion.setStyleSheet(QString::fromUtf8(estilo.readAll()));
    VentanaPrincipal ventana;
    ventana.show();
    return aplicacion.exec();
}
