#include "sprite.h"
#include "llave.h"
#include "vehiculo.h"
#include "liana.h"
#include "objeto.h"
#include "proyectil.h"
#include <QGraphicsSceneMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QGraphicsPixmapItem>
#include <QApplication>
#include "mainwindow.h"
#include "villano.h"
#include "ui_mainwindow.h"
#include "jugador.h"
#include <QStackedWidget>
#include <QEvent>
#include <QFont>
#include <QFrame>
#include <QGraphicsView>
#include <QKeyEvent>
#include <QLabel>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <QSoundEffect>
#include <QAudioOutput>
#include <QAudioDevice>
#include <QMediaDevices>
#include <QDebug>
#include <QUrl>
#include <QMediaPlayer>
#include <QPainterPath>
#include <QtMath>
#include <QLinearGradient>
#include <QBrush>
#include <QColor>
#include <QGraphicsRectItem>
#include <QImageReader>
#include <QGraphicsSimpleTextItem>
#include <QPen>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <limits>
#include <QGraphicsEllipseItem>
#include <QImage>
#include <QGraphicsLineItem>
#include <QGraphicsTextItem>
#include <QGuiApplication>
#include <QPolygonF>
#include <stdexcept>
#include <QLineF>

using namespace std;

MainWindow::MainWindow(QWidget* padre)
    : QMainWindow(padre)
    , interfaz(new Ui::MainWindow)
{
    interfaz->setupUi(this);

    // Objetos Qt, como en el ejemplo de clase.
    iniciarAudio();
    establecerPausa(true); // La musica del juego espera al menu.
    escena = new QGraphicsScene(this);
    iniciarCasa();
    conectarSonido(this);
    connect(this, SIGNAL(capturaOAlarmaAgotada()), this, SLOT(reiniciarPerry()));
    conectarSonido(casaObtenerJugador());
    connect(casaObtenerJugador(), SIGNAL(camuflajeCambiado(bool)), this, SLOT(sonarCamuflaje(bool)));
    vista = new QGraphicsView(this);
    jugador = casaObtenerJugador();
    temporizador = new QTimer(this);
    prepararVentana();

    connect(temporizador, SIGNAL(timeout()), this, SLOT(moverFigura()));
    connect(this, SIGNAL(controlesLiberados()), this, SLOT(limpiarTeclado()));
    // La transicion se ejecuta al terminar la actualizacion de la escena.
    connect(this, SIGNAL(casaSuperada()), this, SLOT(entrarCarretera()), Qt::QueuedConnection);

    temporizador->setTimerType(Qt::PreciseTimer);
    actualizarFondo();
    actualizarMarcador();
    tiempo.start();
    temporizador->setInterval(16); // Aproximadamente 60 actualizaciones por segundo.
    mostrarMenu();
    pantallas->setCurrentWidget(introduccion);
    iniciar();
}

void MainWindow::prepararVentana()
{
    interfaz->menubar->hide();
    interfaz->statusbar->hide();
    vista->setViewportUpdateMode(QGraphicsView::MinimalViewportUpdate);
    vista->setScene(escena);
    vista->setFrameShape(QFrame::NoFrame);
    vista->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    vista->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    vista->setFixedSize(ConfiguracionCasa::anchoVista, ConfiguracionCasa::altoVista);
    QWidget* contenedor = new QWidget(this);
    auto* distribucion = new QVBoxLayout(contenedor);
    distribucion->setContentsMargins(0,0,0,0);
    distribucion->setSpacing(0);
    distribucion->addWidget(vista, 0, Qt::AlignCenter);
    prepararHUD();
    prepararMenu(contenedor);
    setFixedSize(960,660);
    vista->setFocusPolicy(Qt::StrongFocus);
    vista->installEventFilter(this);
    vista->centerOn(jugador);
}

MainWindow::~MainWindow()
{
    temporizador->stop();
    vista->removeEventFilter(this);
    if (introTimer) introTimer->stop();
    if (finalCinematicaTimer) finalCinematicaTimer->stop();

    if (introMusica) introMusica->stop();
    if (musica) musica->stop();
    delete interfaz;
    // QObject libera escena/vista/temporizador; la escena libera sus items.
}

void MainWindow::limpiarTeclado()
{
    teclaArriba = false;
    teclaAbajo = false;
    teclaIzquierda = false;
    teclaDerecha = false;
    if (hacienda)
        establecerAgarre(false);
    actualizarDireccion();
}

bool MainWindow::eventFilter(QObject* objeto, QEvent* evento)
{
    if (objeto == introduccion && introduccion) {
        if (evento->type()==QEvent::Paint) { introPaintEvent(static_cast<QPaintEvent*>(evento)); return true; }
        if (evento->type()==QEvent::KeyPress) { introKeyPressEvent(static_cast<QKeyEvent*>(evento)); return true; }
        if (evento->type()==QEvent::KeyRelease) { introKeyReleaseEvent(static_cast<QKeyEvent*>(evento)); return true; }
    }
    if (objeto == finalCinematica && finalCinematica) {
        if (evento->type() == QEvent::Paint) {
            pintarCinematicaFinal(static_cast<QPaintEvent*>(evento));
            return true;
        }
        if (evento->type() == QEvent::KeyPress) {
            auto* tecla = static_cast<QKeyEvent*>(evento);
            if (!tecla->isAutoRepeat() && finalMenuVisible) {
                if (tecla->key() == Qt::Key_Up || tecla->key() == Qt::Key_Down) {
                    finalMenuSeleccion = qBound(0, finalMenuSeleccion +
                        (tecla->key() == Qt::Key_Up ? -1 : 1), 1);
                    finalCinematica->update();
                } else if (tecla->key() == Qt::Key_Return || tecla->key() == Qt::Key_Enter) {
                    finalMenuConfirmacion = true;
                }
            }
            return true;
        }
        if (evento->type() == QEvent::KeyRelease) {
            auto* tecla = static_cast<QKeyEvent*>(evento);
            if (!tecla->isAutoRepeat() && finalMenuVisible && finalMenuConfirmacion &&
                (tecla->key() == Qt::Key_Return || tecla->key() == Qt::Key_Enter)) {
                finalMenuConfirmacion = false;
                ejecutarOpcionFinal();
            }
            return true;
        }
        if (evento->type() == QEvent::FocusOut) finalMenuConfirmacion = false;
        if (evento->type() == QEvent::MouseButtonPress ||
            evento->type() == QEvent::MouseButtonRelease ||
            evento->type() == QEvent::MouseButtonDblClick ||
            evento->type() == QEvent::Wheel)
            return true;
    }
    if (objeto == menu && menu) {
        if (evento->type()==QEvent::Paint) { menuPaintEvent(static_cast<QPaintEvent*>(evento)); return true; }
        if (evento->type()==QEvent::KeyPress || evento->type()==QEvent::KeyRelease) {
            auto* tecla=static_cast<QKeyEvent*>(evento);
            const bool pulsada=evento->type()==QEvent::KeyPress;
            const int key=tecla->key();
            if (key==Qt::Key_Return || key==Qt::Key_Enter) {
                if (!tecla->isAutoRepeat()) {
                    if(pulsada) menuConfirmacion=true;
                    else if(menuConfirmacion) { menuConfirmacion=false; elegirModo(); }
                }
            } else if (pulsada && (key==Qt::Key_Up || key==Qt::Key_Down)) {
                menuSeleccion=qBound(0,menuSeleccion+(key==Qt::Key_Up?-1:1),2);
                menu->update();
            }
            return true;
        }
        if(evento->type()==QEvent::FocusOut) menuConfirmacion=false;
        if(evento->type()==QEvent::MouseButtonPress || evento->type()==QEvent::MouseButtonRelease || evento->type()==QEvent::MouseButtonDblClick || evento->type()==QEvent::Wheel) return true;
    }
    if (objeto == arena && arena && enArena) {
        if ((pausaUsuario || instruccionesActivas || enMenu) &&
            (evento->type()==QEvent::GraphicsSceneMouseMove || evento->type()==QEvent::GraphicsSceneMousePress || evento->type()==QEvent::GraphicsSceneMouseRelease)) return true;
        if (evento->type()==QEvent::GraphicsSceneMouseMove) {
            arenaMouseMoveEvent(static_cast<QGraphicsSceneMouseEvent*>(evento)); return true;
        }
        if (evento->type()==QEvent::GraphicsSceneMousePress) {
            auto *e=static_cast<QGraphicsSceneMouseEvent*>(evento);
            arenaMousePressEvent(e);
            if(e->isAccepted()) return true;
        }
    }

    if (objeto != vista)
        return QMainWindow::eventFilter(objeto, evento);

    if (enMenu)
        return QMainWindow::eventFilter(objeto, evento);

    if (evento->type() == QEvent::FocusOut)
    {
        limpiarTeclado();
        temporizador->stop();
        establecerPausa(true);
        setWindowTitle("Perry: Operacion Medellin - Pausa");
    }
    else if (evento->type() == QEvent::FocusIn)
    {
        if (!pausaUsuario && !instruccionesActivas) {
            tiempo.start(); temporizador->start(); establecerPausa(false);
        }
        actualizarMarcador(); actualizarTitulo();
    }
    else if (evento->type() == QEvent::KeyPress || evento->type() == QEvent::KeyRelease)
    {
        QKeyEvent* tecla = static_cast<QKeyEvent*>(evento);
        // La vista tiene el foco; enviamos sus teclas a los metodos de la ventana.
        if (evento->type() == QEvent::KeyPress)
            keyPressEvent(tecla);
        else
            keyReleaseEvent(tecla);
        return tecla->isAccepted();
    }
    return QMainWindow::eventFilter(objeto, evento);
}

void MainWindow::keyPressEvent(QKeyEvent* evento)
{
    if (procesarTecla(evento))
        evento->accept();
    else
        QMainWindow::keyPressEvent(evento);
}

void MainWindow::keyReleaseEvent(QKeyEvent* evento)
{
    if (procesarTecla(evento))
        evento->accept();
    else
        QMainWindow::keyReleaseEvent(evento);
}

bool MainWindow::procesarTecla(QKeyEvent* evento)
{
    if (enMenu || enCinematicaFinal) return true;
    // Una pulsacion larga no debe activar varias veces salto o camuflaje.
    if (evento->isAutoRepeat())
        return true;
    const bool presionada = evento->type() == QEvent::KeyPress;
    if (pausaUsuario) {
        if (presionada && evento->key()==Qt::Key_N) mostrarMenu();
        else if (presionada && evento->key()==Qt::Key_S) {
            pausaUsuario=false; reanudarSiListo();
        }
        return true;
    }
    if (presionada && evento->key()==Qt::Key_P) {
        pausaUsuario=true; limpiarTeclado(); temporizador->stop();
        establecerPausa(true); actualizarMarcador(); return true;
    }
    if (instruccionesActivas) {
        if (presionada && (evento->key()==Qt::Key_Return || evento->key()==Qt::Key_Enter)) {
            instruccionesActivas=false; reanudarSiListo();
        }
        return true;
    }
    if (evento->key() == Qt::Key_M)
    {
        if (presionada)
            establecerHabilitado(!estaHabilitado());
        return true;
    }
    if (enDesenlace)
    {
        switch (evento->key())
        {
        case Qt::Key_A:
            teclaIzquierda = presionada;
            actualizarDireccion();
            break;
        case Qt::Key_D:
            teclaDerecha = presionada;
            actualizarDireccion();
            break;
        case Qt::Key_W:
            if (presionada)
                finalSaltar();
            break;
        case Qt::Key_E:
            if (presionada)
                finalActivarEscudo();
            break;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (presionada)
                continuar();
            break;
        case Qt::Key_1:
            if (presionada)
                elegir(false);
            break;
        case Qt::Key_2:
            if (presionada)
                elegir(true);
            break;
        case Qt::Key_R:
            if (presionada)
                volverCasa();
            break;
        default:
            break;
        }
        return true;
    }
    bool mover = presionada;
    if (!enCarretera && !enHacienda && !enEntrada && !enArena && casaObtenerEstado() != MainWindow::EnJuego)
        mover = false;

    switch (evento->key())
    {
    case Qt::Key_W:
        if (enArena || enEntrada || enHacienda) {
            if (presionada) {
                if (enArena) arenaSaltar();
                else if (enEntrada) entradaSaltar();
                else if (!estaEnLiana()) rioSaltar();
            }
            return true;
        }
        teclaArriba = mover;
        break;
    case Qt::Key_S:
        teclaAbajo = mover;
        break;
    case Qt::Key_A:
        teclaIzquierda = mover;
        break;
    case Qt::Key_D:
        teclaDerecha = mover;
        break;
    case Qt::Key_R:
        if (presionada)
        {
            if (enArena)
            {
                if (arenaObtenerEstado() == MainWindow::Derrota)
                    reiniciarHacienda();
                else
                {
                    limpiarTeclado();
                    arenaEstablecerDificultad(casaDificultadActual());
                    arenaReiniciar();
                    reiniciarMusica(Sonido::Popeye);
                    actualizarFondo();
                    actualizarMarcador();
                    tiempo.start();
                }
            }
            else if (enEntrada)
            {
                if (entradaObtenerEstado() == MainWindow::Derrota)
                    reiniciarHacienda();
                else
                {
                    limpiarTeclado();
                    entradaEstablecerDificultad(casaDificultadActual());
                    entradaReiniciar();
                    reiniciarPerry();
                    actualizarFondo();
                    actualizarMarcador();
                    tiempo.start();
                }
            }
            else if (enHacienda)
            {
                limpiarTeclado();
                rioEstablecerDificultad(casaDificultadActual());
                rioReiniciar();
                reiniciarPerry();
                actualizarFondo();
                actualizarMarcador();
                tiempo.start();
            }
            else
                volverCasa();
        }
        return true;
    case Qt::Key_Space:
        if (enHacienda) {
            if (presionada && estaEnLiana()) {
                establecerAgarre(false);
                rioSaltar(); // Sale con la velocidad tangencial de la liana.
            } else {
                establecerAgarre(presionada);
            }
        }
        return true;
    case Qt::Key_Q:
        if (enArena && presionada)
            activarAgilidad();
        return true;
    case Qt::Key_E:
        if (enArena && presionada)
            arenaActivarEscudo();
        if (enCarretera && presionada)
            carreteraActivarEscudo();
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (enArena && presionada)
            arenaGolpear();
        else if (enEntrada && presionada)
            entradaGolpear();
        else if (enCarretera && presionada)
            entrarHacienda();
        return true;
    case Qt::Key_C:
        if (enEntrada && presionada)
            transformar();
        else if (presionada && !enArena && !enCarretera && !enHacienda
            && casaObtenerEstado() == MainWindow::EnJuego)
            jugador->alternarCamuflaje();
        return true;
    default:
        return false;
    }
    actualizarDireccion();
    return true;
}

void MainWindow::actualizarDireccion()
{
    int horizontal = 0;
    int vertical = 0;
    if (teclaDerecha)
        ++horizontal;
    if (teclaIzquierda)
        --horizontal;
    if (teclaAbajo)
        ++vertical;
    if (teclaArriba)
        --vertical;

    if (enDesenlace)
        finalEstablecerDireccion(horizontal);
    else if (enArena)
        arenaEstablecerDireccion(horizontal);
    else if (enEntrada)
        entradaEstablecerDireccion(horizontal);
    else if (enHacienda)
        rioEstablecerDireccion(horizontal);
    else if (enCarretera)
        carreteraEstablecerDireccion(horizontal);
    else
        jugador->establecerDireccion(QPointF(horizontal, vertical));
}

void MainWindow::moverFigura()
{
    if (enMenu || enCinematicaFinal || pausaUsuario || instruccionesActivas) return;
    // Se mide el tiempo real: la rapidez no depende de cuantos timeout lleguen.
    const qreal segundos = tiempo.restart() / 1000.0;
    if (enDesenlace)
    {
        finalActualizar(segundos);
        if (enCinematicaFinal) return;
    }
    else if (enArena)
    {
        arenaActualizar(segundos);
    }
    else if (enEntrada)
    {
        entradaActualizar(segundos);
    }
    else if (enHacienda)
    {
        rioActualizar(segundos);
        vista->centerOn(rioObtenerJugador());
    }
    else if (enCarretera)
    {
        carreteraActualizar(segundos);
    }
    else
    {
        // MainWindow actualiza a Perry, a los guardias y a las llaves.
        casaActualizar(segundos);
        if(casaEstado==Reiniciando && casaAlarma && casaTiempoRestante<=0) vista->centerOn(casaPuerta);
        else vista->centerOn(jugador);
    }
    actualizarFondo();
    actualizarMarcador();
}

void MainWindow::actualizarMarcador()
{
    if (enDesenlace) mostrarEstado(finalCorazonesRestantes());
    else if (enArena) mostrarEstado(arenaCorazonesRestantes(), obtenerPopeye()->resistenciaActual());
    else if (enEntrada) mostrarEstado(entradaCorazonesRestantes());
    else if (enHacienda) mostrarEstado(vidasRestantes());
    else if (enCarretera) mostrarEstado(resistenciaActual(), -1, int(distanciaRecorrida()));
    else mostrarEstado(casaObtenerEstado() == MainWindow::Reiniciando ? 0 : 1);
}

void MainWindow::actualizarTitulo()
{
    if (enMenu)
    {
        setWindowTitle("Perry: Operacion Medellin - Elegir modo");
        return;
    }
    if (enDesenlace)
    {
        setWindowTitle("Perry: Operacion Medellin - Desenlace");
        return;
    }
    if (enArena)
    {
        setWindowTitle("Perry: Operacion Medellin - Combate contra Popeye");
        return;
    }
    if (enEntrada)
    {
        setWindowTitle("Perry: Operacion Medellin - Entrada vigilada");
        return;
    }
    if (enHacienda)
        setWindowTitle("Perry: Operacion Medellin - Hacienda");
    else if (enCarretera)
        setWindowTitle("Perry: Operacion Medellin - Carretera");
    else
        setWindowTitle("Perry: Operacion Medellin - La casa");
}

void MainWindow::responderDerrotaCarretera()
{
    if (!enMenu && enCarretera && carreteraObtenerEstado() == MainWindow::Derrota)
        volverCasa();
}

void MainWindow::entrarCarretera()
{
    if (enMenu || enCarretera || enHacienda || enEntrada || enArena || enDesenlace
        || casaObtenerEstado() != MainWindow::Completado)
        return;
    limpiarTeclado();
    if (!carretera)
    {
        carretera = new QGraphicsScene(this);
        iniciarCarretera();

        connect(this, SIGNAL(partidaPerdida()), this, SLOT(responderDerrotaCarretera()),
            Qt::QueuedConnection);
    }
    carreteraEstablecerDificultad(casaDificultadActual());
    carreteraReiniciar();
    enCarretera = true;
    establecerMusica(Sonido::Perry);
    vista->setScene(carretera);
    vista->centerOn(carretera->sceneRect().center());

    setWindowTitle("Perry: Operacion Medellin - Carretera");
    actualizarFondo();
    actualizarMarcador();
    tiempo.start();
    mostrarInstrucciones();
}
void MainWindow::volverCasa()
{
    if (enMenu) return;
    limpiarTeclado();
    enCarretera = false;
    enHacienda = false;
    enEntrada = false;
    enArena = false;
    enDesenlace = false;
    reiniciarCasa();
    reiniciarPerry();
    vista->setViewportUpdateMode(QGraphicsView::MinimalViewportUpdate);
    vista->setScene(escena);
    vista->centerOn(jugador);

    setWindowTitle("Perry: Operacion Medellin - La casa");
    actualizarFondo();
    actualizarMarcador();
    tiempo.start();
}

void MainWindow::entrarHacienda()
{
    if (enMenu || !enCarretera || carreteraObtenerEstado() != MainWindow::Llegada)
        return;
    limpiarTeclado();
    if (!hacienda)
    {
        hacienda = new QGraphicsScene(this);
        iniciarRio();
        connect(this, SIGNAL(vidasAgotadas()), this, SLOT(reiniciarPerry()));
        conectarSonido(rioObtenerJugador());
        connect(this, SIGNAL(lianasSuperadas()), this, SLOT(entrarZonaEscoltas()), Qt::QueuedConnection);
    }
    enCarretera = false;
    enHacienda = true;
    establecerMusica(Sonido::Perry);
    rioEstablecerDificultad(casaDificultadActual());
    rioReiniciar();
    // El fondo se desplaza a otra velocidad: repintamos la vista visible.
    vista->setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    vista->setScene(hacienda);
    vista->centerOn(rioObtenerJugador());

    setWindowTitle("Perry: Operacion Medellin - Hacienda");
    actualizarFondo();
    actualizarMarcador();
    tiempo.start();
    mostrarInstrucciones();
}

