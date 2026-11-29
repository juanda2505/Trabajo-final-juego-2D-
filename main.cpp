#include "mainwindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);//crea el sistema de qt: eventos, ventana, fuentes
    MainWindow w;
    w.show(); //muestra la ventana
    return QApplication::exec();//bucle de eventos: el programa sigue vivo hasta cerrar
}
