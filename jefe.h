#ifndef JEFE_H
#define JEFE_H

#include "enemigo.h"
#include "agente.h"

/*
 * JEFE (galeón insignia)
 * Hereda de Enemigo. Se mueve de lado a lado sin bajar.
 * Dispara en abanico: dos balas inclinadas y una central guiada por su agente.
 * En la segunda fase dispara dos balas más.
 */
class Jefe : public Enemigo {
    int direccion = 1;     // 1 = derecha, -1 = izquierda
    bool furia = false;    // segunda fase: cuando le queda la mitad de la vida
    Agente agente;         // el "cerebro" del jefe
public:
    Jefe(double x, double y, int nivel = 2);

    void moverse() override;
    void revisarBorde(double maxX, double ancho) override;
    void disparar(std::vector<Proyectil*> &salida, double x, double y) const override;
    void percibir(double jugX, double jugY) override { agente.percibir(jugX, jugY); }
    bool esJefe() const override { return true; }
};

#endif