void MainWindow::entrarZonaEscoltas()
{
    if (enMenu || !enHacienda || rioObtenerEstado() != MainWindow::Completado)
        return;
    limpiarTeclado();
    if (!entrada)
    {
        entrada = new QGraphicsScene(this);
        iniciarEntrada();
        conectarSonido(entradaObtenerJugador());
        connect(this, SIGNAL(entradaSuperada()), this, SLOT(entrarArena()), Qt::QueuedConnection);
        connect(this, SIGNAL(partidaPerdida()), this, SLOT(reiniciarHacienda()), Qt::QueuedConnection);
    }
    enHacienda = false;
    enEntrada = true;
    establecerMusica(Sonido::Perry);
    entradaEstablecerDificultad(casaDificultadActual());
    entradaReiniciar();
    vista->setViewportUpdateMode(QGraphicsView::MinimalViewportUpdate);
    vista->setScene(entrada);
    vista->centerOn(entrada->sceneRect().center());

    setWindowTitle("Perry: Operacion Medellin - Entrada vigilada");
    actualizarFondo();
    actualizarMarcador();
    tiempo.start();
    mostrarInstrucciones();
}
void MainWindow::reiniciarHacienda()
{
    if (enMenu) return;
    const bool perdioEntrada = enEntrada && entradaObtenerEstado() == MainWindow::Derrota;
    const bool perdioArena = enArena && arenaObtenerEstado() == MainWindow::Derrota;
    if (!perdioEntrada && !perdioArena)
        return;
    limpiarTeclado();
    enEntrada = false;
    enArena = false;
    enHacienda = true;
    reiniciarPerry();
    rioEstablecerDificultad(casaDificultadActual());
    rioReiniciar();
    vista->setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    vista->setScene(hacienda);
    vista->centerOn(rioObtenerJugador());

    setWindowTitle("Perry: Operacion Medellin - Hacienda");
    actualizarFondo();
    actualizarMarcador();
    tiempo.start();
}

void MainWindow::entrarArena()
{
    if (enMenu || !enEntrada || entradaObtenerEstado() != MainWindow::Completada)
        return;
    limpiarTeclado();
    if (!arena)
    {
        arena = new QGraphicsScene(this);
        iniciarArena();
        arena->installEventFilter(this);
        connect(this, SIGNAL(victoriaConseguida()), this, SLOT(detenerMusica()));
        conectarSonido(arenaObtenerJugador());
        connect(this, SIGNAL(combateSuperado()), this, SLOT(entrarDesenlace()), Qt::QueuedConnection);
    }
    enEntrada = false;
    enArena = true;
    reiniciarMusica(Sonido::Popeye);
    arenaEstablecerDificultad(casaDificultadActual());
    arenaReiniciar();
    vista->setViewportUpdateMode(QGraphicsView::MinimalViewportUpdate);
    vista->setScene(arena);
    vista->setMouseTracking(true);
    vista->viewport()->setMouseTracking(true);
    vista->centerOn(arena->sceneRect().center());

    setWindowTitle("Perry: Operacion Medellin - Combate contra Popeye");
    actualizarFondo();
    actualizarMarcador();
    tiempo.start();
    mostrarInstrucciones();
}

void MainWindow::entrarDesenlace()
{
    if (enMenu || !enArena || arenaObtenerEstado() != MainWindow::Victoria)
        return;
    limpiarTeclado();
    if (!desenlace)
    {
        desenlace = new QGraphicsScene(this);
        iniciarFinal();
        conectarSonido(finalObtenerJugador());
        connect(this, SIGNAL(juegoPerdido()), this, SLOT(volverCasa()), Qt::QueuedConnection);
        connect(this, SIGNAL(reinicioSolicitado()), this, SLOT(volverCasa()), Qt::QueuedConnection);
    }
    enArena = false;
    enDesenlace = true;
    celebrarVictoriaPopeye();
    finalReiniciar(arenaCorazonesRestantes());
    vista->setViewportUpdateMode(QGraphicsView::MinimalViewportUpdate);
    vista->setScene(desenlace);
    vista->centerOn(desenlace->sceneRect().center());

    actualizarTitulo();
    actualizarFondo();
    actualizarMarcador();
    tiempo.start();
}

void MainWindow::conectarSonido(QObject* emisor)
{
    connect(emisor, SIGNAL(sonidoSolicitado(int)), this, SLOT(reproducir(int)));
}

void MainWindow::prepararMenu(QWidget* pantallaJuego)
{
    pantallas = new QStackedWidget(this);
    pantallas->setObjectName("pantallas");
    menu = new QWidget(pantallas);
    iniciarMenu();
    menu->installEventFilter(this);
    menu->setFocusPolicy(Qt::StrongFocus);
    pantallas->addWidget(menu);
    pantallas->addWidget(pantallaJuego);
    introduccion = new QWidget(pantallas);
    iniciarIntro();
    introduccion->installEventFilter(this);
    pantallas->addWidget(introduccion);

    // Pantalla final: reutiliza los sprites y el laboratorio de la introduccion.
    finalCinematica = new QWidget(pantallas);
    finalCinematica->setObjectName("cinematicaFinal");
    finalCinematica->setFocusPolicy(Qt::StrongFocus);
    finalCinematica->installEventFilter(this);
    pantallas->addWidget(finalCinematica);

    finalCinematicaTimer = new QTimer(this);
    finalCinematicaTimer->setInterval(33);
    finalCinematicaTimer->setObjectName("relojCinematicaFinal");
    connect(finalCinematicaTimer, &QTimer::timeout, this, [this]() {
        if (!enCinematicaFinal || finalMenuVisible)
            return;
        finalCinematicaSegundos += finalCinematicaReloj.restart() / 1000.0;
        if (finalCinematicaSegundos >= 8.5) {
            finalCinematicaSegundos = 8.5;
            finalMenuVisible = true;
            finalCinematicaTimer->stop();
        }
        finalCinematica->update();
    });
    
    setCentralWidget(pantallas);
    // La jerarquia de padres Qt libera ambas pantallas y sus controles.
}

void MainWindow::mostrarMenu()
{
    if (finalCinematicaTimer) finalCinematicaTimer->stop();
    enCinematicaFinal = false;
    finalMenuVisible = false;
    limpiarTeclado();
    enMenu = true;
    pausaUsuario=false; instruccionesActivas=false;
    temporizador->stop();
    establecerPausa(true);
    detenerMusica();
    setFixedSize(960,660);
    pantallas->setCurrentIndex(0);
    menuSeleccion=static_cast<int>(casaDificultadActual());
    menuConfirmacion=false;
    menu->update(); menu->setFocus();
    actualizarTitulo();
}

void MainWindow::elegirModo()
{
    if (!enMenu || estaActiva()) return;
    casaEstablecerDificultad(static_cast<Dificultad>(menuSeleccion));
    enMenu=false;
    instruccionesActivas=true;
    volverCasa();
    pantallas->setCurrentIndex(1);
    setFixedSize(960,540);
    vista->setFocus();
    mostrarInstrucciones();
}

// ===== AUDIO =====
using namespace std;

void MainWindow::iniciarAudio()
{
    const array<const char *, Sonido::Total> archivos{{"llave", "alarma", "disparo", "impacto",
        "escudo", "victoria", "derrota", "salto", "camuflaje"}};
    ultimoSonido.fill(-1000);
    reloj.start();
    for (int i = 0; i < Sonido::Total; ++i)
    {
        efectos[i] = new QSoundEffect(this);
        efectos[i]->setObjectName(archivos[i]);
        efectos[i]->setSource(QUrl(QString("qrc:/sonidos/%1.wav").arg(archivos[i])));
    }
    musica = new QMediaPlayer(this);
    salidaMusica = new QAudioOutput(this);
    musica->setAudioOutput(salidaMusica);
    connect(musica, SIGNAL(mediaStatusChanged(QMediaPlayer::MediaStatus)),
        this, SLOT(revisarEstadoMusica(QMediaPlayer::MediaStatus)));
    connect(musica, SIGNAL(errorChanged()), this, SLOT(informarErrorMusica()));
    const QAudioDevice dispositivo = QMediaDevices::defaultAudioOutput();
    qInfo() << "Audio Perry: salida" << dispositivo.description()
            << "| formato preferido" << dispositivo.preferredFormat();
    establecerVolumen(volumen);
    cargarPista(Sonido::Perry);
}

QSoundEffect *MainWindow::obtenerEfecto(int evento) const
{
    return evento >= 0 && evento < Sonido::Total ? efectos[evento] : nullptr;
}

void MainWindow::reproducir(int evento)
{
    QSoundEffect *efecto = obtenerEfecto(evento);
    if (!efecto || !habilitado || pausado || volumen == 0 || efecto->status() != QSoundEffect::Ready)
        return;
    const qint64 ahora = reloj.elapsed();
    if (ahora - ultimoSonido[evento] < 90) return;
    ultimoSonido[evento] = ahora;
    efecto->play();
    emit efectoReproducido(evento);
}

void MainWindow::detenerEfectos()
{
    for (auto *efecto : efectos) efecto->stop();
}

void MainWindow::establecerHabilitado(bool activo)
{
    habilitado = activo;
    if (!activo)
    {
        detenerEfectos();
        musica->pause();
    }
    else actualizarMusica();
}

void MainWindow::establecerPausa(bool pausa)
{
    pausado = pausa;
    if (pausa)
    {
        detenerEfectos();
        musica->pause();
    }
    else actualizarMusica();
}

void MainWindow::establecerVolumen(int porcentaje)
{
    volumen = qBound(0, porcentaje, 100);
    const float nivel = float(volumen) / 100;
    const float ganancia = nivel * nivel;
    for (auto *efecto : efectos) efecto->setVolume(0.75f * ganancia);
    salidaMusica->setVolume(0.36f * ganancia);
}

void MainWindow::cargarPista(int nuevaPista)
{
    const array<const char *, Sonido::TotalPistas> archivos{{
        "sigilo.wav", "accion.wav", "perry.mp3", "popeye.mp3", "victoria_popeye.mp3"}};
    // Reinicia incluso cuando se solicita el mismo archivo.
    musica->stop();
    pista = nuevaPista;
    musicaTerminada = false;
    musica->setLoops(pista == Sonido::VictoriaPopeye ? QMediaPlayer::Once : QMediaPlayer::Infinite);
    const QUrl fuente(QString("qrc:/sonidos/%1").arg(archivos[pista]));
    if (musica->source() != fuente) musica->setSource(fuente);
    musica->setPosition(0);
    actualizarMusica();
    emit musicaIniciada(pista);
}

void MainWindow::establecerMusica(int nuevaPista)
{
    if (nuevaPista < 0 || nuevaPista >= Sonido::VictoriaPopeye) return;
    // Si se elige una opcion antes de acabar el audio unico, espera a que termine.
    if (celebrando)
    {
        pistaPendiente = nuevaPista;
        return;
    }
    if (pista == nuevaPista) return;
    cargarPista(nuevaPista);
}

void MainWindow::reiniciarMusica(int nuevaPista)
{
    if (nuevaPista < 0 || nuevaPista >= Sonido::VictoriaPopeye) return;
    celebrando = false;
    victoriaEmitida = false;
    pistaPendiente = -1;
    detenerEfectos();
    cargarPista(nuevaPista);
}

void MainWindow::reiniciarPerry() { reiniciarMusica(Sonido::Perry); }

void MainWindow::celebrarVictoriaPopeye()
{
    if (victoriaEmitida) return;
    victoriaEmitida = true;
    celebrando = true;
    pistaPendiente = -1;
    detenerEfectos();
    cargarPista(Sonido::VictoriaPopeye);
}

void MainWindow::revisarEstadoMusica(QMediaPlayer::MediaStatus estado)
{
    if (estado != QMediaPlayer::EndOfMedia || !celebrando) return;
    celebrando = false;
    musicaTerminada = true;
    // Si sigue en el dialogo, queda en silencio al terminar el audio unico.
    const int siguiente = pistaPendiente;
    pistaPendiente = -1;
    if (siguiente >= 0) cargarPista(siguiente);
}

void MainWindow::actualizarMusica()
{
    if (habilitado && !pausado && !musicaTerminada
        && musica->playbackState() != QMediaPlayer::PlayingState)
        musica->play();
}

void MainWindow::informarErrorMusica()
{
    if (musica->error() != QMediaPlayer::NoError)
        qWarning() << "Audio Perry:" << musica->source() << musica->errorString();
}

void MainWindow::sonarCamuflaje(bool activo)
{
    if (activo) reproducir(Sonido::Camuflaje);
}

// Silencio entre la victoria y el comienzo de la conversacion.
void MainWindow::detenerMusica()
{
    celebrando = false;
    pistaPendiente = -1;
    musicaTerminada = true;
    musica->stop();
}

// ===== PRESENTACION =====
// ===== Introduccion =====

namespace {
qreal tramo(qreal t, qreal a, qreal b) { return qBound(0.0,(t-a)/(b-a),1.0); }
qreal suave(qreal t, qreal a, qreal b) { qreal u=tramo(t,a,b);return u*u*(3-2*u); }
}
void MainWindow::iniciarIntro()
{
    introduccion->setObjectName("introduccion");
    introduccion->setFocusPolicy(Qt::StrongFocus);
    introLaboratorio=QPixmap(":/imagenes/intro_laboratorio.png");
    introHacienda=QPixmap(":/imagenes/intro_hacienda.png");
    introDoctor=Sprite::cargar(":/imagenes/intro_doof.png",QSize(185,270));
    introDoctorAccion=Sprite::cargar(":/imagenes/intro_doof_accion.png",QSize(185,270));
    // Mismos personajes y atlas del juego, preparados una sola vez.
    const QRect poses[]={QRect(194,916,210,146),QRect(467,914,210,146),QRect(745,895,215,160),QRect(1015,895,220,168)};
    for(int i=0;i<4;++i) {
        introPerry[i]=Sprite::cargar(":/imagenes/perry.png",QSize(208,144),poses[i]);
        introPopeye[i]=Sprite::cargar(":/imagenes/popeye.png",QSize(150,215),QRect(i*543,0,543,724));
        introEscobar[i]=Sprite::cargar(":/imagenes/escobar.png",QSize(155,215),QRect(i*543,0,543,724));
    }
    for(int i=0;i<2;++i)
        introPolicias[i]=Sprite::cargar(":/imagenes/policias.png",QSize(95,155),QRect(97,i*443+17,248,407));
    introTimer=new QTimer(this);introTimer->setInterval(33);introTimer->setObjectName("relojIntroduccion");
    connect(introTimer,SIGNAL(timeout()),this,SLOT(introAnimar()));
    introMusica=new QMediaPlayer(this);introMusica->setObjectName("musicaIntroduccion");
    introSalida=new QAudioOutput(this);introSalida->setVolume(0.55f);introMusica->setAudioOutput(introSalida);
    introMusica->setSource(QUrl("qrc:/sonidos/intro_original.wav"));
    connect(introMusica,SIGNAL(errorChanged()),this,SLOT(errorAudio()));
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState) {
        if (!introActiva) return;
        if (QGuiApplication::applicationState()!=Qt::ApplicationActive) {
            introPausada=true; introTimer->stop(); introMusica->pause();
        } else {
            introPausada=false; introReloj.restart(); introTimer->start(); introMusica->play();
        }
    });
}
void MainWindow::iniciar()
{
    introSegundos=0;introActiva=true;introPausada=false;introTeclaSalto=0;
    introMusica->setPosition(0);introMusica->play();introReloj.start();introTimer->start();introduccion->setFocus();introduccion->update();
}
void MainWindow::terminarIntroduccion()
{
    if(!introActiva)return;
    introActiva=false;introTimer->stop();introMusica->stop();introTeclaSalto=0;
    mostrarMenu();
}
void MainWindow::introAnimar() { avanzar(introReloj.restart()/1000.0); }
void MainWindow::avanzar(qreal dt)
{
    if(!introActiva || introPausada)return;
    introSegundos+=qMax(0.0,dt);
    if(introSegundos>=48) { terminarIntroduccion();return; }
    introduccion->update();
}
void MainWindow::errorAudio()
{
    qWarning()<<"Audio de introduccion:"<<introMusica->errorString();
    // Un dispositivo sin sonido nunca bloquea la cinematica ni el menu.
}
void MainWindow::introKeyPressEvent(QKeyEvent *e)
{
    if(!e->isAutoRepeat()) {
        if(e->key()==Qt::Key_Return || e->key()==Qt::Key_Enter)introTeclaSalto=e->key();
        if(e->key()==Qt::Key_M){introSilenciada=!introSilenciada;introSalida->setMuted(introSilenciada);introduccion->update();}
    }
    e->accept();
}
void MainWindow::introKeyReleaseEvent(QKeyEvent *e)
{
    // Consumir tambien la liberacion evita que el mismo Enter elija un modo.
    if(!e->isAutoRepeat() && introTeclaSalto==e->key() && introTeclaSalto!=0)terminarIntroduccion();
    e->accept();
}
void MainWindow::dibujarActor(QPainter &p,const QPixmap &s,QPointF pies,qreal alto,qreal giro,qreal escala,bool espejo)
{
    if(s.isNull() || escala<=0)return;
    const qreal ancho=alto*s.width()/s.height();
    p.save();p.translate(pies);p.rotate(giro);p.scale(espejo?-escala:escala,escala);
    p.drawPixmap(QRectF(-ancho/2,-alto,ancho,alto),s,QRectF(s.rect()));p.restore();
}
void MainWindow::dibujarPortal(QPainter &p,QPointF centro,qreal escala)
{
    p.save();p.translate(centro);p.scale(escala,escala);
    const qreal tiempoPortal = enCinematicaFinal ? finalCinematicaSegundos : introSegundos;
    QRadialGradient luz(0,0,125);luz.setColorAt(0,QColor("#060b38"));
    luz.setColorAt(.6,QColor("#592be3"));luz.setColorAt(.84,QColor("#67ffe9"));luz.setColorAt(1,QColor(42,255,226,0));
    p.setPen(Qt::NoPen);p.setBrush(luz);p.drawEllipse(QRectF(-95,-125,190,250));
    for(int i=0;i<6;++i){p.setPen(QPen(QColor(140,255,244,190-i*20),2+i%2));
        p.drawArc(QRectF(-75+i*8,-108+i*12,150-i*16,216-i*24),int(tiempoPortal*150+i*55)*16,235*16);}
    for(int i=0;i<18;++i){qreal a=i*2*M_PI/18+tiempoPortal*2;
        p.setBrush(QColor("#b6fff0"));p.drawEllipse(QPointF(qCos(a)*84,qSin(a)*118),2.5,2.5);}
    p.restore();
}
void MainWindow::dibujarLaboratorio(QPainter &p)
{
    const qreal t=introSegundos;
    p.drawPixmap(QRectF(0,42,960,540),introLaboratorio,QRectF(introLaboratorio.rect()));
    qreal px=205,py=495,dx=570,dy=492,giro=0,pgiro=0,escala=1;
    int pose=0;
    if(t<2)px=-80+285*suave(t,0,2);
    else if(t<10){py-=qSin(t*4)*2;giro=qSin(t*2)*2;}
    else if(t<13){qreal u=tramo(t,10,13);px=205+75*u+220*qSin(u*M_PI);py-=105*qSin(u*M_PI);pose=2;giro=20*qSin(u*M_PI);}
    else if(t<16){px=280;giro=-8+qSin(t*6)*5;}
    else if(t<19){qreal u=tramo(t,16,19);px=280+265*suave(t,16,17.4)-170*suave(t,17.4,19);
        py-=145*qSin(u*M_PI);pose=2;pgiro=-30*qSin(u*M_PI);dx=570+240*suave(t,17.1,19);giro=35*suave(t,17.1,19);}
    else if(t<22){px=375;dx=810;giro=22;}
    else if(t<27){qreal u=suave(t,22,26.7);px=375+410*u;py=495-180*u;escala=1-u;pgiro=720*u;pose=3;dx=590+220*(1-suave(t,22,24));giro=-15;}
    else {escala=0;dx=590;giro=-10;}
    if(t>19)dibujarPortal(p,QPointF(787,278),suave(t,19,20));
    // Sombras mantienen los pies en el escenario durante el combate.
    p.setPen(Qt::NoPen);p.setBrush(QColor(0,0,0,65));
    p.drawEllipse(QRectF(dx-48,485,96,12));if(escala>.1)p.drawEllipse(QRectF(px-43,490,86,10));
    dibujarActor(p,t<17.1?introDoctorAccion:introDoctor,QPointF(dx,dy),270,giro,1,t<17.1);
    dibujarActor(p,introPerry[pose==0?int(t*5)%2:pose==2?3:2],QPointF(px,py),110,pgiro,escala,false);
    // Destello de choque y boton pulsado: el portal se abre por accidente.
    for(qreal golpe:{11.5,17.4,19.0})if(qAbs(t-golpe)<.22){
        QPointF c=golpe==19?QPointF(890,337):QPointF(550,385);
        p.setPen(QPen(QColor("#fff38b"),5));
        for(int i=0;i<8;++i){qreal a=i*M_PI/4;p.drawLine(c+QPointF(qCos(a),qSin(a))*18,c+QPointF(qCos(a),qSin(a))*42);}
    }
    if(t>19 && t<22){p.setPen(QPen(QColor("#ffdf59"),3));
        for(int i=0;i<5;++i){qreal y=230+i*32;p.drawLine(QPointF(900,y),QPointF(920+qSin(t*30+i)*10,y-12));}}
}
void MainWindow::dibujarHacienda(QPainter &p)
{
    const qreal t=introSegundos;
    p.drawPixmap(QRectF(0,42,960,540),introHacienda,QRectF(introHacienda.rect()));
    const qreal paso=suave(t,41,46);
    qreal px=350-245*paso,py=498-40*paso;
    if(t<33){qreal u=suave(t,30,33);py=230+268*u;dibujarPortal(p,QPointF(350,240),(1-u)*.8);}
    p.setPen(Qt::NoPen);p.setBrush(QColor(0,0,0,55));
    p.drawEllipse(QRectF(660,486,90,12));p.drawEllipse(QRectF(773,486,100,12));
    dibujarActor(p,introPopeye[0],QPointF(700,490),190);
    dibujarActor(p,introEscobar[0],QPointF(825,490),195, t>33&&t<41?qSin(t*4)*1.2:0);
    if(t>42 && t<46.3){
        p.setPen(Qt::NoPen);p.setBrush(QColor("#24170f"));p.drawRect(QRectF(64,339,67,119));
    }
    if(t<46.3){
        p.save();p.setOpacity(1-tramo(t,45.5,46.3));
        qreal u=suave(t,37,41);
        dibujarActor(p,introPolicias[int(t*6)%2],QPointF(500-80*u-245*paso,505-45*paso),163);
        dibujarActor(p,introPolicias[int(t*6+1)%2],QPointF(210+60*u-245*paso,505-45*paso),163,0,1,true);
        dibujarActor(p,introPerry[int(t*5)%2],QPointF(px,py-(t>41?qAbs(qSin(t*9))*5:0)),99,0,1,t>=41);
        p.restore();
    }
    dibujarActor(p,introPolicias[0],QPointF(590,482),145);
    dibujarActor(p,introPolicias[1],QPointF(920,498),150);
    if(t>46.3){
        p.setPen(QPen(QColor("#ffed9c"),3));p.drawLine(QPointF(77,337),QPointF(61,326));
        p.drawLine(QPointF(126,337),QPointF(141,325));
    }
}
void MainWindow::dibujarSubtitulo(QPainter &p)
{
    struct Frase { qreal desde,hasta; const char *nombre; const char *texto; };
    static const Frase frases[]={
        {2,6,"DOOFENSHMIRTZ","¡Perry! Llegas justo a tiempo para admirar mi... ¡Desubicador-inador!"},
        {6,10,"DOOFENSHMIRTZ","Te enviará tan lejos que necesitarás dos mapas... ¡y un transbordo!"},
        {13,16,"DOOFENSHMIRTZ","¡Oye! ¡Los golpes después de la explicación!"},
        {19,23,"DOOFENSHMIRTZ","Ese botón no era... ¡Ay, no! ¡Olvidé elegir el destino!"},
        {24,28,"DOOFENSHMIRTZ","¡Perry! ¡La garantía no cubre viajes interdimensionales!"},
        {33,37,"PABLO ESCOBAR","¿Y este animal de dónde salió?"},
        {37,41.5,"PABLO ESCOBAR","Popeye, que lo encierren en la casa. Y pongan guardias."},
        {41.5,46.3,"PABLO ESCOBAR","Ya con el portal que se abrió en mi casa tengo suficiente."}
    };
    for(const auto &f:frases)if(introSegundos>=f.desde && introSegundos<f.hasta){
        p.setPen(Qt::NoPen);p.setBrush(QColor(5,13,24,238));p.drawRoundedRect(QRectF(44,548,872,96),14,14);
        QFont font("Arial");font.setPixelSize(15);font.setBold(true);p.setFont(font);p.setPen(QColor("#ffdc6c"));
        p.drawText(QRectF(64,557,830,20),Qt::AlignLeft,QString::fromUtf8(f.nombre));
        font.setPixelSize(22);p.setFont(font);p.setPen(Qt::white);
        p.drawText(QRectF(64,583,830,54),Qt::AlignLeft|Qt::AlignVCenter|Qt::TextWordWrap,QString::fromUtf8(f.texto));
    }
}
void MainWindow::introPaintEvent(QPaintEvent *)
{
    QPainter p(introduccion);p.fillRect(introduccion->rect(),QColor("#060d18"));
    p.scale(introduccion->width()/960.0,introduccion->height()/660.0);p.setRenderHint(QPainter::Antialiasing);p.setRenderHint(QPainter::SmoothPixmapTransform);
    if(introSegundos<28)dibujarLaboratorio(p);
    else if(introSegundos<30){
        p.fillRect(QRectF(0,42,960,540),QColor("#090b31"));
        for(int i=9;i>=0;--i)dibujarPortal(p,QPointF(480,300),.25+i*.28+qSin(introSegundos*4)*.08);
        dibujarActor(p,introPerry[2],QPointF(480,365),100,introSegundos*160,.8);
    } else dibujarHacienda(p);
    QFont font("Arial");font.setPixelSize(14);font.setBold(true);p.setFont(font);p.setPen(QColor("#8ae8e0"));
    p.drawText(QRectF(24,8,520,25),Qt::AlignVCenter,introSegundos<30?"DANVILLE  /  LABORATORIO DOOFENSHMIRTZ":"COLOMBIA  /  HACIENDA NÁPOLES");
    p.setPen(QColor("#f8e7aa"));p.drawText(QRectF(535,8,400,25),Qt::AlignRight|Qt::AlignVCenter,introSilenciada?"M: SONIDO APAGADO    ·    ENTER: SALTAR":"M: SILENCIAR    ·    ENTER: SALTAR");
    dibujarSubtitulo(p);
    if(introSegundos>=46.3 && introSegundos<48){font.setPixelSize(23);p.setFont(font);p.setPen(QColor("#ffdf72"));
        p.drawText(QRectF(80,585,800,50),Qt::AlignCenter,"ATRAPA A PABLO ESCOBAR Y LLEGA AL PORTAL");}
    qreal negro=introSegundos<.7?1-tramo(introSegundos,0,.7):introSegundos>47?tramo(introSegundos,47,48):0;
    if(negro>0)p.fillRect(QRectF(0,0,960,660),QColor(0,0,0,int(negro*255)));
    p.fillRect(QRectF(0,656,960*tramo(introSegundos,0,48),4),QColor("#42dbc5"));
}

