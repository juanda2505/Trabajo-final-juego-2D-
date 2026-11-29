#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QMessageBox>
#include <QPainter>
#include <QRandomGenerator>
#include <QInputDialog>
#include <QStringList>
#include <QDebug>
#include <QUrl>
#include <algorithm>
#include <cmath>
#include <stdexcept>

// Tiempo máximo para derrotar al jefe: 3750 ticks ≈ 60 s
static const int TIEMPO_JEFE = 3750;
static const int PUNTOS_RAYO = 15;
static const int PUNTOS_JEFE = 30;

// Carga un sprite; si no existe, lanza una excepción
static QPixmap cargarSprite(const QString &ruta)
{
    QPixmap p(ruta);
    if (p.isNull())
        throw std::runtime_error("No se pudo cargar el sprite: " + ruta.toStdString());
    return p;
}

// Captura la excepción: avisa y devuelve un cuadro magenta del tamaño indicado
static QPixmap cargarOMarcador(const QString &ruta, int ancho, int alto)
{
    try {
        return cargarSprite(ruta);
    } catch (const std::runtime_error &e) {
        qWarning() << e.what();
        QPixmap marcador(ancho, alto);
        marcador.fill(Qt::magenta);
        return marcador;
    }
}

// CONSTRUCTOR
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    // Dificultad: cambia el comportamiento del agente del jefe
    QStringList opciones = {"Fácil", "Normal", "Difícil"};
    bool ok = false;
    QString eleccion = QInputDialog::getItem(this, "Dificultad",
                                             "Elige la dificultad del galeón:",
                                             opciones, 1, false, &ok);
    nivelDificultad = ok ? opciones.indexOf(eleccion) : 1;

    // 1. Escenario
    scene = new QGraphicsScene(0, 0, 800, 600, this);
    view = new QGraphicsView(scene, this);
    setCentralWidget(view);
    resize(820, 620);

    // Fondo de mar y tierra
    QPixmap fondo(":/sprites/fondo_mar_tierra.png");
    if (!fondo.isNull())
        scene->setBackgroundBrush(fondo);

    view->setFocusPolicy(Qt::NoFocus);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    setFocusPolicy(Qt::StrongFocus);
    setFocus();

    // 2. Sprites (si falta alguno, se usa un cuadro magenta)
    QPixmap sprite = cargarOMarcador(":/sprites/personaje_capitan.png", 16, 16);

    spriteBala = QPixmap(3, 7);
    spriteBala.fill(QColor(0, 110, 255));
    {
        QPainter pb(&spriteBala);
        pb.fillRect(1, 0, 1, 7, QColor(180, 230, 255));
    }

    spriteBalaEnemiga = QPixmap(4, 6);
    spriteBalaEnemiga.fill(Qt::red);

    spriteBalaJefe = QPixmap(5, 7);
    spriteBalaJefe.fill(QColor(255, 150, 0));

    QPixmap hoja = cargarOMarcador(":/sprites/enemigo_barco.png", 33, 12);
    framesEnemigo[0] = hoja.copy(QRect(0, 0, 16, 12));
    framesEnemigo[1] = hoja.copy(QRect(17, 0, 16, 12));

    QPixmap hojaOsc = cargarOMarcador(":/sprites/enemigo_oscilante.png", 33, 12);
    framesOscilante[0] = hojaOsc.copy(QRect(0, 0, 16, 12));
    framesOscilante[1] = hojaOsc.copy(QRect(17, 0, 16, 12));

    QPixmap hojaJefe = cargarOMarcador(":/sprites/enemigo_jefe.png", 65, 16);
    framesJefe[0] = hojaJefe.copy(QRect(0, 0, 32, 16));
    framesJefe[1] = hojaJefe.copy(QRect(33, 0, 32, 16));

    // 3. Capitán
    goku = new Jugador(380, 540);
    gokuGrafico = new EntidadGrafica(goku, sprite);
    scene->addItem(gokuGrafico);

    // 4. Primera fila de barcos
    for (int i = 0; i < 4; ++i) {
        if (i % 2 == 1)
            crearEnemigoOscilante(200 + i * 100, 50);
        else
            crearEnemigo(50 + i * 150, 50);
    }

    // 5. Sonido de fondo y efectos
    iniciarSonido();

    // 6. Reloj del juego
    timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &MainWindow::actualizar);
    timer->start(16);

    setWindowTitle(QString("Puntos: 0   Vidas: %1").arg(goku->getVida()));
}

