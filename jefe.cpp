#include "jefe.h"

Jefe::Jefe(double x, double y, int nivel)
    : Enemigo(x, y, 15, 0, 2, 60), agente(nivel) {}

void Jefe::moverse()
{
    if (!furia && getVida() <= 7)
        furia = true;

    double paso = furia ? 6 : 3;
    mover(direccion * paso, 0);
}

void Jefe::revisarBorde(double maxX, double ancho)
{
    if (x <= 0)              direccion = 1;
    if (x + ancho >= maxX)   direccion = -1;
}

void Jefe::disparar(std::vector<Proyectil*> &salida, double x, double y) const
{
    salida.push_back(new Proyectil(x, y, -2, 4));
    salida.push_back(agente.disparar(x, y));
    salida.push_back(new Proyectil(x, y, 2, 4));
    if (furia) {
        salida.push_back(new Proyectil(x, y, -4, 4));
        salida.push_back(new Proyectil(x, y, 4, 4));
    }
}