// ===== CINEMATICA FINAL (8.5 s) =====

void MainWindow::iniciarCinematicaFinal()
{
    if (!finalCinematica || !finalCinematicaTimer)
        return;

    temporizador->stop();
    limpiarTeclado();
    pausaUsuario = false;
    instruccionesActivas = false;
    enMenu = false;
    enCinematicaFinal = true;
    finalMenuVisible = false;
    finalMenuSeleccion = 0;
    finalMenuConfirmacion = false;
    finalCinematicaSegundos = 0;
    finalCinematicaReloj.start();

    detenerMusica();
    setFixedSize(960, 660);
    pantallas->setCurrentWidget(finalCinematica);
    finalCinematica->setFocus();
    finalCinematica->update();
    setWindowTitle("Perry: Operacion Medellin - Regreso a casa");
    finalCinematicaTimer->start();
}

void MainWindow::ejecutarOpcionFinal()
{
    if (!enCinematicaFinal || !finalMenuVisible)
        return;

    if (finalMenuSeleccion == 0) {
        if (finalCinematicaTimer)
            finalCinematicaTimer->stop();
        enCinematicaFinal = false;
        mostrarMenu();
    } else {
        qApp->quit();
    }
}

void MainWindow::pintarCinematicaFinal(QPaintEvent*)
{
    if (!finalCinematica)
        return;

    QPainter p(finalCinematica);
    p.fillRect(finalCinematica->rect(), QColor("#060d18"));
    p.scale(finalCinematica->width() / 960.0, finalCinematica->height() / 660.0);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    if (!introLaboratorio.isNull())
        p.drawPixmap(QRectF(0, 42, 960, 540), introLaboratorio, QRectF(introLaboratorio.rect()));
    else
        p.fillRect(QRectF(0, 42, 960, 540), QColor("#18323b"));

    p.fillRect(QRectF(0, 42, 960, 540), QColor(3, 12, 22, 35));

    const qreal t = finalCinematicaSegundos;
    const qreal escalaPortal = 0.30 + 0.70 * suave(t, 0.0, 1.2);
    dibujarPortal(p, QPointF(787, 278), escalaPortal);

    // Sombras y personajes: se reutilizan los mismos sprites de la introduccion.
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 65));
    p.drawEllipse(QRectF(520, 485, 105, 13));

    const bool doctorAsombrado = t >= 2.35 && t < 7.6;
    const qreal giroDoctor = doctorAsombrado ? qSin(t * 7.0) * 2.0 : 0.0;
    dibujarActor(p, doctorAsombrado ? introDoctorAccion : introDoctor,
                 QPointF(590, 492), 270, giroDoctor, 1.0, doctorAsombrado);

    if (t >= 1.10) {
        const qreal salida = suave(t, 1.10, 2.85);
        const qreal px = 787 - 37 * salida;
        const qreal rebote = t < 2.85
            ? 159 * (1 - salida) + 11 * qSin(tramo(t, 1.10, 2.85) * M_PI)
            : (t < 4.6 ? qAbs(qSin((t - 2.85) * 12.0)) * 2.0 : 0.0);
        qreal giroPerry = t < 2.85 ? -9 * (1 - salida) : 0.0;
        if (t >= 4.05 && t < 4.55)
            giroPerry = 7 * qSin((t - 4.05) * M_PI / 0.5);
        const QPixmap& spritePerry =
            (t < 2.85 || (t >= 4.05 && t < 4.55)) ? introPerry[3] : introPerry[2];
        p.setBrush(QColor(0, 0, 0, 60));
        p.drawEllipse(QRectF(px - 40, 486, 80, 10));
        dibujarActor(p, spritePerry, QPointF(px, 492 - rebote), 110, giroPerry, 0.35 + 0.65 * salida, false);
    }

    QFont encabezado("Arial", 14, QFont::Bold);
    p.setFont(encabezado);
    p.setPen(QColor("#8ae8e0"));
    p.drawText(QRectF(24, 8, 520, 25), Qt::AlignVCenter,
               "DANVILLE  /  LABORATORIO DOOFENSHMIRTZ");
    p.setPen(QColor("#f8e7aa"));
    p.drawText(QRectF(535, 8, 400, 25), Qt::AlignRight | Qt::AlignVCenter,
               "REGRESO A CASA");

    const auto dibujarDialogo = [&p](const QString& mensaje) {
        p.setPen(QPen(QColor("#42dbc5"), 2));
        p.setBrush(QColor(5, 13, 24, 238));
        p.drawRoundedRect(QRectF(44, 548, 872, 96), 14, 14);

        QFont nombre("Arial", 15, QFont::Bold);
        p.setFont(nombre);
        p.setPen(QColor("#ffdc6c"));
        p.drawText(QRectF(64, 556, 830, 20), Qt::AlignLeft, "DOOFENSHMIRTZ");

        QFont texto("Arial", 18, QFont::Bold);
        p.setFont(texto);
        p.setPen(Qt::white);
        p.drawText(QRectF(64, 578, 830, 58),
                   Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, mensaje);
    };

    if (t >= 1.4 && t < 4.35) {
        dibujarDialogo(QString::fromUtf8(
            "¡¿Perry el Ornitorrinco?! ¡¿Cómo llegaste hasta aquí? "
            "¡Se supone que ese portal solo conectaba con otra dimensión!"));
    } else if (t >= 4.55 && t < 7.6) {
        dibujarDialogo(QString::fromUtf8(
            "¡Oh, no! ¡Otra vez tú! ¡Justo cuando pensaba que había terminado "
            "con mis problemas interdimensionales!"));
    }

    if (finalMenuVisible) {
        p.fillRect(QRectF(0, 42, 960, 540), QColor(0, 0, 0, 165));
        p.setPen(QPen(QColor("#4cc9c9"), 2));
        p.setBrush(QColor(15, 28, 37, 245));
        p.drawRoundedRect(QRectF(205, 170, 550, 365), 24, 24);

        QFont titulo("Arial", 31, QFont::Black);
        p.setFont(titulo);
        p.setPen(QColor("#ffdf72"));
        p.drawText(QRectF(235, 205, 490, 55), Qt::AlignCenter, "¡MISIÓN COMPLETADA!");

        const QString opciones[] = {"VOLVER A JUGAR", "SALIR DEL JUEGO"};
        for (int i = 0; i < 2; ++i) {
            const bool seleccionado = i == finalMenuSeleccion;
            const QRectF boton(270, 290 + i * 82, 420, 68);
            p.setPen(QPen(seleccionado ? QColor("#fff5ba") : QColor("#3b899a"),
                          seleccionado ? 3 : 2));
            p.setBrush(seleccionado ? QColor("#ffd447") : QColor("#174b61"));
            p.drawRoundedRect(boton, 15, 15);

            QFont opcion("Arial", 23, QFont::Bold);
            p.setFont(opcion);
            p.setPen(seleccionado ? QColor("#102e42") : QColor(Qt::white));
            p.drawText(boton, Qt::AlignCenter, opciones[i]);
        }

        QFont ayuda("Arial", 17, QFont::Bold);
        p.setFont(ayuda);
        p.setPen(QColor("#d4fff1"));
        p.drawText(QRectF(245, 475, 470, 35), Qt::AlignCenter,
                   "↑  ↓  ELEGIR     •     ENTER  CONFIRMAR");
    }
}


// ===== Menu =====

using namespace std;

void MainWindow::iniciarMenu()
{
    menu->setObjectName("menuModos");
    prepararFondo();
    prepararTitulo();

}

void MainWindow::prepararFondo()
{
    // Composicion estatica calculada una vez. Se reutilizan los PNG del juego.
    menuFondo = QPixmap(960, 660);
    menuFondo.fill(QColor("#112c35"));
    QPainter p(&menuFondo);
    p.drawPixmap(0, 0, Sprite::cargar(":/imagenes/panorama_hacienda.png", QSize(960, 660)));
    p.fillRect(menuFondo.rect(), QColor(4, 26, 39, 64));

    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(104, 239, 207, 210), 2));
    p.setBrush(QColor(9, 29, 44, 244));
    p.drawRoundedRect(QRectF(248, 203, 464, 357), 24, 24);
}