// DESTRUCTOR: borra la parte lógica de todo lo creado con "new"
MainWindow::~MainWindow()
{
    for (EntidadGrafica *g : balas)            delete g->getLogica();
    for (EntidadGrafica *g : balasEnemigas)    delete g->getLogica();
    for (EntidadGrafica *g : enemigosGraficos) delete g->getLogica();
    delete goku;
    delete ui;
}

// SONIDO: efectos cortos y música de fondo en bucle
void MainWindow::iniciarSonido()
{
    sonidoDisparo.setSource(QUrl("qrc:/sonidos/disparo.wav"));
    sonidoDisparo.setVolume(0.4f);
    sonidoExplosion.setSource(QUrl("qrc:/sonidos/explosion.wav"));
    sonidoExplosion.setVolume(0.6f);
    sonidoGolpe.setSource(QUrl("qrc:/sonidos/golpe.wav"));
    sonidoGolpe.setVolume(0.7f);

    musica = new QMediaPlayer(this);
    salidaMusica = new QAudioOutput(this);
    salidaMusica->setVolume(0.25f);
    musica->setAudioOutput(salidaMusica);
    musica->setSource(QUrl("qrc:/sonidos/musica.wav"));
    musica->setLoops(QMediaPlayer::Infinite);
    musica->play();
}

// ELIMINAR: quita el dibujo de la escena y borra la lógica
void MainWindow::eliminar(EntidadGrafica *g)
{
    scene->removeItem(g);
    delete g->getLogica();
    delete g;
}

// SUMAR MUERTE: puntos, sonido y victoria si cae el jefe
void MainWindow::sumarMuerte(Enemigo *e)
{
    sonidoExplosion.play();
    if (e->esJefe()) {
        jefeDerrotado = true;
        puntos += 10;
    } else {
        puntos += e->esOscilante() ? 2 : 1;
    }
}

// CREAR BARCO normal
void MainWindow::crearEnemigo(double x, double y)
{
    try {
        Enemigo *e = new Enemigo(x, y);
        EntidadGrafica *g = new EntidadGrafica(e, framesEnemigo[0], 3);
        scene->addItem(g);
        enemigosGraficos.push_back(g);
    } catch (const std::invalid_argument &ex) {
        qWarning() << "No se pudo crear el barco:" << ex.what();
    }
}

// CREAR BARCO oscilante
void MainWindow::crearEnemigoOscilante(double x, double y)
{
    try {
        EnemigoOscilante *e = new EnemigoOscilante(x, y);
        EntidadGrafica *g = new EntidadGrafica(e, framesOscilante[0], 3);
        scene->addItem(g);
        enemigosGraficos.push_back(g);
    } catch (const std::invalid_argument &ex) {
        qWarning() << "No se pudo crear el barco oscilante:" << ex.what();
    }
}

// CREAR JEFE: aparece arriba al centro y solo sale una vez
void MainWindow::crearJefe()
{
    try {
        Jefe *j = new Jefe(352, 30, nivelDificultad);
        EntidadGrafica *g = new EntidadGrafica(j, framesJefe[0], 3);
        scene->addItem(g);
        enemigosGraficos.push_back(g);
        jefeCreado = true;
    } catch (const std::invalid_argument &ex) {
        qWarning() << "No se pudo crear el jefe:" << ex.what();
    }
}

