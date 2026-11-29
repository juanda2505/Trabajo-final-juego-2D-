#ifndef AGENTE_H
#define AGENTE_H

#include <cstddef>
#include <deque>
#include "proyectil.h"

/*
 * AGENTE INTELIGENTE (lo usa el galeón jefe para apuntar al jugador)
 * Cuatro partes separadas, cada una con una sola tarea:
 *   1. Percepción : registra dónde está el jugador y hacia dónde se mueve.
 *   2. Aprendizaje: guarda las últimas posiciones y resume cómo juega.
 *   3. Razonamiento: decide hacia dónde disparar según la dificultad.
 *   4. Acción     : crea la bala con la decisión tomada.
 * No usa Qt: es lógica pura.
 */

// Lo que el agente percibe en un momento dado
struct Estimulo {
    double jugX = 0;     // centro horizontal del jugador
    double jugY = 0;     // altura del jugador
    double jugVx = 0;    // cuánto se movió en el último tick
};

// Lo que el agente decide: la velocidad de la bala
struct Decision {
    double vx;
    double vy;
};

// 1. PERCEPCIÓN
class Percepcion {
    double ultimaX = 0;
    bool hayAnterior = false;
public:
    Estimulo percibir(double jugX, double jugY);
};

// 2. APRENDIZAJE: memoria de las últimas 120 posiciones (unos 2 segundos)
class Aprendizaje {
    static constexpr std::size_t MAX_MUESTRAS = 120;
    std::deque<double> posiciones;
    std::deque<double> velocidades;
public:
    void registrar(const Estimulo &e);
    std::size_t muestras() const { return posiciones.size(); }
    double posicionMedia() const;                    // dónde suele estar el jugador
    double desviacion() const;                       // cuánto se mueve alrededor de esa zona
    double velocidadReciente(std::size_t n = 20) const;
};

// 3. RAZONAMIENTO
//    nivel 0 (fácil)  : dispara recto hacia abajo
//    nivel 1 (normal) : apunta a donde está el jugador ahora
//    nivel 2 (difícil): usa lo aprendido para anticiparse
class Razonamiento {
public:
    static constexpr double VEL_BALA = 6;
    static constexpr std::size_t MIN_MUESTRAS = 30;   // antes de esto aún no sabe nada
    static constexpr double UMBRAL_QUIETO = 60;       // si se mueve menos que esto, "acampa"

    Decision decidir(const Estimulo &e, const Aprendizaje &mem,
                     double origenX, double origenY, int nivel) const;
};

// 4. ACCIÓN
class Accion {
public:
    Proyectil *ejecutar(const Decision &d, double x, double y) const;
};

// El agente completo: une las cuatro partes
class Agente {
    Percepcion percepcion;
    Aprendizaje aprendizaje;
    Razonamiento razonamiento;
    Accion accion;
    Estimulo ultimo;
    int nivel;
public:
    explicit Agente(int nivel = 2) : nivel(nivel) {}

    // Se llama en cada tick: percibe y aprende
    void percibir(double jugX, double jugY);

    // Razona y actúa: devuelve la bala que dispara desde (x, y)
    Proyectil *disparar(double x, double y) const;
};

#endif