void MainWindow::prepararTitulo()
{
    menuTitulo = QPixmap(600, 182);
    menuTitulo.fill(Qt::transparent);
    QPainter p(&menuTitulo);
    p.setRenderHint(QPainter::Antialiasing);
    QFont letra("Impact", 78, QFont::Black);
    letra.setStyleHint(QFont::SansSerif);
    letra.setItalic(true);
    letra.setPixelSize(106);
    QPainterPath texto;
    texto.addText(0, 110, letra, "PERRY");
    QRectF limites = texto.boundingRect();
    p.translate(300 - limites.center().x(), 0);
    p.translate(5, 9);
    p.fillPath(texto, QColor("#072637"));
    p.translate(-5, -9);
    QLinearGradient color(0, 30, 0, 115);
    color.setColorAt(0, QColor("#fff48a"));
    color.setColorAt(0.5, QColor("#ffcc48"));
    color.setColorAt(1, QColor("#ff873d"));
    p.setPen(QPen(QColor("#072637"), 9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(color);
    p.drawPath(texto);
    p.resetTransform();
    p.setFont(QFont("Arial", 19, QFont::Black));
    p.setPen(QColor("#082a38"));
    p.drawText(QRect(2, 134, 600, 40), Qt::AlignCenter, "OPERACIÓN MEDELLÍN");
    p.setPen(QColor("#edfff4"));
    p.drawText(QRect(0, 131, 600, 40), Qt::AlignCenter, "OPERACIÓN MEDELLÍN");
}

void MainWindow::menuPaintEvent(QPaintEvent*)
{
    QPainter p(menu);
    p.scale(menu->width() / 960.0, menu->height() / 660.0);
    p.drawPixmap(0, 0, menuFondo);
    p.drawPixmap(QPointF(180, 9), menuTitulo);
    p.setRenderHint(QPainter::Antialiasing);
    QFont f("Arial"); f.setBold(true); f.setPixelSize(21); p.setFont(f);
    p.setPen(QColor("#ffe477")); p.drawText(QRectF(265,217,430,34),Qt::AlignCenter,"ELIGE TU DESAFÍO");
    const QString opciones[]={"FÁCIL","NORMAL","DIFÍCIL"};
    for(int i=0;i<3;++i) {
        const bool elegido=i==menuSeleccion;
        const QRectF r(280,260+i*78,400,68);
        p.setPen(QPen(elegido?QColor("#fff5ba"):QColor("#3b899a"),elegido?3:2));
        p.setBrush(elegido?QColor("#ffd447"):QColor("#174b61"));
        p.drawRoundedRect(r,16,16);
        f.setPixelSize(34); p.setFont(f); p.setPen(elegido?QColor("#102e42"):QColor(Qt::white));
        p.drawText(r,Qt::AlignCenter,opciones[i]);
    }
    f.setPixelSize(17); p.setFont(f); p.setPen(QColor("#d4fff1"));
    p.drawText(QRectF(260,505,440,40),Qt::AlignCenter,"↑ ↓  ELEGIR     •     ENTER  CONFIRMAR");
}

// ===== HUD =====
void MainWindow::prepararHUD()
{
    // La silueta se prepara una sola vez y se reutiliza para cada vida.
    corazon.moveTo(11, 21);
    corazon.cubicTo(8, 17, 0, 12, 0, 6);
    corazon.cubicTo(0, -1, 8, -2, 11, 4);
    corazon.cubicTo(14, -2, 22, -1, 22, 6);
    corazon.cubicTo(22, 12, 14, 17, 11, 21);
    corazon.closeSubpath();
    hud = new QLabel(vista->parentWidget());
    hud->setAttribute(Qt::WA_TransparentForMouseEvents);
    hud->setStyleSheet("background:transparent;");
    hud->show();
}
void MainWindow::mostrarEstado(int vidasPerry, int vidasPopeye, int metros)
{
    hudPerry=qMax(0,vidasPerry); hudPopeye=vidasPopeye; hudDistancia=metros;
    const bool casa=!enCarretera && !enHacienda && !enEntrada && !enArena && !enDesenlace;
    QString firma=QString("%1|%2|%3|%4|%5|%6|%7|%8|%9")
        .arg(hudPerry).arg(hudPopeye).arg(hudDistancia).arg(pausaUsuario).arg(instruccionesActivas)
        .arg(mensajeContextual()).arg(vista->viewport()->width()).arg(vista->viewport()->height())
        .arg(instruccionesEtapa());
    if(casa) firma+=QString("|%1|%2|%3|%4|%5|%6")
        .arg(casaLlavesRecogidas).arg(casaJugador->camuflajesRestantes())
        .arg(qCeil(casaJugador->segundosCamuflaje())).arg(casaAlarma)
        .arg(qCeil(casaTiempoRestante)).arg(casaLlaveEnProceso<0 ? -1 : qBound(0,int(100*casaTiempoRecogida/ConfiguracionCasa::tiempoRecogerLlave),100));
    if(enEntrada) {
        int activos=0; for(int i=0;i<entradaCantidadGuardias;++i) if(entradaGuardias[i]->estaActivo()) ++activos;
        firma+=QString("|%1|%2|%3").arg(int(entradaEstado)).arg(qCeil(entradaSorpresa*10)).arg(activos);
    }
    if(enCarretera) firma+=QString("|%1|%2").arg(qCeil(carreteraRecarga)).arg(qCeil(carreteraTiempoEscudo));
    if(enArena) firma+=QString("|%1|%2|%3|%4").arg(qCeil(arenaRecargaEscudo)).arg(qCeil(arenaTiempoEscudo)).arg(qCeil(arenaRecargaAgilidad)).arg(qCeil(arenaTiempoAgilidad));
    if(enDesenlace) firma+=QString("|%1|%2").arg(qCeil(finalRecargaEscudo)).arg(qCeil(finalTiempoEscudo));
    hud->setGeometry(QRect(vista->viewport()->mapTo(vista->parentWidget(), QPoint(0,0)), vista->viewport()->size()));
    hud->raise();
    if(firma==firmaHUD) return;
    firmaHUD=firma;
    QPixmap imagen(vista->viewport()->size());
    imagen.fill(Qt::transparent);
    { QPainter p(&imagen); dibujarHUD(&p); }
    hud->setPixmap(imagen);
}
void MainWindow::dibujarVidas(QPainter *p, const QString &nombre, int cantidad, qreal x)
{
    const qreal anchoNombre = nombre == "POPEYE:" ? 105 : 90;
    p->setPen(Qt::NoPen);
    p->setBrush(QColor(12, 22, 30, 195));
    p->drawRoundedRect(QRectF(x, 12, anchoNombre + qMax(1, cantidad)*26 + 14, 42), 9, 9);
    p->setPen(Qt::white);
    QFont letra("Arial"); letra.setPixelSize(20); letra.setBold(true); p->setFont(letra);
    p->drawText(QRectF(x+10, 12, anchoNombre, 42), Qt::AlignVCenter, nombre);
    for (int i=0; i<cantidad; ++i) {
        p->save(); p->translate(x+anchoNombre+i*26, 23);
        p->setPen(QPen(QColor("#7b1024"), 1.5)); p->setBrush(QColor("#ff2948"));
        p->drawPath(corazon);
        p->setPen(QPen(QColor("#ff9aaa"), 2)); p->drawLine(4,5,6,3);
        p->restore();
    }
}
void MainWindow::mostrarInstrucciones()
{
    instruccionesActivas=true;
    limpiarTeclado(); temporizador->stop(); establecerPausa(true);
    actualizarMarcador();
}
void MainWindow::reanudarSiListo()
{
    limpiarTeclado();
    if (!pausaUsuario && !instruccionesActivas && !enMenu) {
        tiempo.restart(); temporizador->start(); establecerPausa(false);
    }
    actualizarMarcador(); actualizarTitulo();
}
QString MainWindow::instruccionesEtapa() const
{
    if(enDesenlace) return QString();
    if(enArena) return "COMBATE CONTRA POPEYE\nA/D: mover · W: saltar · Clic: disparar\nEnter: golpe · E: escudo · Q: agilidad";
    if(enEntrada) return "ENTRADA VIGILADA\nA/D: mover · W: saltar · C: transformarse\nEnter en el aire: patada a la cabeza. Vence a todos los guardias.";
    if(enHacienda) return "RÍO Y LIANAS\nA/D: mover · W: saltar\nMantén ESPACIO para agarrarte. Suelta la tecla y púlsala otra vez para saltar de la liana.";
    if(enCarretera) return "PERSECUCIÓN\nA/D: conducir · E: escudo\nEsquiva obstáculos y alcanza los 1200 metros.";
    const QString cam=casaDificultad==Dificultad::Facil ? "C: camuflaje ilimitado" : casaDificultad==Dificultad::Normal ? "C: camuflaje (2 usos)" : "Sin camuflaje en difícil";
    return "NIVEL 1 — ESCAPA DE LA CASA\nW A S D: mover · "+cam+"\nRecoge 2 llaves: una abre la puerta y otra permite escapar en el auto.\nPermanece quieto y con sombrero durante 1,2 s.\nAl recoger ambas, tienes 30 segundos para llegar a la puerta.";
}
QString MainWindow::mensajeContextual() const
{
    if(enDesenlace) return QString(); // El diálogo ya tiene su propio panel.
    if(enArena && arenaEstado==Victoria) return "¡Popeye vencido!";
    if(enEntrada && entradaEstado==Sorpresa) return QString("¡GUARDIAS SORPRENDIDOS!  %1 s").arg(entradaSorpresa,0,'f',1);
    if(enCarretera && carreteraEstado==Llegada) return "¡Llegaste a la Hacienda Nápoles!\n[ENTER] Continuar al nivel 2";
    if(!enCarretera && !enHacienda && !enEntrada && !enArena && casaEstado==Reiniciando) return motivoDerrotaCasa+"\nVolviendo al inicio...";
    return QString();
}
void MainWindow::dibujarHUD(QPainter *p)
{
    p->save(); p->setRenderHint(QPainter::Antialiasing);
    const qreal w=vista->viewport()->width(), h=vista->viewport()->height();
    p->scale(w/960.0,h/540.0);
    auto panel=[&](QRectF r,const QColor &color=QColor(12,22,30,225)) {
        p->setPen(Qt::NoPen); p->setBrush(color); p->drawRoundedRect(r,9,9);
    };
    auto texto=[&](QRectF r,const QString &s,int tam,const QColor &color=QColor(Qt::white),int al=Qt::AlignCenter) {
        QFont f("Arial"); f.setPixelSize(tam); f.setBold(true); p->setFont(f); p->setPen(color);
        p->drawText(r,al,s);
    };
    auto progreso=[&](QRectF r,qreal fraccion,QColor color) {
        panel(r,QColor("#39464f"));
        if(fraccion>0) panel(QRectF(r.x(),r.y(),r.width()*qBound(qreal(0),fraccion,qreal(1)),r.height()),color);
    };
    const QColor oro("#ffdc6c");
    dibujarVidas(p,"PERRY:",hudPerry,12);
    if(hudPopeye>=0) dibujarVidas(p,"POPEYE:",hudPopeye,960-12-105-qMax(1,hudPopeye)*26-14);
    const QRectF pausaRect(820,hudPopeye>=0 ? 60 : 12,128,32);
    panel(pausaRect); texto(pausaRect,"P  PAUSAR",16);
    const bool casa=!enCarretera && !enHacienda && !enEntrada && !enArena && !enDesenlace;
    if(casa) {
        panel(QRectF(160,12,118,42));
        p->setBrush(Qt::NoBrush); p->setPen(QPen(oro,3)); p->drawEllipse(QPointF(178,28),6,6);
        p->drawLine(QPointF(183,33),QPointF(194,44)); p->drawLine(QPointF(190,40),QPointF(195,35));
        texto(QRectF(200,12,70,42),QString("%1/2").arg(casaLlavesRecogidas),22,oro);
        panel(QRectF(286,12,220,42));
        const QString cam=casaDificultad==Dificultad::Facil ? QString::fromUtf8("∞") : casaDificultad==Dificultad::Dificil ? "0/0" : QString("%1/2").arg(casaJugador->camuflajesRestantes());
        texto(QRectF(292,12,208,42),"Camuflajes  "+cam,19);
        if(casaJugador->estaCamuflado()) {
            panel(QRectF(286,60,220,32)); texto(QRectF(286,60,220,32),QString("Activo: %1 s").arg(qCeil(casaJugador->segundosCamuflaje())),17,oro);
        }
        if(casaAlarma) {
            panel(QRectF(520,12,270,72),QColor(112,22,32,240));
            texto(QRectF(520,15,270,42),QString("ALARMA  %1 s").arg(qCeil(casaTiempoRestante)),28);
            progreso(QRectF(535,62,240,10),casaTiempoRestante/ConfiguracionCasa::duracionAlarma,QColor("#ff5968"));
            if(casaTiempoRestante>0) { panel(QRectF(520,92,270,32)); texto(QRectF(520,92,270,32),"¡SAL POR LA PUERTA VERDE!",16); }
        }
        if(casaLlaveEnProceso>=0 && casaEstado==EnJuego) {
            const qreal f=qBound(qreal(0),casaTiempoRecogida/ConfiguracionCasa::tiempoRecogerLlave,qreal(1));
            panel(QRectF(295,430,370,88)); texto(QRectF(305,436,350,45),QString("RECOLECTANDO  %1% ").arg(int(100*f)),26,oro);
            progreso(QRectF(315,490,330,12),f,oro);
        }
    }
    if(hudDistancia>=0) {
        panel(QRectF(12,62,300,42)); texto(QRectF(12,62,300,42),QString("%1 / 1200 m").arg(hudDistancia),26);
    }
    auto habilidad=[&](QRectF r,QString nombre,qreal activo,qreal recarga){
        panel(r); texto(r,nombre+(activo>0 ? " ACTIVO" : recarga>0 ? QString(" %1 s").arg(qCeil(recarga)) : " LISTO"),17);
    };
    if(enEntrada) {
        int activos=0; for(int i=0;i<entradaCantidadGuardias;++i) if(entradaGuardias[i]->estaActivo()) ++activos;
        panel(QRectF(285,12,230,42)); texto(QRectF(285,12,230,42),QString("GUARDIAS  %1/%2").arg(entradaCantidadGuardias-activos).arg(entradaCantidadGuardias),20);
    }
    if(enCarretera && carreteraEstado==Conduciendo) habilidad(QRectF(330,12,230,42),"E ESCUDO",carreteraTiempoEscudo,carreteraRecarga);
    if(enArena && arenaEstado==EnJuego) {
        habilidad(QRectF(12,60,200,35),"E ESCUDO",arenaTiempoEscudo,arenaRecargaEscudo);
        habilidad(QRectF(220,60,220,35),"Q AGILIDAD",arenaTiempoAgilidad,arenaRecargaAgilidad);
    }
    if(enDesenlace && finalEstado==Combate) habilidad(QRectF(12,60,200,35),"E ESCUDO",finalTiempoEscudo,finalRecargaEscudo);
    const QString aviso=mensajeContextual();
    if(!aviso.isEmpty()) {
        const bool derrota=casa && casaEstado==Reiniciando;
        const bool centrado=derrota || (enArena && arenaEstado==Victoria);
        panel(QRectF(100,centrado?205:430,760,centrado?115:94),derrota?QColor(90,20,30,245):QColor(12,22,30,240));
        texto(QRectF(112,centrado?210:433,736,centrado?105:86),aviso,26,oro,Qt::AlignCenter|Qt::TextWordWrap);
    }
    if(pausaUsuario || instruccionesActivas) {
        p->fillRect(QRectF(0,0,960,540),QColor(0,0,0,155));
        panel(QRectF(100,100,760,340),QColor(12,22,30,250));
        if(pausaUsuario) {
            texto(QRectF(120,130,720,75),"JUEGO PAUSADO",42,oro);
            texto(QRectF(120,230,720,65),"[S] Continuar partida",28);
            texto(QRectF(120,305,720,65),"[N] Salir al menú principal",28);
        } else {
            const QString instrucciones=instruccionesEtapa();
            const int salto=instrucciones.indexOf('\n');
            texto(QRectF(115,120,730,68),instrucciones.left(salto),30,oro);
            texto(QRectF(135,195,690,160),instrucciones.mid(salto+1)+"\nP: pausar",23,Qt::white,Qt::AlignCenter|Qt::TextWordWrap);
            panel(QRectF(240,365,480,50),QColor("#ffd65c"));
            texto(QRectF(240,365,480,50),"[ENTER] COMENZAR",25,QColor("#14222e"));
        }
    }
    p->restore();
}

// ===== ETAPAS =====
// ===== CASA VIGILADA =====

using namespace std;

namespace
{
qreal distanciaCuadrada(const QPointF& a, const QPointF& b)
{
    const QPointF d = a - b;
    return d.x() * d.x() + d.y() * d.y();
}

// Recorte de un segmento contra un rectangulo. t va de 0 a 1.
// Se reutiliza para paredes opacas, rayos de vision y rutas transitables.
bool cortaRectangulo(const QPointF& a, const QPointF& b, const QRectF& r, qreal* entrada = nullptr)
{
    qreal minimo = 0.0;
    qreal maximo = 1.0;
    const QPointF d = b - a;
    const qreal inicios[2] = { a.x(), a.y() };
    const qreal cambios[2] = { d.x(), d.y() };
    const qreal bajos[2] = { r.left(), r.top() };
    const qreal altos[2] = { r.right(), r.bottom() };

    for (int eje = 0; eje < 2; ++eje)
    {
        if (qAbs(cambios[eje]) < 1.0e-9)
        {
            if (inicios[eje] < bajos[eje] || inicios[eje] > altos[eje])
            {
                return false;
            }
        }
        else
        {
            qreal primero = (bajos[eje] - inicios[eje]) / cambios[eje];
            qreal segundo = (altos[eje] - inicios[eje]) / cambios[eje];
            if (primero > segundo)
            {
                swap(primero, segundo);
            }
            minimo = qMax(minimo, primero);
            maximo = qMin(maximo, segundo);
            if (minimo > maximo)
            {
                return false;
            }
        }
    }
    if (entrada)
    {
        *entrada = minimo;
    }
    return true;
}
}

void MainWindow::iniciarCasa()
{
    // Geometria usada una sola vez para construir la escena original.
    const QList<QRectF> paredes { // Seis habitaciones. Puertas de 100 px: cabe el cuerpo completo.
        QRectF(0, 0, 1440, 20), QRectF(0, 780, 1440, 20), QRectF(0, 20, 20, 760), QRectF(1420, 20, 20, 760),
        QRectF(460, 20, 20, 240), QRectF(460, 360, 20, 260), QRectF(460, 720, 20, 60),
        QRectF(940, 20, 20, 120), QRectF(940, 240, 20, 380), QRectF(940, 720, 20, 60),
        QRectF(20, 400, 120, 20), QRectF(240, 400, 420, 20), QRectF(760, 400, 420, 20),
        QRectF(1280, 400, 140, 20),
        // Muebles opacos: se usan en colisiones, vision y navegacion.
        QRectF(260, 100, 120, 100), QRectF(60, 520, 100, 60), QRectF(300, 600, 80, 100),
        QRectF(620, 100, 160, 80), QRectF(580, 520, 120, 80), QRectF(800, 640, 60, 80),
        QRectF(1100, 160, 80, 120), QRectF(1040, 520, 100, 80), QRectF(1260, 580, 80, 80)
    };
    casaObstaculos.reserve(paredes.size());
    escena->setSceneRect(0, 0, ConfiguracionCasa::ancho, ConfiguracionCasa::alto);
    escena->setBackgroundBrush(QBrush(QColor(35, 40, 45)));

    const QStringList nombres
        = { "DORMITORIO", "SALA", "OFICINA / AUTO", "BODEGA / CASA", "COMEDOR", "GARAJE" };
    // Una celda por habitacion. Las texturas se preparan al construir la escena.
    const QString rutaPisos = ":/imagenes/pisos_casa.png";
    const QSize hojaPisos = QImageReader(rutaPisos).size();
    const int anchoCelda = hojaPisos.width() / 3;
    const int altoCelda = hojaPisos.height() / 2;
    for (int i = 0; i < 6; ++i)
    {
        const int columna = i % 3;
        const int fila = i / 3;
        auto* suelo = escena->addPixmap(Sprite::cargar(rutaPisos, QSize(480, 400),
            QRect(columna * anchoCelda, fila * altoCelda, anchoCelda, altoCelda)));
        suelo->setPos(columna * 480, fila * 400);
        suelo->setZValue(-5);
        suelo->setAcceptedMouseButtons(Qt::NoButton);
        auto* nombre = escena->addSimpleText(nombres.at(i), QFont("Arial", 11, QFont::Bold));
        nombre->setBrush(QColor("#f4ead4"));
        nombre->setPos(35 + columna * 480, 30 + fila * 400);
        nombre->setZValue(-3);
        auto* fondoNombre = escena->addRect(nombre->sceneBoundingRect().adjusted(-6, -3, 6, 3), QPen(Qt::NoPen),
            QBrush(QColor(25, 32, 35, 220)));
        fondoNombre->setZValue(-4);
    }

    const QString rutaMuebles = ":/imagenes/muebles_casa.png";
    const QSize hojaMuebles = QImageReader(rutaMuebles).size();
    const int anchoMueble = hojaMuebles.width() / 3;
    const int altoMueble = hojaMuebles.height() / 3;
    const int inicioMuebles = paredes.size() - 9;
    for (int i = 0; i < paredes.size(); ++i)
    {
        const QRectF& pared = paredes[i];
        if (i < inicioMuebles)
        {
            // Las paredes y sus huecos conservan exactamente la geometria fisica.
            auto* dibujo = escena->addRect(pared, QPen(Qt::NoPen), QBrush(QColor("#879181")));
            dibujo->setZValue(3);
            casaObstaculos.append(dibujo);
        }
        else
        {
            const int celda = i - inicioMuebles;
            auto* mueble = escena->addPixmap(Sprite::cargar(rutaMuebles, pared.size().toSize(),
                QRect((celda % 3) * anchoMueble, (celda / 3) * altoMueble, anchoMueble, altoMueble)));
            mueble->setPos(pared.topLeft());
            mueble->setZValue(3);
            mueble->setShapeMode(QGraphicsPixmapItem::MaskShape);
            casaObstaculos.append(mueble);
            mueble->setAcceptedMouseButtons(Qt::NoButton);
        }
    }
    prepararNavegacion();

    casaLlaves[0] = new Llave(Llave::Casa);
    escena->addItem(casaLlaves[0]);
    casaLlaves[0]->setPos(90, 680);
    casaLlaves[1] = new Llave(Llave::Automovil);
    escena->addItem(casaLlaves[1]);
    casaLlaves[1]->setPos(1280, 95);
    for (Llave* llave : casaLlaves)
    {
        llave->setZValue(2);
    }

    casaPuerta = escena->addRect(QRectF(1360, 710, 40, 60), QPen(Qt::NoPen));
    casaReja = new QGraphicsRectItem(QRectF(1360,710,40,60), casaPuerta);
    casaReja->setPen(QPen(QColor("#252a32"),4));
    casaReja->setBrush(QColor(45,48,56,90));
    for(int x=1365;x<1400;x+=10) {
        auto* barra=new QGraphicsRectItem(x,710,4,60,casaReja);
        barra->setPen(Qt::NoPen); barra->setBrush(QColor("#343a43"));
    }
    auto* travesano=new QGraphicsRectItem(1360,738,40,5,casaReja);
    travesano->setPen(Qt::NoPen); travesano->setBrush(QColor("#343a43"));
    casaReja->setZValue(10); casaReja->hide();
    auto* rotulo = escena->addSimpleText("AL AUTO", QFont("Arial", 10));
    rotulo->setBrush(QBrush(Qt::white));
    rotulo->setPos(1334, 684);

    casaJugador = new Jugador(this);
    escena->addItem(casaJugador);
    casaJugador->setZValue(4);

    const QList<QList<QPointF>> recorridos
        = { { QPointF(220, 660), QPointF(60, 660), QPointF(220, 740), QPointF(420, 660) },
              { QPointF(540, 300), QPointF(860, 300), QPointF(860, 100), QPointF(540, 220) },
              { QPointF(1240, 120), QPointF(1360, 120), QPointF(1360, 340), QPointF(1240, 340) },
              { QPointF(900, 680), QPointF(1200, 680), QPointF(1200, 460), QPointF(900, 460) } };
    casaGuardias.reserve(recorridos.size());
    for (const QList<QPointF>& recorrido : recorridos)
    {
        auto* guardia = new Villano(this, casaJugador, recorrido);
        escena->addItem(guardia);
        guardia->setZValue(1);
        casaGuardias.append(guardia);

        connect(guardia, SIGNAL(jugadorDetectado(QPointF)), this, SLOT(compartirAvistamiento(QPointF)));
    }

    reiniciarCasa();
}

Jugador* MainWindow::casaObtenerJugador() const { return casaJugador; }
const QList<Villano*>& MainWindow::casaObtenerGuardias() const { return casaGuardias; }
MainWindow::Estado MainWindow::casaObtenerEstado() const { return casaEstado; }
bool MainWindow::alarmaActivada() const { return casaAlarma; }
qreal MainWindow::segundosRestantes() const { return casaTiempoRestante; }
int MainWindow::cantidadLlavesRecogidas() const { return casaLlavesRecogidas; }

void MainWindow::reiniciarCasa()
{
    casaEstado = EnJuego;
    casaAlarma = false;
    casaLlavesRecogidas = 0;
    casaTiempoRestante = ConfiguracionCasa::duracionAlarma;
    casaEsperaReinicio = 0.0;

    casaLlaveEnProceso = -1;
    casaTiempoRecogida = 0.0;

    for (Llave* llave : casaLlaves)
    {
        llave->restablecer();
    }
    casaJugador->restablecer();
    casaJugador->setPos(100, 100);
    for (Villano* guardia : casaGuardias)
    {
        guardia->restablecer();
    }
    casaPuerta->setBrush(QBrush(QColor(170, 75, 60)));
    casaReja->hide();
    motivoDerrotaCasa.clear();
    emit controlesLiberados();

}

void MainWindow::iniciarAlarma()
{
    if (casaAlarma)
    {
        return;
    }
    casaAlarma = true;
    emit sonidoSolicitado(Sonido::Alarma);
    casaTiempoRestante = ConfiguracionCasa::duracionAlarma;
    for (Villano* guardia : casaGuardias)
    {
        guardia->establecerAlarma(true);
    }
    casaPuerta->setBrush(QBrush(QColor(60, 200, 100)));

}

void MainWindow::perder(const QString& motivo)
{
    if (casaEstado != EnJuego)
    {
        return;
    }
    casaEstado = Reiniciando;
    if(casaAlarma && casaTiempoRestante<=0) { casaReja->show(); casaPuerta->setBrush(QColor("#653b3b")); }
    emit capturaOAlarmaAgotada();
    emit sonidoSolicitado(Sonido::Derrota);
    casaEsperaReinicio = casaAlarma && casaTiempoRestante<=0 ? 3.0 : ConfiguracionCasa::demoraReinicio;
    casaJugador->establecerDireccion(QPointF());
    casaJugador->actualizar(0.0);
    motivoDerrotaCasa=motivo;
    emit controlesLiberados();

}

void MainWindow::actualizarObjetivos(qreal segundos, bool seMovio)
{
    int candidata = -1;
    if (!casaJugador->estaCamuflado() && !seMovio)
    {
        for (int i = 0; i < static_cast<int>(casaLlaves.size()); ++i)
        {
            if (!casaLlaves[i]->estaRecogida()
                && casaJugador->collidesWithItem(casaLlaves[i], Qt::IntersectsItemBoundingRect))
            {
                candidata = i;
                break;
            }
        }
    }
    if (candidata != casaLlaveEnProceso || candidata < 0)
    {
        casaTiempoRecogida = 0.0;
        casaLlaveEnProceso = candidata;
    }
    if (candidata >= 0)
    {
        casaTiempoRecogida += segundos;
        if (casaTiempoRecogida >= ConfiguracionCasa::tiempoRecogerLlave)
        {
            casaLlaves[candidata]->recoger();
            ++casaLlavesRecogidas;
            emit sonidoSolicitado(Sonido::Llave);
            casaTiempoRecogida = 0.0;
            casaLlaveEnProceso = -1;

        }
    }
    if (casaLlavesRecogidas == 2)
    {
        iniciarAlarma();
        if (casaJugador->collidesWithItem(casaPuerta, Qt::IntersectsItemBoundingRect))
        {
            casaEstado = Completado;
            casaJugador->establecerDireccion(QPointF());
            casaJugador->actualizar(0.0);

            emit controlesLiberados();
            emit sonidoSolicitado(Sonido::Victoria);
            emit casaSuperada();

        }
    }
}

void MainWindow::casaActualizar(qreal segundosReales)
{
    if (!isfinite(segundosReales) || segundosReales <= 0.0)
    {
        return;
    }
    if (casaEstado == Reiniciando)
    {
        casaEsperaReinicio -= segundosReales;
        if (casaEsperaReinicio <= 0.0)
        {
            reiniciarCasa();
        }

        return;
    }
    if (casaEstado == Completado)
    {
        return;
    }

    // Duracion real de la habilidad, independiente del limite de paso fisico.
    casaJugador->actualizarCamuflaje(segundosReales);

    // El reloj usa el tiempo real; limitar la fisica no alarga la alarma.
    if (casaAlarma)
    {
        casaTiempoRestante = qMax(qreal(0), casaTiempoRestante - segundosReales);
        if (casaTiempoRestante <= 0.0)
        {
            perder("Has quedado encerrado");

            return;
        }
    }

    // Pasos cortos para detectar contacto incluso si los personajes se cruzan.
    qreal pendiente = qMin(segundosReales, qreal(0.05));
    while (pendiente > 1.0e-8 && casaEstado == EnJuego)
    {
        const qreal paso = qMin(pendiente, qreal(1.0 / 120.0));
        const QPointF posicionAnterior = casaJugador->pos();
        casaJugador->actualizar(paso);
        for (Villano* guardia : casaGuardias)
        {
            guardia->actualizar(paso);
            if (!casaJugador->estaCamuflado()
                && casaJugador->collidesWithItem(guardia, Qt::IntersectsItemBoundingRect))
            {
                perder("Te atraparon!");
                break;
            }
        }
        if (casaEstado == EnJuego)
        {
            actualizarObjetivos(paso, casaJugador->pos() != posicionAnterior);
        }
        pendiente -= paso;
    }

}

bool MainWindow::hayLineaDeVision(const QPointF& origen, const QPointF& destino) const
{
    for (QGraphicsItem* obstaculo : casaObstaculos)
    {
        const QRectF pared = obstaculo->sceneBoundingRect();
        if (cortaRectangulo(origen, destino, pared))
        {
            return false;
        }
    }
    return true;
}

QPointF MainWindow::recortarRayo(const QPointF& origen, const QPointF& destino) const
{
    qreal limite = 1.0;
    for (QGraphicsItem* obstaculo : casaObstaculos)
    {
        const QRectF pared = obstaculo->sceneBoundingRect();
        qreal entrada = 0.0;
        if (cortaRectangulo(origen, destino, pared, &entrada))
        {
            limite = qMin(limite, entrada);
        }
    }
    return origen + (destino - origen) * limite;
}

bool MainWindow::caminoLibre(const QPointF& origen, const QPointF& destino) const
{
    // Expandir paredes equivale a mover el centro de un cuerpo de 32 x 40.
    // El margen minimo permite rozar una pared sin penetrarla.
    for (QGraphicsItem* obstaculo : casaObstaculos)
    {
        const QRectF pared = obstaculo->sceneBoundingRect();
        const QRectF expandida = pared.adjusted(-15.999, -19.999, 15.999, 19.999);
        if (cortaRectangulo(origen, destino, expandida))
        {
            return false;
        }
    }
    return true;
}

void MainWindow::prepararNavegacion()
{
    using namespace ConfiguracionCasa;
    for (int fila = 0; fila < filas; ++fila)
    {
        for (int columna = 0; columna < columnas; ++columna)
        {
            Nodo& nodo = casaNavegacion[fila * columnas + columna];
            nodo.centro = QPointF((columna + 0.5) * tamanoCelda, (fila + 0.5) * tamanoCelda);
            const QRectF cuerpo(nodo.centro - QPointF(16, 20), QSizeF(32, 40));
            nodo.libre = escena->sceneRect().contains(cuerpo);
            for (QGraphicsItem* obstaculo : casaObstaculos)
            {
                const QRectF pared = obstaculo->sceneBoundingRect();
                if (cuerpo.intersects(pared))
                {
                    nodo.libre = false;
                    break;
                }
            }
        }
    }
    const int pasosFila[4] = { -1, 1, 0, 0 };
    const int pasosColumna[4] = { 0, 0, -1, 1 };
    for (int i = 0; i < totalCeldas; ++i)
    {
        Nodo& nodo = casaNavegacion[i];
        if (!nodo.libre)
        {
            continue;
        }
        for (int lado = 0; lado < 4; ++lado)
        {
            const int f = i / columnas + pasosFila[lado];
            const int c = i % columnas + pasosColumna[lado];
            if (f < 0 || f >= filas || c < 0 || c >= columnas)
            {
                continue;
            }
            const int vecino = f * columnas + c;
            if (casaNavegacion[vecino].libre && caminoLibre(nodo.centro, casaNavegacion[vecino].centro))
            {
                nodo.vecinos[lado] = vecino;
            }
        }
    }
}

int MainWindow::nodoMasCercano(const QPointF& punto) const
{
    int mejor = -1;
    qreal distancia = numeric_limits<qreal>::max();
    for (int i = 0; i < ConfiguracionCasa::totalCeldas; ++i)
    {
        const Nodo& nodo = casaNavegacion[i];
        const qreal candidato = distanciaCuadrada(punto, nodo.centro);
        if (nodo.libre && candidato < distancia && caminoLibre(punto, nodo.centro))
        {
            mejor = i;
            distancia = candidato;
        }
    }
    return mejor;
}

void MainWindow::calcularRuta(const QPointF& origen, const QPointF& destino, QList<QPointF>& resultado) const
{
    resultado.clear();
    if (caminoLibre(origen, destino))
    {
        resultado.append(destino);
        return;
    }
    const int inicio = nodoMasCercano(origen);
    const int final = nodoMasCercano(destino);
    if (inicio < 0 || final < 0)
    {
        return;
    }

    // BFS: todas las conexiones de la rejilla tienen el mismo costo.
    array<int, ConfiguracionCasa::totalCeldas> anterior;
    array<int, ConfiguracionCasa::totalCeldas> cola;
    anterior.fill(-1);
    int lectura = 0;
    int escritura = 0;
    cola[escritura++] = inicio;
    anterior[inicio] = inicio;

    while (lectura < escritura && anterior[final] == -1)
    {
        const int actual = cola[lectura++];
        for (int vecino : casaNavegacion[actual].vecinos)
        {
            if (vecino >= 0 && anterior[vecino] == -1)
            {
                anterior[vecino] = actual;
                cola[escritura++] = vecino;
            }
        }
    }
    if (anterior[final] == -1)
    {
        return;
    }
    int actual = final;
    while (actual != inicio)
    {
        resultado.append(casaNavegacion[actual].centro);
        actual = anterior[actual];
    }
    resultado.append(casaNavegacion[inicio].centro);
    reverse(resultado.begin(), resultado.end());
    resultado.append(destino);
}

const QList<QGraphicsItem*>& MainWindow::casaObtenerObstaculos() const { return casaObstaculos; }

bool MainWindow::hayChoque(Personaje* personaje) const
{
    for (int i = 0; i < casaObstaculos.size(); ++i)
    {
        // Paredes: cuerpo estable. Muebles: silueta visible de ambos sprites.
        QGraphicsItem* cuerpo = personaje;
        if (i >= casaCantidadParedes)
            cuerpo = personaje->obtenerImagen();
        if (cuerpo->collidesWithItem(casaObstaculos.at(i)))
            return true;
    }
    return false;
}

QPointF MainWindow::moverPersonaje(Personaje* personaje, const QPointF& desplazamiento) const
{
    const QPointF inicio = personaje->pos();
    const int pasos = qMax(1, qCeil(qMax(qAbs(desplazamiento.x()), qAbs(desplazamiento.y())) / 4.0));
    const QPointF paso = desplazamiento / pasos;
    // Separar X e Y permite deslizarse a lo largo de una pared.
    for (int numero = 0; numero < pasos; ++numero)
    {
        for (int eje = 0; eje < 2; ++eje)
        {
            const QPointF avance = eje == 0 ? QPointF(paso.x(), 0) : QPointF(0, paso.y());
            if (avance.isNull())
                continue;
            const QPointF anterior = personaje->pos();
            personaje->setPos(anterior + avance);
            if (hayChoque(personaje))
            {
                // Acercarse al contacto sin dejar un salto visible de varios pixeles.
                qreal libre = 0.0;
                qreal ocupado = 1.0;
                for (int ajuste = 0; ajuste < 7; ++ajuste)
                {
                    const qreal medio = (libre + ocupado) / 2.0;
                    personaje->setPos(anterior + avance * medio);
                    if (hayChoque(personaje))
                        ocupado = medio;
                    else
                        libre = medio;
                }
                personaje->setPos(anterior + avance * libre);
            }
        }
    }
    return personaje->pos() - inicio;
}

void MainWindow::casaEstablecerDificultad(Dificultad nueva)
{
    casaDificultad = nueva;
    casaJugador->establecerDificultad(nueva);

    for (Villano* guardia : casaGuardias)
        guardia->establecerDificultad(nueva);
}
void MainWindow::compartirAvistamiento(const QPointF& posicion)
{
    if (casaDificultad != Dificultad::Dificil)
        return;
    for (Villano* guardia : casaGuardias)
        guardia->recibirAviso(posicion);
}

// ===== Carretera =====
using namespace std;
void MainWindow::iniciarCarretera()
{
    carreteraVehiculo = new Vehiculo;
    // Se preparan una sola vez; se reutilizan al dibujar y reiniciar.
    carreteraTexturaAsfalto=Sprite::cargar(":/imagenes/asfalto_carretera.png",QSize(240,200));
    carreteraTexturaLlano=Sprite::cargar(":/imagenes/llano_carretera.png",QSize(240,200));
    carreteraFondoLlegada=Sprite::cargar(":/imagenes/entrada_hacienda.png",QSize(960,540));
    carretera->setSceneRect(0,0,960,540); carretera->addItem(carreteraVehiculo); carreteraVehiculo->setZValue(2);
    for(auto &objeto:carreteraObstaculos) { objeto=new Objeto(Objeto::Rol::Obstaculo); carretera->addItem(objeto); }
    carreteraPerseguidor=new Vehiculo; carreteraPerseguidor->establecerEnemigo(true); carretera->addItem(carreteraPerseguidor); carreteraPerseguidor->setZValue(2);
    carreteraDibujoEscudo=carretera->addEllipse(QRectF(),QPen(QColor(80,218,255),3),QBrush(QColor(50,180,255,45)));
    carreteraDibujoEscudo->setZValue(3);
    carreteraAvisoDisparo=carretera->addLine(QLineF(),QPen(QColor(255,90,70),2,Qt::DashLine)); carreteraAvisoDisparo->setZValue(1);
    carreteraAvisoFinal=carretera->addSimpleText(QString(),QFont("Arial",18,QFont::Bold)); carreteraAvisoFinal->setBrush(Qt::white); carreteraAvisoFinal->setZValue(20);
    for(auto &p:carreteraProyectiles) { p=new Proyectil; carretera->addItem(p); }
    carreteraSegundoPerseguidor=new Vehiculo;
    carreteraSegundoPerseguidor->establecerEnemigo(true);
    carretera->addItem(carreteraSegundoPerseguidor); carreteraSegundoPerseguidor->setZValue(2);
    carreteraSegundoAviso=carretera->addLine(QLineF(),QPen(QColor(255,90,70),2,Qt::DashLine));
    carreteraSegundoAviso->setZValue(1);
    const QPixmap hoja(":/imagenes/casas_edificios.png");
    for (int i=0; i<2; ++i) {
        const QPixmap celda=hoja.copy(i*hoja.width()/2,0,hoja.width()/2,hoja.height());
        // Quitar solo el margen transparente al cargar, nunca durante paint.
        const QImage imagen=celda.toImage();
        QRect visible;
        for (int y=0; y<imagen.height(); ++y)
            for (int x=0; x<imagen.width(); ++x)
                if (qAlpha(imagen.pixel(x,y))>20) visible=visible.united(QRect(x,y,1,1));
        carreteraSpritesEdificios[i]=celda.copy(visible).scaled(168,178,Qt::KeepAspectRatio,Qt::SmoothTransformation);
    }
    for (auto &edificio : carreteraEdificios) {
        edificio=new QGraphicsPixmapItem;
        edificio->setAcceptedMouseButtons(Qt::NoButton);
        edificio->setData(0,"decoracion_carretera");
        edificio->setZValue(0);
        carretera->addItem(edificio);
    }
    carreteraReiniciar();
}
void MainWindow::carreteraEstablecerDificultad(Dificultad nueva) { carreteraDificultad=nueva; }
void MainWindow::carreteraReiniciar() {
    carreteraDistancia=0; carreteraDesplazamiento=0; carreteraDesplazamientoTextura=0; carreteraUltimoMetro=0; carreteraVehiculo->restablecer();
    carreteraVehiculo->setY(300); carreteraVehiculo->show();
    for(auto *o:carreteraObstaculos) o->show();
    carreteraPerseguidor->show();
    carreteraPerseguidor->restablecer(); carreteraPerseguidor->setPos(cantidadPerseguidores()==2 ? 402 : 456,419);
    carreteraSegundoPerseguidor->restablecer(); carreteraSegundoPerseguidor->setPos(510,419);
    carreteraSegundoPerseguidor->setVisible(cantidadPerseguidores()==2);
    carreteraSegundoDisparo=4; carreteraSegundoAviso->hide();
    for (int i=0; i<int(carreteraEdificios.size()); ++i) {
        colocarEdificio(i, -650+(i%3)*310);
        carreteraEdificios[i]->show();
    }
    carreteraEstado=Conduciendo; carreteraResistencia=3; carreteraSeparacion=ConfiguracionCarretera::separacionInicial;
    carreteraTiempoEscudo=0; carreteraRecarga=0; carreteraInmunidad=0; carreteraSiguienteDisparo=3; carreteraEsperaReinicio=0;
    carreteraReinicioEmitido=false; carreteraAvisoFinal->hide(); carreteraDibujoEscudo->hide(); carreteraAvisoDisparo->hide();
    for(auto *p:carreteraProyectiles) p->desactivar();
    carreteraChoques=0; carreteraEnLodo=false; carreteraSiguienteTipo=0; carreteraAleatorio.seed(21);
    for(int i=0;i<ConfiguracionCarretera::cantidadObstaculos;++i)
        colocarObstaculo(carreteraObstaculos[i],-180-i*ConfiguracionCarretera::separacion);

    carretera->update();
}
void MainWindow::carreteraEstablecerDireccion(int direccion) { carreteraVehiculo->establecerDireccion(direccion); }

void MainWindow::carreteraActivarEscudo() {
    if(carreteraEstado!=Conduciendo || carreteraRecarga>0) return;
    carreteraTiempoEscudo=ConfiguracionCarretera::duracionEscudo;
    emit sonidoSolicitado(Sonido::Escudo);
    carreteraRecarga=ConfiguracionCarretera::recargaEscudo;
    carreteraDibujoEscudo->setRect(carreteraVehiculo->sceneBoundingRect().adjusted(-8,-8,8,8)); carreteraDibujoEscudo->show();

}
void MainWindow::finalizar(bool victoria,const QString &mensaje) {
    if(carreteraEstado!=Conduciendo) return;
    emit sonidoSolicitado(victoria ? Sonido::Victoria : Sonido::Derrota);
    carreteraEstado=victoria ? Llegada : Derrota;
    if (!victoria) carreteraResistencia=0;
    carreteraVehiculo->establecerDireccion(0);
    carreteraAvisoDisparo->hide(); carreteraSegundoAviso->hide(); carreteraDibujoEscudo->hide();
    for(auto *p:carreteraProyectiles) p->desactivar();
    carreteraAvisoFinal->setText(mensaje);
    carreteraAvisoFinal->setPos((960-carreteraAvisoFinal->boundingRect().width())/2,140); carreteraAvisoFinal->show();
    carreteraEsperaReinicio=1.5;
    if(victoria) {
        carreteraPerseguidor->hide();
        carreteraSegundoPerseguidor->hide();
        for(auto *o:carreteraObstaculos) o->hide();
        carreteraVehiculo->setPos(456,440);
        // La llegada cambia a perspectiva frontal; ocultar sprites cenitales.
        carreteraVehiculo->hide();
        for (auto *edificio : carreteraEdificios) edificio->hide();
        carreteraAvisoFinal->hide(); // El HUD muestra la instruccion de Enter.
        carretera->update(carretera->sceneRect());

    }
}
void MainWindow::actualizarPersecucion(qreal paso) {
    using namespace ConfiguracionCarretera;
    carreteraTiempoEscudo=qMax(qreal(0),carreteraTiempoEscudo-paso);
    carreteraRecarga=qMax(qreal(0),carreteraRecarga-paso); carreteraInmunidad=qMax(qreal(0),carreteraInmunidad-paso);
    carreteraSeparacion=qBound(qreal(0),carreteraSeparacion+(carreteraVehiculo->velocidadMetrosSegundo()-velocidadPerseguidor)*paso,separacionMaxima);
    const qreal objetivo=qBound(qreal(260),carreteraVehiculo->x()-(cantidadPerseguidores()==2 ? 54 : 0),qreal(652));
    const qreal dx=qBound(-120*paso,objetivo-carreteraPerseguidor->x(),120*paso);
    carreteraPerseguidor->setPos(carreteraPerseguidor->x()+dx,carreteraVehiculo->y()+84+carreteraSeparacion);
    if (cantidadPerseguidores()==2) {
        const qreal objetivo2=qBound(qreal(260),carreteraVehiculo->x()+54,qreal(652));
        carreteraSegundoPerseguidor->setPos(carreteraSegundoPerseguidor->x()+qBound(-120*paso,objetivo2-carreteraSegundoPerseguidor->x(),120*paso),
                                  carreteraVehiculo->y()+84+carreteraSeparacion);
    }
    carreteraDibujoEscudo->setRect(carreteraVehiculo->sceneBoundingRect().adjusted(-8,-8,8,8));
    carreteraDibujoEscudo->setVisible(carreteraTiempoEscudo>0);
    if(carreteraSeparacion<=0) { finalizar(false,"Te alcanzaron!\nVolviendo a la casa..."); return; }
    actualizarDisparo(carreteraPerseguidor,carreteraAvisoDisparo,carreteraSiguienteDisparo,carreteraDestinoDisparo,paso);
    if (cantidadPerseguidores()==2)
        actualizarDisparo(carreteraSegundoPerseguidor,carreteraSegundoAviso,carreteraSegundoDisparo,carreteraSegundoDestino,paso);
    for(auto *p:carreteraProyectiles) {
        if(!p->estaActivo()) continue;
        p->actualizar(paso);
        const QRectF cuerpo=carreteraVehiculo->sceneBoundingRect();
        if(carreteraTiempoEscudo>0 && p->sceneBoundingRect().intersects(cuerpo.adjusted(-8,-8,8,8))) p->desactivar();
        else if(p->sceneBoundingRect().intersects(cuerpo)) {
            p->desactivar();
            if(carreteraInmunidad<=0) { --carreteraResistencia; carreteraInmunidad=0.8; emit sonidoSolicitado(Sonido::Impacto); }
            if(carreteraResistencia==0) { finalizar(false,"El carro quedo inutilizado!\nVolviendo a la casa..."); return; }
        } else if(!carretera->sceneRect().adjusted(-30,-30,30,30).intersects(p->sceneBoundingRect())) p->desactivar();
    }
}

void MainWindow::actualizarDisparo(Vehiculo *policia, QGraphicsLineItem *aviso,
                                 qreal &espera, QPointF &destino, qreal paso)
{
    const qreal anterior=espera;
    espera-=paso;
    if (anterior>ConfiguracionCarretera::avisoDisparo && espera<=ConfiguracionCarretera::avisoDisparo)
        destino=carreteraVehiculo->sceneBoundingRect().center();
    const QPointF origen=policia->pos()+QPointF(24,0);
    aviso->setVisible(espera<=ConfiguracionCarretera::avisoDisparo);
    aviso->setLine(QLineF(origen,destino));
    if (espera<=0) {
        for (auto *bala : carreteraProyectiles) if (!bala->estaActivo()) {
            bala->activar(origen,destino); emit sonidoSolicitado(Sonido::Disparo); break;
        }
        espera=ConfiguracionCarretera::intervaloDisparo; aviso->hide();
    }
}
void MainWindow::colocarEdificio(int indice, qreal altura)
{
    auto *azar=QRandomGenerator::global();
    const int tipo=azar->bounded(2); // Independiente del anterior: pueden repetirse casas o edificios.
    auto *edificio=carreteraEdificios[indice];
    edificio->setPixmap(carreteraSpritesEdificios[tipo]);
    edificio->setData(1,tipo);
    const qreal x=(indice<3 ? 20 : 766)+azar->bounded(24);
    edificio->setPos(x,altura);
}
void MainWindow::actualizarEdificios(qreal avance)
{
    for (auto *edificio : carreteraEdificios) edificio->moveBy(0,avance);
    for (int i=0; i<int(carreteraEdificios.size()); ++i) {
        if (carreteraEdificios[i]->y()<=540) continue;
        const int inicio=i<3 ? 0 : 3;
        qreal primero=0;
        for (int j=inicio; j<inicio+3; ++j)
            if (i!=j) primero=qMin(primero,carreteraEdificios[j]->y());
        colocarEdificio(i,primero-260-QRandomGenerator::global()->bounded(120));
    }
}
void MainWindow::colocarObstaculo(Objeto *objeto,qreal altura) {
    const int carril=carreteraAleatorio.bounded(3);
    const auto tipo=(carreteraSiguienteTipo++%2==0) ? Objeto::Barrera : Objeto::Lodo;
    objeto->preparar(tipo,320+carril*160,altura);
}
void MainWindow::carreteraActualizar(qreal segundos) {
    if (!isfinite(segundos)||segundos<=0) return;
    if(carreteraEstado==Derrota) {
        carreteraEsperaReinicio-=segundos;
        if(carreteraEsperaReinicio<=0 && !carreteraReinicioEmitido) { carreteraReinicioEmitido=true; emit partidaPerdida(); }
        return;
    }
    if(carreteraEstado==Llegada) return;
    qreal pendiente=qMin(segundos,qreal(0.05));
    while(pendiente>1.0e-9 && carreteraEstado==Conduciendo) {
        const qreal paso=qMin(pendiente,qreal(1.0/120));
        carreteraVehiculo->actualizar(paso,carreteraCalzada.adjusted(12,0,-12,0));
        carreteraEnLodo=false;
        const QRectF cuerpo=carreteraVehiculo->sceneBoundingRect();
        for(auto *objeto:carreteraObstaculos) {
            if(!cuerpo.intersects(objeto->sceneBoundingRect())) continue;
            if(objeto->obtenerTipo()==Objeto::Lodo) carreteraEnLodo=true;
            else if(!objeto->fueGolpeado()) {
                emit sonidoSolicitado(Sonido::Impacto); objeto->marcarGolpe(); carreteraVehiculo->recibirImpacto(); ++carreteraChoques;
            }
        }
        const qreal velocidadAnterior=carreteraVehiculo->rapidezAvance();
        carreteraVehiculo->actualizarVelocidad(paso,carreteraEnLodo);
        const qreal avance=(velocidadAnterior+carreteraVehiculo->rapidezAvance())*0.5*paso;
        carreteraDistancia+=avance/ConfiguracionCarretera::pixelesPorMetro;
        actualizarEdificios(avance);
        carreteraDesplazamiento=fmod(carreteraDesplazamiento+avance,100.0);
        carreteraDesplazamientoTextura=fmod(carreteraDesplazamientoTextura+avance,carreteraTexturaAsfalto.height());
        for(auto *objeto:carreteraObstaculos) objeto->moveBy(0,avance);
        for(auto *objeto:carreteraObstaculos) {
            if(objeto->y()>carretera->sceneRect().bottom()+20) {
                qreal primero=0;
                for(auto *otro:carreteraObstaculos) if(otro!=objeto) primero=qMin(primero,otro->y());
                colocarObstaculo(objeto,primero-ConfiguracionCarretera::separacion);
            }
        }
        actualizarPersecucion(paso);
        if(carreteraEstado==Conduciendo && carreteraDistancia>=ConfiguracionCarretera::longitudRecorrido) {
            carreteraDistancia=ConfiguracionCarretera::longitudRecorrido;
            finalizar(true,"Llegaste a la hacienda!\nPulsa Enter para entrar al nivel 2.");
        }
        pendiente-=paso;
    }
    carretera->update(carretera->sceneRect());

}

void MainWindow::carreteraDrawBackground(QPainter *p,const QRectF &) {
    // El desplazamiento visual sigue el avance real del carro.
    if(carreteraEstado==Llegada) {
        p->drawPixmap(carretera->sceneRect(),carreteraFondoLlegada,QRectF(carreteraFondoLlegada.rect()));
        return;
    }
    p->drawTiledPixmap(carretera->sceneRect(),carreteraTexturaLlano,QPointF(0,-carreteraDesplazamientoTextura));
    p->fillRect(QRectF(214,0,532,540),QColor(121,115,99));
    p->drawTiledPixmap(carreteraCalzada,carreteraTexturaAsfalto,QPointF(0,-carreteraDesplazamientoTextura));
    p->setPen(QPen(QColor(246,213,107),4)); p->drawLine(248,0,248,540); p->drawLine(712,0,712,540);
    p->setPen(Qt::NoPen);
    for(int fila=-1;fila<6;++fila) {
        const qreal y=fila*100+carreteraDesplazamiento;
        p->setBrush(QColor(212,217,218)); p->drawRect(QRectF(397,y,6,48)); p->drawRect(QRectF(557,y,6,48));
    }
}

// ===== EntradaHacienda =====
using namespace std;

void MainWindow::iniciarEntrada()
{
    entradaJugador = new Jugador(nullptr);
    entradaZonaGolpe = new QGraphicsRectItem(entradaJugador);
    entrada->setSceneRect(0,0,960,540);
    entradaPaisaje=Sprite::cargar(":/imagenes/panorama_hacienda.png",QSize(1620,540));
    entradaSuelo=Sprite::cargar(":/imagenes/suelo_hacienda.png",QSize(192,120));
    entrada->addItem(entradaJugador);
    entradaJugador->activarModoPlataformas();
    entradaJugador->setZValue(5);
    entradaZonaGolpe->setPen(Qt::NoPen);
    entradaZonaGolpe->setBrush(Qt::NoBrush);
    entradaGuardias[0]=new Villano(550);
    entradaGuardias[1]=new Villano(760);
    entradaGuardias[2]=new Villano(650);
    entradaGuardias[3]=new Villano(850);
    for (auto *guardia : entradaGuardias) entrada->addItem(guardia);
    for (auto &bala : entradaBalas) { bala=new Proyectil; entrada->addItem(bala); }
    entradaReiniciar();
}
void MainWindow::entradaEstablecerDificultad(Dificultad nueva)
{
    entradaDificultad = nueva;
    entradaCantidadGuardias = nueva == Dificultad::Facil ? 1 : nueva == Dificultad::Dificil ? 4 : 2;
    entradaIntervaloDisparo = nueva == Dificultad::Dificil ? 0.8 : 1.5;
}
void MainWindow::entradaReiniciar()
{
    entradaEstado=Disfrazado;
    entradaCorazones=3;
    entradaSorpresa=0;
    entradaInmunidad=0;
    entradaDuracionGolpe=0;
    entradaRecargaGolpe=0;
    entradaEsperaDerrota=0;
    entradaGolpeUsado=false;
    entradaDerrotaEmitida=false;
    for (int i=0; i<4; ++i) entradaEsperaDisparo[i]=entradaIntervaloDisparo+i*0.25;
    entradaJugador->restablecer();
    entradaJugador->setOpacity(1);
    entradaJugador->setPos(70,376);
    entradaJugador->aterrizar(420);
    entradaJugador->establecerDisfrazEntrada(true);
    for (int i=0; i<4; ++i) {
        entradaGuardias[i]->reiniciar();
        entradaGuardias[i]->setVisible(i<entradaCantidadGuardias);
        if (i>=entradaCantidadGuardias) entradaGuardias[i]->cambiarEstado(Villano::Inconsciente);
    }
    for (auto *bala : entradaBalas) bala->desactivar();
    emit controlesLiberados();

    entrada->update();
}
void MainWindow::entradaEstablecerDireccion(int horizontal)
{
    if (entradaEstado==Derrota || entradaEstado==Completada) horizontal=0;
    entradaJugador->establecerDireccion(QPointF(qBound(-1,horizontal,1),0));
}
void MainWindow::entradaSaltar()
{
    if (entradaEstado!=Derrota && entradaEstado!=Completada) entradaJugador->saltar();
}
void MainWindow::transformar()
{
    // Solo una transformacion por intento: repetir C no prolonga la sorpresa.
    if (entradaEstado!=Disfrazado) return;
    entradaEstado=Sorpresa;
    emit sonidoSolicitado(Sonido::Camuflaje);
    entradaSorpresa=entradaDificultad==Dificultad::Dificil ? 1.5 : 3;
    entradaJugador->establecerDisfrazEntrada(false);
    for (int i=0; i<entradaCantidadGuardias; ++i) {
        entradaGuardias[i]->cambiarEstado(Villano::Sorprendido);
        if (entradaDificultad==Dificultad::Dificil) entradaEsperaDisparo[i]=0;
    }

}
void MainWindow::entradaGolpear()
{
    if (entradaEstado==Despejada) {
        if (entradaJugador->sceneBoundingRect().right()<870 || entradaJugador->x()>945 || !entradaJugador->estaEnSuelo()) return;
        entradaEstado=Completada;
        entradaEstablecerDireccion(0);
        emit controlesLiberados();

        emit entradaSuperada();
        return;
    }
    if ((entradaEstado!=Sorpresa && entradaEstado!=Combate) || entradaRecargaGolpe>0 || entradaJugador->estaEnSuelo()) return;
    entradaRecargaGolpe=0.45;
    entradaDuracionGolpe=0.20;
    entradaGolpeUsado=false;
    if (!entradaJugador->estaEnSuelo()) entradaJugador->iniciarPatada();
    entradaActualizarGolpe();
}
void MainWindow::entradaActualizarGolpe()
{
    // Solo una patada en el aire a la cabeza incapacita. El cuerpo no cuenta.
    if (entradaDuracionGolpe<=0 || entradaGolpeUsado || entradaJugador->estaEnSuelo()) return;
    entradaZonaGolpe->setRect(entradaJugador->miraIzquierda() ? QRectF(-22,26,36,18) : QRectF(42,26,36,18));
    for (auto *guardia : entradaGuardias) {
        if (guardia->estaActivo() && entradaZonaGolpe->collidesWithItem(guardia->obtenerCabeza())) {
            guardia->cambiarEstado(Villano::Inconsciente);
            emit sonidoSolicitado(Sonido::Impacto);
            entradaGolpeUsado=true;
            break;
        }
    }
    bool todosVencidos=true;
    for (int i=0; i<entradaCantidadGuardias; ++i)
        if (entradaGuardias[i]->estaActivo()) todosVencidos=false;
    if (todosVencidos) {
        entradaEstado=Despejada;
        emit sonidoSolicitado(Sonido::Victoria);
        for (auto *bala : entradaBalas) bala->desactivar();
        entrada->update();
    }
}
void MainWindow::entradaDisparar(Villano *guardia)
{
    const int direccion=guardia->miraIzquierda() ? -1 : 1;
    const QPointF origen=guardia->pos()+QPointF(direccion<0 ? -7 : 31,25);
    for (auto *bala : entradaBalas) {
        if (bala->estaActivo()) continue;
        bala->setRotation(direccion>0 ? 90 : -90);
        bala->activar(origen,origen+QPointF(direccion*100,0));
        emit sonidoSolicitado(Sonido::Disparo);
        break;
    }
}
void MainWindow::entradaRecibirImpacto()
{
    if (entradaInmunidad>0 || entradaEstado==Derrota) return;
    --entradaCorazones;
    emit sonidoSolicitado(Sonido::Impacto);
    entradaInmunidad=0.9; // Evita que dos balas simultaneas gasten varias vidas.
    if (entradaCorazones==0) {
        entradaEstado=Derrota;
        entradaEsperaDerrota=1.2;
        entradaEstablecerDireccion(0);
        for (auto *bala : entradaBalas) bala->desactivar();
        emit controlesLiberados();
    }
}
void MainWindow::entradaActualizarPaso(qreal dt)
{
    entradaInmunidad=qMax(qreal(0),entradaInmunidad-dt);
    entradaRecargaGolpe=qMax(qreal(0),entradaRecargaGolpe-dt);
    entradaDuracionGolpe=qMax(qreal(0),entradaDuracionGolpe-dt);
    entradaJugador->setOpacity(entradaInmunidad>0 ? 0.55 : 1);
    entradaJugador->actualizar(dt);
    entradaJugador->setX(qBound(qreal(0),entradaJugador->x(),qreal(904)));
    if (entradaJugador->velocidadVerticalActual()>=0 && entradaJugador->sceneBoundingRect().bottom()>=420)
        entradaJugador->aterrizar(420);
    if (entradaEstado==Sorpresa) {
        entradaSorpresa=qMax(qreal(0),entradaSorpresa-dt);
        if (entradaSorpresa<=1e-8) {
            entradaEstado=Combate;
            for (auto *guardia : entradaGuardias)
                if (guardia->estaActivo()) guardia->cambiarEstado(Villano::Atacando);
        }
    }
    for (int i=0;i<entradaCantidadGuardias;++i) {
        Villano *guardia=entradaGuardias[i];
        if (!guardia->estaActivo()) continue;
        guardia->seguir(entradaJugador->sceneBoundingRect().center().x(),dt);
        guardia->actualizar(dt);
        if (entradaEstado==Combate) {
            entradaEsperaDisparo[i]-=dt;
            if (entradaEsperaDisparo[i]<=0) { entradaDisparar(guardia); entradaEsperaDisparo[i]+=entradaIntervaloDisparo; }
        }
    }
    entradaActualizarGolpe();
    for (auto *bala : entradaBalas) {
        if (!bala->estaActivo()) continue;
        bala->actualizar(dt);
        if (bala->collidesWithItem(entradaJugador->obtenerImagen())) {
            bala->desactivar();
            entradaRecibirImpacto();
        } else if (!entrada->sceneRect().intersects(bala->sceneBoundingRect())) bala->desactivar();
    }
}
void MainWindow::entradaActualizar(qreal segundos)
{
    if (!isfinite(segundos) || segundos<=0 || entradaEstado==Completada) return;
    if (entradaEstado==Derrota) {
        entradaEsperaDerrota-=segundos;
        if (entradaEsperaDerrota<=0 && !entradaDerrotaEmitida) { entradaDerrotaEmitida=true; emit partidaPerdida(); }
        return;
    }
    qreal restante=qMin(segundos,qreal(0.05));
    while (restante>1e-9 && entradaEstado!=Derrota) {
        const qreal dt=qMin(restante,ConfiguracionHacienda::pasoMaximo);
        entradaActualizarPaso(dt);
        restante-=dt;
    }

}

void MainWindow::entradaDrawBackground(QPainter *p,const QRectF &)
{
    p->drawPixmap(QRectF(0,0,960,540),entradaPaisaje,QRectF(660,0,960,540));
    p->drawTiledPixmap(QRectF(0,420,960,120),entradaSuelo);
    const bool abierta=entradaEstado==Despejada || entradaEstado==Completada;
    p->fillRect(QRectF(870,270,75,150),QColor("#263d35"));
    p->setPen(QPen(abierta ? QColor("#a9efc4") : QColor("#b7b6a3"),5));
    p->drawRect(QRectF(870,270,75,150));
    if (!abierta) for (int x=880;x<945;x+=15) p->drawLine(x,275,x,420);
    p->fillRect(QRectF(655,225,290,35),QColor(255,249,222,225));
    p->setPen(QColor("#244e49"));
    p->setFont(QFont("Arial",12,QFont::Bold));
    p->drawText(QRectF(655,225,290,35),Qt::AlignCenter,abierta ? "ENTRADA LIBRE - Enter" : "ENTRADA VIGILADA");
}

// ===== ArenaPopeye =====
using namespace std;
void MainWindow::iniciarArena()
{
    arenaJugador = new Jugador(nullptr);
    arenaPopeye = new Villano(arenaSuperficies, arenaDestinos);
    arena->setSceneRect(0, 0, 960, 540);
    arenaFondo = Sprite::cargar(":/imagenes/interior_hacienda.png", QSize(960, 540));
    arena->addItem(arenaJugador);
    arenaJugador->activarModoPlataformas();
    arenaJugador->setZValue(5);
    arenaJugador->setAcceptedMouseButtons(Qt::NoButton);
    arena->addItem(arenaPopeye);
    const QPixmap hojaEscobar(":/imagenes/escobar.png");
    auto *escobarSentado=arena->addPixmap(Sprite::cargar(":/imagenes/escobar.png",QSize(64,72),
        QRect(0,0,hojaEscobar.width()/4,hojaEscobar.height())));
    escobarSentado->setPos(892,388);
    escobarSentado->setZValue(3);
    escobarSentado->setAcceptedMouseButtons(Qt::NoButton);
    arenaPisos.reserve(arenaSuperficies.size());
    for (int i = 0; i < int(arenaSuperficies.size()); ++i)
    {
        auto* piso = arena->addRect(arenaSuperficies[i], QPen(QColor("#70594b"), 2), QBrush(QColor("#b39476")));
        piso->setAcceptedMouseButtons(Qt::NoButton);
        piso->setZValue(1);
        arenaPisos.push_back(piso);
    }
    arenaEscudo = new QGraphicsEllipseItem(-10, -10, 76, 64, arenaJugador);
    arenaEscudo->setPen(QPen(QColor("#60e6ff"), 3));
    arenaEscudo->setBrush(QColor(70, 210, 255, 40));
    arenaEscudo->setZValue(2);
    arenaZonaGolpe = new QGraphicsRectItem(arenaJugador);
    arenaZonaGolpe->setPen(Qt::NoPen);
    arenaZonaGolpe->setBrush(Qt::NoBrush);
    for (auto& b : arenaBalasEnemigas)
    {
        b = new Proyectil(nullptr, true);
        arena->addItem(b);
    }
    for (auto& b : arenaBalasJugador)
    {
        b = new Proyectil(nullptr, true);
        arena->addItem(b);
    }
    arenaMiraHorizontal = arena->addLine(QLineF(), QPen(QColor("#18a6b3"), 2));
    arenaMiraVertical = arena->addLine(QLineF(), QPen(QColor("#18a6b3"), 2));
    arenaMiraHorizontal->setZValue(20);
    arenaMiraVertical->setZValue(20);
    arenaAviso = arena->addSimpleText("ATAQUE OSCILATORIO: cambia de plataforma", QFont("Arial", 13, QFont::Bold));
    arenaAviso->setBrush(QColor("#7d174d"));
    arenaAviso->setPos(220, 76);
    arenaAviso->setZValue(20);
    arenaReiniciar();
}
void MainWindow::arenaEstablecerDificultad(Dificultad nueva) { arenaDificultad = nueva; }
void MainWindow::arenaReiniciar()
{
    arenaEstado = EnJuego;
    arenaCorazones = 5;
    arenaSiguienteIdentificador = 0;
    arenaDerrotaEmitida = false;
    arenaContinuacionEmitida = false;
    arenaInmunidad = 0;
    arenaEsperaDisparo = 0;
    arenaEsperaEnemigo = arenaDificultad == Dificultad::Facil ? 2.5 : arenaDificultad == Dificultad::Normal ? 1.8 : 1.5;
    arenaTiempoEscudo = 0;
    arenaRecargaEscudo = 0;
    arenaTiempoAgilidad = 0;
    arenaTiempoFatiga = 0;
    arenaRecargaAgilidad = 0;
    arenaTiempoGolpe = 0;
    arenaRecargaGolpe = 0;
    arenaSiguienteEspecial = 7;
    arenaAvisoEspecial = 0;
    arenaEsperaTransicion = 0;
    arenaGolpeUsado = false;
    arenaJugador->restablecer();
    arenaJugador->setPos(70, 416);
    arenaJugador->aterrizar(460);
    arenaJugador->setOpacity(1);
    arenaPopeye->reiniciar(arenaDificultad == Dificultad::Facil ? arenaCorazones : Villano::resistenciaMaxima);
    arenaEscudo->hide();
    arenaAviso->hide();
    for (auto* b : arenaBalasEnemigas)
        b->desactivar();
    for (auto* b : arenaBalasJugador)
        b->desactivar();
    arenaZonaGolpe->setBrush(Qt::NoBrush);
    apuntar(QPointF(850, 420));
    emit controlesLiberados();

}
void MainWindow::arenaEstablecerDireccion(int horizontal)
{
    arenaJugador->establecerDireccion(QPointF(arenaEstado == EnJuego ? qBound(-1, horizontal, 1) : 0, 0));
}
void MainWindow::arenaSaltar()
{
    if (arenaEstado == EnJuego)
        arenaJugador->saltar();
}
void MainWindow::apuntar(const QPointF& punto)
{
    arenaObjetivoMouse = punto;
    arenaMiraHorizontal->setLine(punto.x() - 7, punto.y(), punto.x() + 7, punto.y());
    arenaMiraVertical->setLine(punto.x(), punto.y() - 7, punto.x(), punto.y() + 7);
}
void MainWindow::arenaMouseMoveEvent(QGraphicsSceneMouseEvent* evento)
{
    apuntar(evento->scenePos());
    evento->accept();
}
void MainWindow::arenaMousePressEvent(QGraphicsSceneMouseEvent* evento)
{
    if (evento->button() == Qt::LeftButton)
    {
        apuntar(evento->scenePos());
        dispararA(arenaObjetivoMouse);
        evento->accept();
    }
    else
        evento->ignore();
}
void MainWindow::dispararA(const QPointF& destino)
{
    if (arenaEstado != EnJuego || arenaEsperaDisparo > 0)
        return;
    for (auto* bala : arenaBalasJugador)
    {
        if (bala->estaActivo())
            continue;
        bala->activar(
            arenaJugador->sceneBoundingRect().center(), destino, false, Directo, ++arenaSiguienteIdentificador);
        emit sonidoSolicitado(Sonido::Disparo);
        arenaEsperaDisparo = 1;
        return;
    }
}
void MainWindow::arenaActivarEscudo()
{
    if (arenaEstado != EnJuego || arenaRecargaEscudo > 0)
        return;
    emit sonidoSolicitado(Sonido::Escudo);
    arenaTiempoEscudo = 1;
    arenaRecargaEscudo = 6;
    arenaEscudo->show();

}
void MainWindow::activarAgilidad()
{
    if (arenaEstado != EnJuego || arenaRecargaAgilidad > 0)
        return;
    emit sonidoSolicitado(Sonido::Camuflaje);
    arenaTiempoAgilidad = arenaDificultad == Dificultad::Facil ? 15 : arenaDificultad == Dificultad::Normal ? 10 : 5;
    arenaTiempoFatiga = 0;
    arenaRecargaAgilidad = arenaDificultad == Dificultad::Facil ? 25 : arenaDificultad == Dificultad::Normal ? 40 : 45;

}
void MainWindow::actualizarHabilidades(qreal dt)
{
    arenaTiempoEscudo = qMax(qreal(0), arenaTiempoEscudo - dt);
    arenaRecargaEscudo = qMax(qreal(0), arenaRecargaEscudo - dt);
    arenaRecargaAgilidad = qMax(qreal(0), arenaRecargaAgilidad - dt);
    if (arenaTiempoAgilidad > 0)
    {
        arenaTiempoAgilidad = qMax(qreal(0), arenaTiempoAgilidad - dt);
        if (arenaTiempoAgilidad < 1e-8)
        {
            arenaTiempoAgilidad = 0;
            arenaTiempoFatiga = arenaDificultad == Dificultad::Facil ? 5 : 10;
        }
    }
    else
        arenaTiempoFatiga = qMax(qreal(0), arenaTiempoFatiga - dt);
    arenaJugador->establecerRapidezPlataformas(arenaTiempoAgilidad > 0 ? 350 : arenaTiempoFatiga > 0 ? 180 : 250);
    arenaEscudo->setVisible(arenaTiempoEscudo > 0);
}
void MainWindow::arenaGolpear()
{
    if (arenaEstado != EnJuego || arenaRecargaGolpe > 0)
        return;
    arenaDanoGolpe = arenaJugador->estaEnSuelo() ? 1 : 2;
    if (!arenaJugador->estaEnSuelo())
        arenaJugador->iniciarPatada();
    arenaTiempoGolpe = 0.18;
    arenaRecargaGolpe = arenaTiempoAgilidad > 0 ? 0.75 : 1.0;
    arenaGolpeUsado = false;
    arenaZonaGolpe->setBrush(QColor(100, 240, 255, 65));
    arenaActualizarGolpe();
    comprobarVictoria();
}
void MainWindow::arenaActualizarGolpe()
{
    if (arenaTiempoGolpe <= 0)
    {
        arenaZonaGolpe->setBrush(Qt::NoBrush);
        return;
    }
    arenaZonaGolpe->setRect(arenaJugador->miraIzquierda() ? QRectF(-22, 14, 36, 28) : QRectF(42, 14, 36, 28));
    if (!arenaGolpeUsado && arenaZonaGolpe->collidesWithItem(arenaPopeye->obtenerImagen()))
    {
        arenaPopeye->recibirDano(arenaDanoGolpe);
        emit sonidoSolicitado(Sonido::Impacto);
        arenaGolpeUsado = true;
    }
}
void MainWindow::arenaActualizarJugador(qreal dt)
{
    const qreal piesAntes = arenaJugador->sceneBoundingRect().bottom();
    arenaJugador->actualizar(dt);
    arenaJugador->setX(qBound(qreal(0), arenaJugador->x(), qreal(904)));
    const QRectF cuerpo = arenaJugador->sceneBoundingRect();
    if (arenaJugador->estaEnSuelo())
    {
        bool apoyado = false;
        for (const QRectF& piso : arenaSuperficies)
            if (cuerpo.center().x() >= piso.left() && cuerpo.center().x() <= piso.right()
                && abs(cuerpo.bottom() - piso.top()) < 0.1)
                apoyado = true;
        if (!apoyado)
            arenaJugador->establecerEnSuelo(false);
    }
    if (!arenaJugador->estaEnSuelo() && arenaJugador->velocidadVerticalActual() >= 0)
    {
        qreal altura = 1e9;
        for (const QRectF& piso : arenaSuperficies)
            if (cuerpo.center().x() >= piso.left() && cuerpo.center().x() <= piso.right()
                && piesAntes <= piso.top() + 0.01 && cuerpo.bottom() >= piso.top())
                altura = qMin(altura, piso.top());
        if (altura < 1e8)
            arenaJugador->aterrizar(altura);
    }
}
void MainWindow::dispararEnemigo(TipoAtaque tipo)
{
    const QPointF origen = arenaPopeye->sceneBoundingRect().center();
    for (auto* bala : arenaBalasEnemigas)
    {
        if (bala->estaActivo())
            continue;
        const qreal rapidez = tipo == Oscilatorio
            ? (arenaDificultad == Dificultad::Facil ? 140 : arenaDificultad == Dificultad::Normal ? 180 : 210)
            : (arenaDificultad == Dificultad::Facil ? 220 : arenaDificultad == Dificultad::Normal ? 280 : 320);
        bala->activar(origen, arenaJugador->sceneBoundingRect().center(), true, tipo, ++arenaSiguienteIdentificador, rapidez);
        arenaPopeye->mostrarDisparo();
        emit sonidoSolicitado(Sonido::Disparo);
        return;
    }
}
void MainWindow::terminarProyectil(Proyectil* bala, ResultadoAtaque resultado)
{
    if (!bala->estaActivo())
        return;
    if (bala->esEnemigo())
    {
        ExperienciaDisparo experiencia = bala->experiencia();
        experiencia.resultado = resultado;
        arenaPopeye->aprender(experiencia);
    }
    bala->desactivar();
}
void MainWindow::arenaRecibirImpacto()
{
    if (arenaInmunidad > 0 || arenaEstado != EnJuego)
        return;
    --arenaCorazones;
    emit sonidoSolicitado(Sonido::Impacto);
    arenaInmunidad = 0.9;
    if (!arenaCorazones)
    {
        arenaEstado = Derrota;
        arenaEsperaTransicion = 1.2;
        arenaEstablecerDireccion(0);
        arenaAviso->hide();
        arenaEscudo->hide();
        for (auto* b : arenaBalasEnemigas)
            b->desactivar();
        for (auto* b : arenaBalasJugador)
            b->desactivar();
        emit controlesLiberados();
    }
}
void MainWindow::actualizarProyectiles(qreal dt)
{
    for (auto* bala : arenaBalasJugador)
    {
        if (!bala->estaActivo())
            continue;
        bala->actualizar(dt);
        if (bala->collidesWithItem(arenaPopeye->obtenerImagen()))
        {
            arenaPopeye->recibirDano(1);
            emit sonidoSolicitado(Sonido::Impacto);
            bala->desactivar();
            continue;
        }
        for (auto* piso : arenaPisos)
            if (bala->collidesWithItem(piso))
            {
                bala->desactivar();
                break;
            }
        if (bala->edadActual() > 5 || !arena->sceneRect().intersects(bala->sceneBoundingRect()))
            bala->desactivar();
    }
    comprobarVictoria();
    if (arenaEstado != EnJuego)
        return;
    for (auto* bala : arenaBalasEnemigas)
    {
        if (!bala->estaActivo())
            continue;
        bala->actualizar(dt, arenaTiempoAgilidad > 0 ? 0.8 : 1);
        bala->observar(arenaJugador->sceneBoundingRect().center());
        if (arenaTiempoEscudo > 0 && bala->collidesWithItem(arenaEscudo))
        {
            terminarProyectil(bala, Bloqueado);
            continue;
        }
        if (bala->collidesWithItem(arenaJugador->obtenerImagen()))
        {
            // Un impacto durante inmunidad tampoco es una evasion del jugador.
            terminarProyectil(bala, arenaInmunidad > 0 ? Bloqueado : Acierto);
            arenaRecibirImpacto();
            continue;
        }
        // En dificil atraviesan el escenario. Perry y su escudo siguen recibiendo impactos.
        if (arenaDificultad != Dificultad::Dificil)
            for (auto* piso : arenaPisos)
                if (bala->collidesWithItem(piso))
                {
                    terminarProyectil(bala, Fallo);
                    break;
                }
        if (bala->edadActual() > 5 || !arena->sceneRect().intersects(bala->sceneBoundingRect()))
            terminarProyectil(bala, Fallo);
    }
}
void MainWindow::comprobarVictoria()
{
    if (arenaEstado != EnJuego || arenaPopeye->resistenciaActual() > 0)
        return;
    arenaEstado = Victoria;
    arenaEsperaTransicion = 1;
    emit victoriaConseguida();
    arenaEstablecerDireccion(0);
    arenaAviso->hide();
    arenaEscudo->hide();
    arenaZonaGolpe->setBrush(Qt::NoBrush);
    arenaJugador->setOpacity(1);
    for (auto* b : arenaBalasEnemigas)
        b->desactivar();
    for (auto* b : arenaBalasJugador)
        b->desactivar();
    emit controlesLiberados();

}
void MainWindow::arenaActualizarPaso(qreal dt)
{
    arenaInmunidad = qMax(qreal(0), arenaInmunidad - dt);
    arenaEsperaDisparo = qMax(qreal(0), arenaEsperaDisparo - dt);
    arenaRecargaGolpe = qMax(qreal(0), arenaRecargaGolpe - dt);
    arenaTiempoGolpe = qMax(qreal(0), arenaTiempoGolpe - dt);
    arenaJugador->setOpacity(arenaInmunidad > 0 ? 0.55 : 1);
    actualizarHabilidades(dt);
    arenaActualizarJugador(dt);
    arenaPopeye->percibir(arenaJugador->sceneBoundingRect().center());
    arenaPopeye->actualizar(dt);
    if (arenaPopeye->necesitaMoverse())
        arenaPopeye->actuar(arenaPopeye->razonar());
    arenaEsperaEnemigo -= dt;
    if (arenaEsperaEnemigo <= 0)
    {
        dispararEnemigo(arenaPopeye->razonar().ataque);
        arenaEsperaEnemigo += arenaDificultad == Dificultad::Facil ? 2.5 : arenaDificultad == Dificultad::Normal ? 1.8 : 1.5;
    }
    if (arenaAvisoEspecial > 0)
    {
        arenaAvisoEspecial = qMax(qreal(0), arenaAvisoEspecial - dt);
        if (arenaAvisoEspecial < 1e-8)
        {
            arenaAvisoEspecial = 0;
            arenaAviso->hide();
            dispararEnemigo(Oscilatorio);
            arenaSiguienteEspecial = 8;
        }
    }
    else
    {
        arenaSiguienteEspecial -= dt;
        if (arenaSiguienteEspecial <= 0)
        {
            arenaAvisoEspecial = 1;
            arenaAviso->show();
            emit sonidoSolicitado(Sonido::Alarma);
        }
    }
    arenaActualizarGolpe();
    actualizarProyectiles(dt);
}
void MainWindow::arenaActualizar(qreal segundos)
{
    if (!isfinite(segundos) || segundos <= 0)
        return;
    if (arenaEstado == Victoria)
    {
        arenaEsperaTransicion -= segundos;
        if (arenaEsperaTransicion <= 0 && !arenaContinuacionEmitida) {
            arenaContinuacionEmitida = true;
            emit combateSuperado();
            return;
        }
        // Al terminar, los personajes aterrizan; no quedan suspendidos.
        qreal restante = qMin(segundos, qreal(0.05));
        while (restante > 1e-9)
        {
            const qreal dt = qMin(restante, ConfiguracionHacienda::pasoMaximo);
            arenaActualizarJugador(dt);
            arenaPopeye->actualizar(dt);
            restante -= dt;
        }
        return;
    }
    if (arenaEstado == Derrota)
    {
        arenaEsperaTransicion -= segundos;
        if (arenaEsperaTransicion <= 0 && !arenaDerrotaEmitida)
        {
            arenaDerrotaEmitida = true;
            emit partidaPerdida();
        }
        return;
    }
    qreal restante = qMin(segundos, qreal(0.05));
    while (restante > 1e-9 && arenaEstado == EnJuego)
    {
        const qreal dt = qMin(restante, ConfiguracionHacienda::pasoMaximo);
        arenaActualizarPaso(dt);
        restante -= dt;
    }

}

void MainWindow::arenaDrawBackground(QPainter* p, const QRectF&)
{
    p->drawPixmap(0, 0, arenaFondo);
}

// ===== Desenlace =====
using namespace std;

void MainWindow::iniciarFinal()
{
    finalJugador = new Jugador(nullptr);
    finalEscobar = new Villano;
    desenlace->setSceneRect(0, 0, 960, 540);
    finalFondo = Sprite::cargar(":/imagenes/interior_hacienda.png", QSize(960, 540));
    desenlace->addRect(0, 460, 960, 80, QPen(QColor("#70594b"), 2), QBrush(QColor("#b39476")));
    desenlace->addItem(finalJugador);
    finalJugador->activarModoPlataformas();
    finalJugador->setZValue(5);
    desenlace->addItem(finalEscobar);
    finalEscudo = new QGraphicsEllipseItem(-10, -10, 76, 64, finalJugador);
    finalEscudo->setPen(QPen(QColor("#60e6ff"), 3));
    finalEscudo->setBrush(QColor(70, 210, 255, 40));
    finalZonaGolpe = new QGraphicsRectItem(finalJugador);
    finalZonaGolpe->setPen(Qt::NoPen);
    finalZonaGolpe->setBrush(Qt::NoBrush);
    for (auto& bala : finalBalas)
    {
        bala = new Proyectil;
        desenlace->addItem(bala);
    }
    for (int i = 0; i < 3; ++i)
    {
        finalAnillos[i] = desenlace->addEllipse(
            0, 0, 96 - i * 18, 132 - i * 18, QPen(QColor("#53e5ef"), 3), QBrush(QColor(54, 80, 180, 75)));
        finalAnillos[i]->setPos(822 + i * 9, 328 + i * 9);
        finalAnillos[i]->setZValue(2);
    }
    finalPanel = desenlace->addRect(0, 0, 800, 260, QPen(QColor("#4cc9c9"), 2), QBrush(QColor(15, 28, 37, 240)));
    finalPanel->setPos(80, 115);
    finalPanel->setZValue(15);
    finalTextoPanel = new QGraphicsTextItem(finalPanel);
    finalTextoPanel->setPos(22, 18);
    finalTextoPanel->setTextWidth(756);
    finalTextoPanel->setDefaultTextColor(QColor("#f1f6f6"));
    finalTextoPanel->setFont(QFont("Arial", 18, QFont::Bold));
    finalReiniciar(6);
}
void MainWindow::finalReiniciar(int corazonesConservados)
{
    finalEstado = Dialogo;
    ultimoEstadoAudioFinal=EnJuego;
    finalCorazones = qBound(1, corazonesConservados, 6);
    finalAceptoTrato = false;
    finalDerrotaEmitida = false;
    finalReinicioEmitido = false;
    finalEspera = 0;
    finalEsperaDisparo = 0;
    finalInmunidad = 0;
    finalTiempoEscudo = 0;
    finalRecargaEscudo = 0;
    finalTiempoGolpe = 0;
    finalRecargaGolpe = 0;
    finalTiempoPortal = 0;
    finalJugador->restablecer();
    finalJugador->establecerRapidezPlataformas(250);
    finalJugador->setPos(260, 416);
    finalJugador->aterrizar(460);
    finalJugador->setOpacity(1);
    finalJugador->show();
    finalEscobar->reiniciar();
    finalEscudo->hide();
    limpiarBalas();
    for (auto* anillo : finalAnillos)
        anillo->hide();
    emit controlesLiberados();
    actualizarPanel();
    finalPublicarInformacion();
}
bool MainWindow::permiteMovimiento() const
{
    return finalEstado == Advertencia || finalEstado == Combate;
}
void MainWindow::finalEstablecerDireccion(int direccion)
{
    finalJugador->establecerDireccion(QPointF(permiteMovimiento() ? qBound(-1, direccion, 1) : 0, 0));
}
void MainWindow::finalSaltar()
{
    if (permiteMovimiento())
        finalJugador->saltar();
}
void MainWindow::continuar()
{
    if (finalEstado == Dialogo)
    {
        finalEstado = Eleccion;
        actualizarPanel();
        finalPublicarInformacion();
    }
    else if (finalEstado == Combate)
        finalGolpear();
    else if (finalEstado == Victoria && !finalReinicioEmitido)
    {
        finalReinicioEmitido = true;
        emit reinicioSolicitado();
    }
}
void MainWindow::elegir(bool aceptarTrato)
{
    if (finalEstado != Eleccion)
        return; // Una sola decision por desenlace.
    finalAceptoTrato = aceptarTrato;
    if (!aceptarTrato)
    {
        empezarEntrega();
        return;
    }
    // Perry se da la vuelta, pero el aviso deja al jugador reaccionar.
    finalJugador->establecerDireccion(QPointF(-1, 0));
    finalJugador->establecerDireccion(QPointF());
    finalEscobar->cambiarPose(Villano::Apuntando);
    finalEstado = Advertencia;
    emit sonidoSolicitado(Sonido::Alarma);
    finalEspera = 1.2;
    emit controlesLiberados();
    actualizarPanel();
    finalPublicarInformacion();
}
void MainWindow::finalActivarEscudo()
{
    if (!permiteMovimiento() || finalRecargaEscudo > 0)
        return;
    finalTiempoEscudo = 1;
    emit sonidoSolicitado(Sonido::Escudo);
    finalRecargaEscudo = 6;
    finalEscudo->show();
    finalPublicarInformacion();
}
void MainWindow::finalGolpear()
{
    if (finalEstado != Combate || finalJugador->estaEnSuelo() || finalRecargaGolpe > 0)
        return;
    finalJugador->iniciarPatada();
    finalTiempoGolpe = 0.20;
    finalRecargaGolpe = 0.45;
    finalActualizarGolpe();
}
void MainWindow::finalActualizarGolpe()
{
    if (finalEstado != Combate || finalTiempoGolpe <= 0 || finalJugador->estaEnSuelo())
        return;
    finalZonaGolpe->setRect(finalJugador->miraIzquierda() ? QRectF(-22, 26, 36, 18) : QRectF(42, 26, 36, 18));
    if (finalZonaGolpe->collidesWithItem(finalEscobar->obtenerCabeza()))
    {
        finalTiempoGolpe = 0;
        finalEscobar->cambiarPose(Villano::Incapacitado);
        emit sonidoSolicitado(Sonido::Impacto);
        empezarEntrega();
    }
}
void MainWindow::finalActualizarJugador(qreal dt)
{
    finalJugador->actualizar(dt);
    finalJugador->setX(qBound(qreal(0), finalJugador->x(), qreal(904)));
    if (!finalJugador->estaEnSuelo() && finalJugador->velocidadVerticalActual() >= 0
        && finalJugador->sceneBoundingRect().bottom() >= 460)
        finalJugador->aterrizar(460);
}
void MainWindow::finalDisparar()
{
    const QPointF origen = finalEscobar->origenDisparo();
    const QPointF destino = finalJugador->sceneBoundingRect().center();
    for (auto* bala : finalBalas)
    {
        if (bala->estaActivo())
            continue;
        bala->activar(origen, destino, 520);
        emit sonidoSolicitado(Sonido::Disparo);
        const QPointF diferencia = destino - origen;
        bala->setRotation(qRadiansToDegrees(atan2(diferencia.y(), diferencia.x())) + 90);
        return;
    }
}
void MainWindow::finalRecibirImpacto()
{
    if (finalEstado != Combate || finalInmunidad > 0)
        return;
    --finalCorazones;
    emit sonidoSolicitado(Sonido::Impacto);
    finalInmunidad = 0.9;
    if (!finalCorazones)
    {
        finalEstado = Derrota;
        emit sonidoSolicitado(Sonido::Derrota);
        finalEspera = 1.5;
        limpiarBalas();
        finalEscudo->hide();
        finalJugador->establecerDireccion(QPointF());
        emit controlesLiberados();
        actualizarPanel();
    }
    finalPublicarInformacion();
}
void MainWindow::actualizarBalas(qreal dt)
{
    for (auto* bala : finalBalas)
    {
        if (!bala->estaActivo())
            continue;
        bala->actualizar(dt);
        if (finalTiempoEscudo > 0 && bala->collidesWithItem(finalEscudo))
            bala->desactivar();
        else if (bala->collidesWithItem(finalJugador->obtenerImagen()))
        {
            bala->desactivar();
            finalRecibirImpacto();
        }
        else if (!desenlace->sceneRect().intersects(bala->sceneBoundingRect()) || bala->y() > 460)
            bala->desactivar();
    }
}
void MainWindow::limpiarBalas()
{
    for (auto* bala : finalBalas)
        bala->desactivar();
}
void MainWindow::empezarEntrega()
{
    finalEstado = Entrega;
    finalEspera = 1.5;
    finalTiempoGolpe = 0;
    limpiarBalas();
    finalEscudo->hide();
    finalJugador->setOpacity(1);
    finalJugador->establecerDireccion(QPointF());
    if (!finalAceptoTrato)
        finalEscobar->cambiarPose(Villano::DePie);
    emit controlesLiberados();
    actualizarPanel();
    finalPublicarInformacion();
}
void MainWindow::empezarPortal()
{
    finalEstado = Portal;
    finalEscobar->hide();
    for (auto* anillo : finalAnillos)
        anillo->show();
    actualizarPanel();
    finalPublicarInformacion();
}
void MainWindow::terminar()
{
    finalEstado = Victoria;
    emit sonidoSolicitado(Sonido::Victoria);
    finalJugador->hide();
    finalJugador->establecerDireccion(QPointF());
    actualizarPanel();
    finalPublicarInformacion();
    emit controlesLiberados();
    iniciarCinematicaFinal();

}
void MainWindow::finalActualizarPaso(qreal dt)
{
    if (finalEstado == Dialogo || finalEstado == Eleccion || finalEstado == Victoria)
        return;
    if (finalEstado == Derrota)
    {
        finalEspera -= dt;
        finalActualizarJugador(dt);
        if (finalEspera <= 0 && !finalDerrotaEmitida)
        {
            finalDerrotaEmitida = true;
            emit juegoPerdido();
        }
        return;
    }
    if (finalEstado == Entrega)
    {
        finalActualizarJugador(dt);
        finalEspera -= dt;
        if (finalEspera <= 0)
            empezarPortal();
        return;
    }
    if (finalEstado == Portal)
    {
        finalTiempoPortal += dt;
        for (int i = 0; i < 3; ++i)
            finalAnillos[i]->setOpacity(0.65 + 0.3 * sin(finalTiempoPortal * 5 + i));
        const qreal distancia = 870 - finalJugador->sceneBoundingRect().center().x();
        finalJugador->establecerDireccion(QPointF(distancia > 0 ? 1 : -1, 0));
        finalActualizarJugador(dt);
        if (abs(distancia) < 8 && finalJugador->estaEnSuelo())
            terminar();
        return;
    }
    finalInmunidad = qMax(qreal(0), finalInmunidad - dt);
    finalTiempoEscudo = qMax(qreal(0), finalTiempoEscudo - dt);
    finalRecargaEscudo = qMax(qreal(0), finalRecargaEscudo - dt);
    finalTiempoGolpe = qMax(qreal(0), finalTiempoGolpe - dt);
    finalRecargaGolpe = qMax(qreal(0), finalRecargaGolpe - dt);
    finalEscudo->setVisible(finalTiempoEscudo > 0);
    finalJugador->setOpacity(finalInmunidad > 0 ? 0.55 : 1);
    finalActualizarJugador(dt);
    finalEscobar->mirarHacia(finalJugador->sceneBoundingRect().center().x());
    if (finalEstado == Advertencia)
    {
        finalEspera -= dt;
        if (finalEspera <= 0)
        {
            finalEstado = Combate;
            finalEsperaDisparo = 0;
            actualizarPanel();
        }
        return;
    }
    finalActualizarGolpe();
    if (finalEstado != Combate)
        return;
    finalEsperaDisparo -= dt;
    if (finalEsperaDisparo <= 0)
    {
        finalDisparar();
        finalEsperaDisparo += 0.9;
    }
    actualizarBalas(dt);
}
void MainWindow::finalActualizar(qreal segundos)
{
    if (!isfinite(segundos) || segundos <= 0)
        return;
    qreal restante = qMin(segundos, qreal(0.05));
    while (restante > 1e-9)
    {
        const qreal dt = qMin(restante, ConfiguracionHacienda::pasoMaximo);
        finalActualizarPaso(dt);
        restante -= dt;
    }
    finalPublicarInformacion();
}

void MainWindow::actualizarPanel()
{
    QString texto;
    if (finalEstado == Dialogo)
        texto = "DIMENSIONADOR RECUPERADO\n\nPerry: Te llevare a la carcel antes de volver a casa.\n\n[Enter] "
                "Continuar";
    else if (finalEstado == Eleccion)
        texto = "LA OFERTA DE ESCOBAR\n\nEscobar: Dejame libre. Te dare riqueza, poder y beneficios para tus "
                "duenos.\n\n[1] Rechazar el trato       [2] Aceptar el trato\nAceptar pone en riesgo toda la "
                "mision.";
    else if (finalEstado == Advertencia)
        texto = "TRAICION!\n\nEscobar aprovecha que Perry se da la vuelta y levanta su arma.\n\nA/D: moverse "
                "  W: saltar   E: escudo";
    else if (finalEstado == Entrega)
        texto = finalAceptoTrato
            ? "ESCOBAR INCAPACITADO\n\nPerry supera la traicion y lo entrega a las autoridades."
            : "TRATO RECHAZADO\n\nPerry entrega a Escobar a las autoridades y conserva el dimensionador.";
    else if (finalEstado == Victoria)
        texto = "MISION COMPLETADA\n\nEscobar esta bajo custodia. Perry regreso a su dimension.\n\nGracias "
                "por jugar Perry: Operacion Medellin.\n[Enter] Nueva partida";
    else if (finalEstado == Derrota)
        texto = "MISION FALLIDA\n\nPerry fue capturado tras la traicion.\nEl juego comenzara de nuevo desde "
                "la casa.";
    finalPanel->setVisible(!texto.isEmpty());
    finalTextoPanel->setPlainText(texto);
}
void MainWindow::finalPublicarInformacion()
{
    if (!enDesenlace || finalEstado == ultimoEstadoAudioFinal) return;
    ultimoEstadoAudioFinal=finalEstado;
    if (finalEstado==Combate || finalEstado==Advertencia) establecerMusica(Sonido::Accion);
    else if (finalEstado!=Dialogo && finalEstado!=Eleccion) establecerMusica(Sonido::Sigilo);
}
void MainWindow::finalDrawBackground(QPainter* p, const QRectF&)
{
    p->drawPixmap(0, 0, finalFondo);
}

// ===== Hacienda =====
using namespace std;
using namespace ConfiguracionHacienda;

void MainWindow::iniciarRio()
{
    rioJugador = new Jugador(nullptr);
    rioTexturaAgua = Sprite::cargar(":/imagenes/agua_hacienda.png",QSize(384,96));
    rioFondoPanoramico = Sprite::cargar(":/imagenes/panorama_hacienda.png",QSize(1620,540));
    hacienda->setSceneRect(0, 0, anchoMapa, 540);
    rioPlataformas.reserve(14);
    const auto agregar = [this](Objeto *p) { rioPlataformas.push_back(p); hacienda->addItem(p); };
    // En el sprite, la linea del agua queda 32 px debajo del lomo.
    // Todos comparten la misma altura del rio; el apoyo baja con el dibujo.
    const qreal alturaLomo = alturaAgua - 32.0;
    agregar(new Objeto(Objeto::Rol::Plataforma, 0, 420, 300));
    agregar(new Objeto(Objeto::Rol::Hipopotamo, 400, alturaLomo));
    agregar(new Objeto(Objeto::Rol::Hipopotamo, 590, alturaLomo));
    agregar(new Objeto(Objeto::Rol::Hipopotamo, 780, alturaLomo));
    agregar(new Objeto(Objeto::Rol::Plataforma, 990, 420, 260));
    agregar(new Objeto(Objeto::Rol::Hipopotamo, 1380, alturaLomo));
    agregar(new Objeto(Objeto::Rol::Hipopotamo, 1580, alturaLomo));
    agregar(new Objeto(Objeto::Rol::Hipopotamo, 1790, alturaLomo));
    agregar(new Objeto(Objeto::Rol::Plataforma, 2010, 420, 240));
    agregar(new Objeto(Objeto::Rol::Hipopotamo, 2370, alturaLomo));
    agregar(new Objeto(Objeto::Rol::Hipopotamo, 2560, alturaLomo));
    agregar(new Objeto(Objeto::Rol::Plataforma, 2780, 420, 320));
    agregar(new Objeto(Objeto::Rol::Plataforma, 3460, 420, 260));
    agregar(new Objeto(Objeto::Rol::Plataforma, 4080, 420, 400));
    rioLianas[0] = new Liana(QPointF(3280,100), longitudLiana, -amplitudLiana);
    rioLianas[1] = new Liana(QPointF(3900,100), longitudLiana, amplitudLiana);
    for (auto *liana : rioLianas) hacienda->addItem(liana);
    hacienda->addItem(rioJugador);
    rioJugador->activarModoPlataformas();
    rioJugador->setZValue(5);
    rioReiniciar();
}

void MainWindow::rioEstablecerDificultad(Dificultad nueva)
{
    rioDificultad = nueva;
    const qreal fases[] = {0, 7.7, 6.9, 0.4, 8.1, 7.3, 0.8, 0};
    int indice = 0;
    for (auto *p : rioPlataformas)
        if (auto *hip = p->esHipopotamo() ? p : nullptr)
            hip->configurarCiclo(nueva != Dificultad::Facil, fases[indice++],
                                  nueva == Dificultad::Dificil ? 1.3 : 1.0);
}
void MainWindow::rioReiniciar()
{
    rioVidas = vidasIniciales;
    rioDesplazamientoAgua = 0;
    rioRioCompletado = false;
    for (auto *liana : rioLianas) liana->reiniciar();
    rioPuntoSeguro = QPointF(100, 420 - rioJugador->boundingRect().height());
    for (auto *p : rioPlataformas) p->reiniciar();
    reaparecer();
}

void MainWindow::reaparecer()
{
    rioEstado = EnJuego;
    rioEspera = 0;
    if (rioLianaActual) rioLianaActual->establecerOcupada(false);
    rioLianaActual = nullptr;
    rioBuscandoAgarre = false;
    rioBloqueoAgarre = 0;
    rioJugador->restablecer();
    rioJugador->setPos(rioPuntoSeguro);
    rioJugador->setVisible(true);
    rioApoyo = nullptr;
    for (auto *p : rioPlataformas) {
        if (p->esHipopotamo()) continue;
        const QRectF r = p->superficie();
        if (rioJugador->x() >= r.left() && rioJugador->x() + rioJugador->boundingRect().width() <= r.right()) {
            rioApoyo = p;
            rioJugador->aterrizar(r.top());
            break;
        }
    }
    emit controlesLiberados();

}

void MainWindow::rioEstablecerDireccion(int horizontal)
{
    rioJugador->establecerDireccion(QPointF(rioEstado == EnJuego ? qBound(-1, horizontal, 1) : 0, 0));
}
void MainWindow::rioSaltar()
{
    if (rioEstado != EnJuego) return;
    if (rioLianaActual) {
        rioJugador->iniciarVuelo(rioLianaActual->velocidadTangencial());
        rioLianaActual->establecerOcupada(false);
        rioLianaActual = nullptr;
        rioBloqueoAgarre = pausaReagarre;

        return;
    }
    // Comprueba tambien el apoyo actual: no permite saltar cuando acaba de hundirse.
    if (rioApoyo && rioApoyo->permiteApoyo()) {
        rioJugador->saltar();
        rioApoyo = nullptr;
    }
}
void MainWindow::rioActualizar(qreal segundos)
{
    if (!isfinite(segundos) || segundos <= 0 || rioEstado == Completado) return;
    if (rioEstado == Recuperando) {
        rioEspera -= segundos;
        if (rioEspera <= 0) {
            if (rioVidas == 0) rioReiniciar();
            else reaparecer();
        }
        return;
    }
    // Limita retrasos puntuales y subdivide para evitar atravesar las superficies.
    qreal restante = qMin(segundos, qreal(0.05));
    while (restante > 1e-9 && rioEstado == EnJuego) {
        const qreal dt = qMin(restante, pasoMaximo);
        rioActualizarPaso(dt);
        restante -= dt;
    }
    rioDesplazamientoAgua = fmod(rioDesplazamientoAgua + 10*qMin(segundos,qreal(0.05)),
                              qreal(rioTexturaAgua.width()));
    // Se reutiliza el temporizador del juego; solo se repinta la franja de agua.
    hacienda->update(QRectF(0,alturaAgua,anchoMapa,75));

}

void MainWindow::rioActualizarPaso(qreal dt)
{
    for (auto *p : rioPlataformas) p->actualizar(dt);
    for (auto *liana : rioLianas) liana->actualizar(dt);
    rioBloqueoAgarre = qMax(qreal(0), rioBloqueoAgarre - dt);
    if (rioLianaActual) {
        rioJugador->setPos(rioLianaActual->puntoAgarre() - desplazamientoManos());
        return;
    }
    if (rioApoyo && !rioApoyo->permiteApoyo()) {
        rioApoyo = nullptr;
        rioJugador->establecerEnSuelo(false);
    }
    const QRectF anterior = rioJugador->sceneBoundingRect();
    rioJugador->actualizar(dt);
    rioJugador->setX(qBound(qreal(0), rioJugador->x(), anchoMapa - anterior.width()));
    QRectF actual = rioJugador->sceneBoundingRect();
    // El centro de los pies debe seguir encima; la cola no sostiene a Perry.
    const qreal centroPies = actual.center().x();
    if (rioApoyo) {
        const QRectF r = rioApoyo->superficie();
        if (centroPies <= r.left() || centroPies >= r.right()) {
            rioApoyo = nullptr;
            rioJugador->establecerEnSuelo(false);
        }
    }
    if (!rioApoyo && rioJugador->velocidadVerticalActual() >= 0) {
        Objeto *aterrizaje = nullptr;
        qreal altura = 1e9;
        for (auto *p : rioPlataformas) {
            if (!p->permiteApoyo()) continue;
            const QRectF r = p->superficie();
            if (centroPies <= r.left() || centroPies >= r.right()) continue;
            // Solo se aterriza descendiendo desde arriba; no se pega a los laterales.
            if (anterior.bottom() <= r.top() + 0.01 && actual.bottom() >= r.top()
                && r.top() < altura) { aterrizaje = p; altura = r.top(); }
        }
        if (aterrizaje) {
            rioApoyo = aterrizaje;
            rioJugador->aterrizar(altura);
            if (!rioApoyo->esHipopotamo())
                rioPuntoSeguro = QPointF(rioApoyo->x() + 40, altura - rioJugador->boundingRect().height());
        }
    }
    intentarAgarrar();
    if (rioLianaActual) return;
    if (!rioRioCompletado && rioApoyo == rioPlataformas[11] && rioJugador->x() >= 2840) {
        rioRioCompletado = true;
    }
    if (rioJugador->sceneBoundingRect().bottom() > alturaAgua) { perderVida(); return; }
    if (rioApoyo == rioPlataformas.back() && rioJugador->x() >= 4200) {
        rioEstado = Completado;
        emit sonidoSolicitado(Sonido::Victoria);
        rioEstablecerDireccion(0);
        emit controlesLiberados();

        emit lianasSuperadas();
    }
}

void MainWindow::perderVida()
{
    if (rioEstado != EnJuego) return;
    if (rioLianaActual) rioLianaActual->establecerOcupada(false);
    rioLianaActual = nullptr;
    rioBuscandoAgarre = false;
    --rioVidas;
    if (rioVidas == 0) emit vidasAgotadas();
    emit sonidoSolicitado(Sonido::Impacto);
    rioEstado = Recuperando;
    rioEspera = 1.2;
    rioApoyo = nullptr;
    rioJugador->establecerDireccion(QPointF());
    rioJugador->setVisible(false);
    emit controlesLiberados();

}

Jugador *MainWindow::rioObtenerJugador() const { return rioJugador; }
const vector<Objeto *> &MainWindow::obtenerPlataformas() const { return rioPlataformas; }
MainWindow::Estado MainWindow::rioObtenerEstado() const { return rioEstado; }
int MainWindow::vidasRestantes() const { return rioVidas; }

void MainWindow::rioDrawBackground(QPainter *p, const QRectF &rect)
{
    // El panorama se desplaza mas despacio que Perry (paralaje).
    // Usamos la vista completa: una repintada parcial no mueve el fondo.
    QRectF zonaVisible = rect;
    if (!hacienda->views().isEmpty()) {
        QGraphicsView *vista = hacienda->views().first();
        zonaVisible = vista->mapToScene(vista->viewport()->rect()).boundingRect();
    }
    const qreal anchoVisible = qMin(hacienda->sceneRect().width(), zonaVisible.width());
    const qreal recorridoCamara = qMax(qreal(0), hacienda->sceneRect().width()-anchoVisible);
    const qreal inicio = qBound(qreal(0), zonaVisible.left(), recorridoCamara);
    const qreal anchoFondo = qMax(qreal(rioFondoPanoramico.width()), anchoVisible);
    const qreal proporcion = recorridoCamara>0 ? inicio/recorridoCamara : 0;
    const qreal desplazamientoFondo = proporcion*(anchoFondo-anchoVisible);
    p->drawPixmap(QRectF(inicio-desplazamientoFondo,0,anchoFondo,540),
                  rioFondoPanoramico,QRectF(rioFondoPanoramico.rect()));
    const QRectF zonaAgua = rect.intersected(QRectF(0,alturaAgua,anchoMapa,75));
    if (!zonaAgua.isEmpty()) {
        p->drawTiledPixmap(zonaAgua,rioTexturaAgua,
                          QPointF(zonaAgua.left()+rioDesplazamientoAgua,zonaAgua.top()-alturaAgua));
        p->setPen(QPen(QColor("#a2e3da"),2));
        p->drawLine(QPointF(zonaAgua.left(),alturaAgua),QPointF(zonaAgua.right(),alturaAgua));
    }
    p->setPen(QPen(QColor("#4b4a2e"),14,Qt::SolidLine,Qt::RoundCap));
    for (auto *liana : rioLianas) {
        const QPointF anclaje = liana->pos();
        p->drawLine(anclaje + QPointF(-210,-20), anclaje + QPointF(100,-20));
        p->drawLine(anclaje + QPointF(0,-20),anclaje);
    }
    p->setFont(QFont("Arial", 12, QFont::Bold));
    p->setPen(QColor("#244e49"));
    // Placas claras para leer las indicaciones sobre el paisaje.
    p->fillRect(QRectF(4110, 285, 320, 85), QColor(255,249,222,210));
    p->drawText(QRectF(4110, 285, 320, 85), Qt::AlignCenter, "ENTRADA VIGILADA");
    p->fillRect(QRectF(2790, 285, 290, 85), QColor(255,249,222,210));
    p->drawText(QRectF(2790, 285, 290, 85), Qt::AlignCenter, "LIANAS\nW + mantener ESPACIO");
}

QPointF MainWindow::desplazamientoManos() const
{
    return QPointF(rioJugador->boundingRect().width()/2, 8);
}
void MainWindow::establecerAgarre(bool activo)
{
    rioBuscandoAgarre = activo && rioEstado == EnJuego && !rioLianaActual;
    if (rioBuscandoAgarre) intentarAgarrar();
}
bool MainWindow::estaEnLiana() const { return rioLianaActual != nullptr; }
const array<Liana *,2> &MainWindow::obtenerLianas() const { return rioLianas; }
void MainWindow::intentarAgarrar()
{
    if (!rioBuscandoAgarre || rioBloqueoAgarre > 0 || rioJugador->estaEnSuelo()) return;
    const QPointF manos = rioJugador->pos() + desplazamientoManos();
    for (auto *liana : rioLianas) {
        const QPointF diferencia = liana->puntoAgarre() - manos;
        if (QPointF::dotProduct(diferencia,diferencia) > radioAgarre*radioAgarre) continue;
        rioApoyo = nullptr;
        rioJugador->iniciarVuelo(QPointF());
        rioLianaActual = liana;
        rioBuscandoAgarre = false;
        liana->establecerOcupada(true);
        rioJugador->setPos(liana->puntoAgarre() - desplazamientoManos());
        return;
    }
}

void MainWindow::actualizarFondo()
{
    if (!vista || enMenu) return;
    QGraphicsScene *s = vista->scene();
    QGraphicsPixmapItem **item = nullptr;
    if (s && s == carretera) item = &fondoCarretera;
    else if (s && s == hacienda) item = &fondoRio;
    else if (s && s == entrada) item = &fondoEntrada;
    else if (s && s == arena) item = &fondoArena;
    else if (s && s == desenlace) item = &fondoFinal;
    if (!item) return;
    if (*item && (s == arena || s == desenlace)) return;
    if (*item && s == entrada && fondoEntradaEstado == entradaEstado) return;
    if (*item && s == carretera && carreteraEstado == Llegada && fondoCarreteraEstado == Llegada) return;
    if (s == entrada) fondoEntradaEstado = entradaEstado;
    if (s == carretera) fondoCarreteraEstado = carreteraEstado;
    QRect region = s->sceneRect().toAlignedRect();
    if (s == hacienda)
        region = vista->mapToScene(vista->viewport()->rect()).boundingRect().toAlignedRect().adjusted(-2,0,2,0).intersected(region);
    if (region.isEmpty()) return;
    QPixmap fondo(region.size());
    fondo.fill(QColor("#17222b"));
    {
        QPainter p(&fondo); p.translate(-region.topLeft());
        if (s == carretera) carreteraDrawBackground(&p, region);
        else if (s == hacienda) rioDrawBackground(&p, region);
        else if (s == entrada) entradaDrawBackground(&p, region);
        else if (s == arena) arenaDrawBackground(&p, region);
        else finalDrawBackground(&p, region);
    }
    if (!*item) {
        *item = s->addPixmap(fondo);
        (*item)->setZValue(-1000);
        (*item)->setAcceptedMouseButtons(Qt::NoButton);
        (*item)->setShapeMode(QGraphicsPixmapItem::BoundingRectShape);
    } else (*item)->setPixmap(fondo);
    (*item)->setPos(region.topLeft());
}