// ACTUALIZAR: el latido del juego, unas 60 veces por segundo
void MainWindow::actualizar()
{
    if (juegoTerminado) return;

    // --- Capitán ---
    double anchoGoku = gokuGrafico->boundingRect().width() * gokuGrafico->scale();
    goku->actualizar(izquierda, derecha, 800 - anchoGoku);
    gokuGrafico->sincronizar();

    // --- Rayo Solar ---
    actualizarRayo();

    // --- Balas del capitán ---
    for (auto it = balas.begin(); it != balas.end(); ) {
        Proyectil *p = static_cast<Proyectil*>((*it)->getLogica());
        p->actualizar();
        (*it)->sincronizar();

        bool golpeo = false;
        for (auto ie = enemigosGraficos.begin(); ie != enemigosGraficos.end(); ++ie) {
            if ((*it)->collidesWithItem(*ie)) {
                Enemigo *e = static_cast<Enemigo*>((*ie)->getLogica());
                e->recibirDanio(1);
                if (!e->estaViva()) {
                    sumarMuerte(e);
                    eliminar(*ie);
                    enemigosGraficos.erase(ie);   // el iterador ie ya no es válido: salimos
                }
                golpeo = true;
                break;
            }
        }

        if (golpeo || p->fueraDePantalla()) {
            eliminar(*it);
            it = balas.erase(it);
        } else {
            ++it;
        }
    }

    if (jefeDerrotado) {
        terminar("¡Victoria! Derrotaste al galeón");
        return;
    }

    // --- Enemigos ---
    for (EntidadGrafica *g : enemigosGraficos) {
        Enemigo *e = static_cast<Enemigo*>(g->getLogica());
        double anchoE = g->boundingRect().width() * g->scale();
        double altoE  = g->boundingRect().height() * g->scale();

        if (e->actualizar()) {
            const QPixmap *frames = e->esJefe() ? framesJefe
                                                : (e->esOscilante() ? framesOscilante : framesEnemigo);
            g->setPixmap(frames[e->getFrame()]);
        }
        e->revisarBorde(800, anchoE);
        g->sincronizar();

        // El agente del jefe percibe la posición del capitán en cada tick
        e->percibir(goku->getX() + anchoGoku / 2, goku->getY());

        if (e->listoParaDisparar()) {
            std::vector<Proyectil*> nuevas;
            e->disparar(nuevas, e->getX() + anchoE / 2 - 2, e->getY() + altoE);
            const QPixmap &sprite = e->esJefe() ? spriteBalaJefe : spriteBalaEnemiga;
            for (Proyectil *p : nuevas)
                agregarBalaEnemiga(p, sprite);
        }

        if (e->getY() > 500) {
            terminar("Los barcos llegaron al suelo");
            return;
        }
    }

    // --- Balas enemigas ---
    for (auto it = balasEnemigas.begin(); it != balasEnemigas.end(); ) {
        Proyectil *p = static_cast<Proyectil*>((*it)->getLogica());
        p->actualizar();
        (*it)->sincronizar();

        bool golpeo = (*it)->collidesWithItem(gokuGrafico);
        if (golpeo) {
            goku->recibirDanio(1);
            sonidoGolpe.play();
        }

        if (golpeo || p->fueraDePantalla()) {
            eliminar(*it);
            it = balasEnemigas.erase(it);
        } else {
            ++it;
        }
    }

    if (!goku->estaViva()) {
        terminar("El capitán fue derrotado");
        return;
    }

    // --- Jefe: aparece con 30 puntos y tiene tiempo limitado ---
    if (!jefeCreado && puntos >= PUNTOS_JEFE)
        crearJefe();

    if (jefeCreado) {
        ticksJefe++;
        if (ticksJefe >= TIEMPO_JEFE) {
            terminar("Se acabó el tiempo: el galeón escapó");
            return;
        }
    }

    // --- Aparición de barcos: solo mientras no esté el jefe ---
    contadorSpawn++;
    if (!jefeCreado && contadorSpawn >= 120 && enemigosGraficos.size() < 8) {
        double x = -1;
        for (int intento = 0; intento < 10 && x < 0; ++intento) {
            double candidato = QRandomGenerator::global()->bounded(640) + 40;
            bool libre = true;
            for (EntidadGrafica *g : enemigosGraficos) {
                Entidad *otro = g->getLogica();
                if (otro->getY() < 150 && std::abs(otro->getX() - candidato) < 80)
                    libre = false;
            }
            if (libre)
                x = candidato;
        }

        if (x >= 0) {
            if (QRandomGenerator::global()->bounded(3) == 0)
                crearEnemigoOscilante(std::clamp(x, 180.0, 620.0), 50);
            else
                crearEnemigo(x, 50);
            contadorSpawn = 0;
        }
    }

    // --- Título ---
    QString titulo = QString("Puntos: %1   Vidas: %2").arg(puntos).arg(goku->getVida());
    if (jefeCreado)
        titulo += QString("   Tiempo jefe: %1 s").arg((TIEMPO_JEFE - ticksJefe) * 16 / 1000);
    if (cargandoRayo)
        titulo += "   Rayo: cargando";
    else if (enfriamientoRayo > 0)
        titulo += QString("   Rayo: espera %1 s").arg(enfriamientoRayo / 60 + 1);
    else if (puntos >= PUNTOS_RAYO)
        titulo += "   Rayo: listo (C)";
    setWindowTitle(titulo);
}

