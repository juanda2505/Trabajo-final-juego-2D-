#include "agente.h"
#include <algorithm>
#include <cmath>

// ---- 1. Percepción ----
Estimulo Percepcion::percibir(double jugX, double jugY)
{
    Estimulo e;
    e.jugX = jugX;
    e.jugY = jugY;
    e.jugVx = hayAnterior ? jugX - ultimaX : 0;   // velocidad = cambio desde el tick anterior
    ultimaX = jugX;
    hayAnterior = true;
    return e;
}

// ---- 2. Aprendizaje ----
void Aprendizaje::registrar(const Estimulo &e)
{
    posiciones.push_back(e.jugX);
    velocidades.push_back(e.jugVx);
    if (posiciones.size() > MAX_MUESTRAS) {   // olvida lo más viejo
        posiciones.pop_front();
        velocidades.pop_front();
    }
}

double Aprendizaje::posicionMedia() const
{
    if (posiciones.empty()) return 0;
    double suma = 0;
    for (double p : posiciones) suma += p;
    return suma / posiciones.size();
}

double Aprendizaje::desviacion() const
{
    if (posiciones.empty()) return 0;
    double media = posicionMedia(), suma = 0;
    for (double p : posiciones) suma += (p - media) * (p - media);
    return std::sqrt(suma / posiciones.size());
}

double Aprendizaje::velocidadReciente(std::size_t n) const
{
    if (velocidades.empty()) return 0;
    std::size_t k = std::min(n, velocidades.size());
    double suma = 0;
    for (std::size_t i = velocidades.size() - k; i < velocidades.size(); ++i)
        suma += velocidades[i];
    return suma / k;
}

// ---- 3. Razonamiento ----
Decision Razonamiento::decidir(const Estimulo &e, const Aprendizaje &mem,
                               double origenX, double origenY, int nivel) const
{
    // Fácil: dispara recto hacia abajo
    if (nivel <= 0) return {0, VEL_BALA};

    // Ticks que tarda la bala en llegar a la altura del jugador
    double distancia = std::max(1.0, e.jugY - origenY);
    double tiempo = distancia / VEL_BALA;

    // Normal: apunta a donde está el jugador ahora
    double objetivo = e.jugX;

    // Difícil: aprende cómo juega y se anticipa
    if (nivel >= 2 && mem.muestras() >= MIN_MUESTRAS) {
        if (mem.desviacion() < UMBRAL_QUIETO)
            objetivo = mem.posicionMedia();                       // se queda en una zona
        else
            objetivo = e.jugX + mem.velocidadReciente() * tiempo; // se mueve: apunta adelante
    }

    objetivo = std::clamp(objetivo, 0.0, 800.0);
    double vx = std::clamp((objetivo - origenX) / tiempo, -6.0, 6.0);
    return {vx, VEL_BALA};
}

// ---- 4. Acción ----
Proyectil *Accion::ejecutar(const Decision &d, double x, double y) const
{
    return new Proyectil(x, y, d.vx, d.vy);
}

// ---- Agente completo ----
void Agente::percibir(double jugX, double jugY)
{
    ultimo = percepcion.percibir(jugX, jugY);
    aprendizaje.registrar(ultimo);
}

Proyectil *Agente::disparar(double x, double y) const
{
    Decision d = razonamiento.decidir(ultimo, aprendizaje, x, y, nivel);
    return accion.ejecutar(d, x, y);
}