void MainWindow::agregarProyectil(Proyectil *p, const QPixmap &sprite)
{
    EntidadGrafica *g = new EntidadGrafica(p, sprite, 3);
    scene->addItem(g);
    balas.push_back(g);
}

void MainWindow::agregarBalaEnemiga(Proyectil *p, const QPixmap &sprite)
{
    EntidadGrafica *g = new EntidadGrafica(p, sprite, 3);
    scene->addItem(g);
    balasEnemigas.push_back(g);
}

// DISPARAR: bala del capitán y su sonido
void MainWindow::disparar()
{
    sonidoDisparo.play();
    double ancho = gokuGrafico->boundingRect().width() * gokuGrafico->scale();
    agregarProyectil(new Proyectil(goku->getX() + ancho / 2 - 3, goku->getY() - 20),
                     spriteBala);
}

// RAYO SOLAR
void MainWindow::intentarRayo()
{
    if (puntos >= PUNTOS_RAYO && !cargandoRayo && enfriamientoRayo == 0) {
        cargandoRayo = true;
        cargaRayo = 0;
    }
}

void MainWindow::actualizarRayo()
{
    if (enfriamientoRayo > 0)
        enfriamientoRayo--;

    if (visualRayo && ++ticksVisualRayo >= 20) {
        scene->removeItem(visualRayo);
        delete visualRayo;
        visualRayo = nullptr;
    }

    if (cargandoRayo && ++cargaRayo >= 60) {
        cargandoRayo = false;
        enfriamientoRayo = 500;
        dispararRayo();
    }
}

void MainWindow::dispararRayo()
{
    double cx = gokuGrafico->x() + gokuGrafico->boundingRect().width() * gokuGrafico->scale() / 2;

    std::vector<EntidadGrafica*> tocados;
    for (EntidadGrafica *g : enemigosGraficos) {
        double ancho = g->boundingRect().width() * g->scale();
        if (g->x() < cx + 20 && g->x() + ancho > cx - 20)
            tocados.push_back(g);
    }

    for (EntidadGrafica *g : tocados) {
        Enemigo *e = static_cast<Enemigo*>(g->getLogica());
        e->recibirDanio(3);
        if (!e->estaViva()) {
            sumarMuerte(e);
            enemigosGraficos.erase(std::remove(enemigosGraficos.begin(),
                                               enemigosGraficos.end(), g),
                                   enemigosGraficos.end());
            eliminar(g);
        }
    }

    visualRayo = scene->addRect(cx - 20, 0, 40, 600,
                                QPen(Qt::NoPen),
                                QBrush(QColor(255, 230, 120, 200)));
    ticksVisualRayo = 0;
}

// TERMINAR
void MainWindow::terminar(const QString &motivo)
{
    juegoTerminado = true;
    timer->stop();
    QMessageBox::information(this, "Fin del juego",
                             QString("%1\nPuntos: %2").arg(motivo).arg(puntos));
    close();
}

// TECLA PRESIONADA
void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) return;

    if (event->key() == Qt::Key_Left)  izquierda = true;
    if (event->key() == Qt::Key_Right) derecha = true;
    if (event->key() == Qt::Key_Space) disparar();
    if (event->key() == Qt::Key_C)     intentarRayo();
}

// TECLA SOLTADA
void MainWindow::keyReleaseEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) return;

    if (event->key() == Qt::Key_Left)  izquierda = false;
    if (event->key() == Qt::Key_Right) derecha = false;
}