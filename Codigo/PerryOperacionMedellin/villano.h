#ifndef VILLANO_H
#define VILLANO_H
#include "mainwindow.h"
#include "proyectil.h"
#include <deque>
#include "personaje.h"
#include <QList>
#include <QPixmap>
#include <QPointF>
#include <QRandomGenerator>
#include <array>
#include <utility>
#include <vector>
using namespace std;

// Memoria y decision del agente inteligente.
struct MemoriaCombate
{
    array<array<int, 3>, 3> intentos { };
    array<array<int, 3>, 3> aciertos { };
    deque<int> evasiones; // Como maximo cinco observaciones.
    deque<bool> ultimosAciertos; // Como maximo cinco resultados validos.
    deque<int> identificadores; // Evita contabilizar dos veces un disparo.
    int bloqueados = 0;
    int experiencias = 0;
};
struct DecisionPopeye
{
    int destino = -1;
    TipoAtaque ataque = Directo;
};

class Jugador;
class MainWindow;
class QGraphicsPathItem;
class QGraphicsRectItem;

class Villano : public Personaje
{
    Q_OBJECT

public:
    enum Estado { Patrullando, Persiguiendo, Investigando, Acercandose, Sorprendido, Atacando, Inconsciente };
    enum Tactica { Mantener, Acercarse, Retirarse };
    enum Pose { Sentado, DePie, Apuntando, Incapacitado };
public:
    enum class Rol { GuardiaCasa, Escolta, Popeye, Escobar };
    Villano(const MainWindow*, const Jugador*, const QList<QPointF>&);
    explicit Villano(qreal posicionInicial);
    Villano(const vector<QRectF>&, const vector<QPointF>&);
    Villano();
    Rol rolActual() const { return rolEnemigo; }
    void actualizar(qreal segundos) override;
    QRectF boundingRect() const override;
    void paint(QPainter *, const QStyleOptionGraphicsItem *, QWidget *) override;
    void reiniciar(int vidasIniciales = 10);
    Estado obtenerEstado() const;
    void cambiarEstado(Estado nuevo);
    QGraphicsRectItem *obtenerCabeza() const;
private:
    const Rol rolEnemigo;

signals:
    void estadoCambiado();
    void jugadorDetectado(const QPointF& posicion);
    // === Villano: estado e implementacion de este rol ===
public:

    void guardiaActualizar(qreal segundosTranscurridos) ;
    void guardiaPaint(QPainter* pintor, const QStyleOptionGraphicsItem* opciones, QWidget* widget) ;
    void restablecer();
    void establecerAlarma(bool activa);
    void establecerDificultad(Dificultad nueva);
    void recibirAviso(const QPointF& posicionVista);
    Estado guardiaObtenerEstado() const;
    bool puedeVerJugador() const;
    qreal radioDeteccion() const;

private slots:
    void responderCamuflaje(bool activo);

private:
    array<array<QPixmap, 2>, 4> guardiaSprites;
    qreal guardiaPasoAnimacion = 0;
    void mostrarSpriteActual();
    QPointF centro() const;
    void guardiaCambiarEstado(Estado nuevoEstado);
    void comprobarJugador();
    void irHacia(const QPointF& destino);
    bool revisarSiguienteSector();
    void seguirRuta(qreal segundosTranscurridos);
    void actualizarCono(bool forzar = false);

    const MainWindow* guardiaNivel = nullptr;
    const Jugador* guardiaJugador = nullptr;
    const QList<QPointF> guardiaPatrulla;
    QList<QPointF> guardiaCamino;
    int guardiaIndicePatrulla = 0;
    int guardiaPasoRuta = 0;
    Estado guardiaEstado = Patrullando;
    bool guardiaAlarma = false;
    PerfilGuardia guardiaPerfil;
    int guardiaSectorBusqueda = 0;
    QPointF guardiaDireccionVista { 1, 0 };
    QPointF guardiaUltimaPosicionConocida;
    qreal guardiaEsperaPercepcion = 0.0;
    qreal guardiaEsperaBusqueda = 0.0;
    qreal guardiaEsperaPatrulla = 0.0;

    QGraphicsPathItem* guardiaCono = nullptr;
    static constexpr int guardiaCantidadRayos = 19;
    array<QPointF, guardiaCantidadRayos> guardiaDireccionesRayos;
    QPointF guardiaUltimaPosicionCono;
    QPointF guardiaUltimaDireccionCono;
    qreal guardiaUltimoRadioCono = -1.0;
    Estado guardiaUltimoEstadoCono = Patrullando;
    bool guardiaUltimaAlarmaCono = false;

    // === GuardiaEntrada: estado e implementacion de este rol ===
public:

    QRectF escoltaBoundingRect() const ;
    void escoltaPaint(QPainter *, const QStyleOptionGraphicsItem *, QWidget *) ;
    void escoltaActualizar(qreal segundos) ;
    void seguir(qreal posicionJugador, qreal segundos);
    void escoltaCambiarEstado(Estado nuevoEstado);
    void escoltaReiniciar();
    Estado escoltaObtenerEstado() const { return escoltaEstado; }
    bool estaActivo() const { return escoltaEstado != Inconsciente; }
    bool miraIzquierda() const { return escoltaIzquierda; }
    QGraphicsRectItem *escoltaObtenerCabeza() const { return escoltaCabeza; }
private:
    void mostrarSprite();
    array<array<QPixmap,2>,2> escoltaFotogramas;
    QGraphicsRectItem *escoltaCabeza = nullptr; // Item hijo: lo libera el guardia.
    qreal escoltaInicio = 0;
    qreal escoltaTiempoAnimacion = 0;
    bool escoltaIzquierda = true;
    bool escoltaCaminando = false;
    Estado escoltaEstado = Acercandose;

    // === Popeye: estado e implementacion de este rol ===
public:
    static constexpr int resistenciaMaxima = 10;

    QRectF popeyeBoundingRect() const ;
    void popeyeActualizar(qreal segundos) ;
    void popeyeReiniciar(int vidasIniciales = resistenciaMaxima);
    void percibir(const QPointF& posicionJugador);
    DecisionPopeye razonar();
    void actuar(const DecisionPopeye& decision);
    void aprender(const ExperienciaDisparo& experiencia);
    void recibirDano(int cantidad);
    bool estaEnSuelo() const
    {
        return popeyeEnSuelo;
    }
    bool necesitaMoverse() const
    {
        return popeyeEnSuelo && popeyeEsperaMovimiento <= 0 && popeyeResistencia > 0;
    }
    bool puedeSaltarA(int destino) const;
    int resistenciaActual() const
    {
        return popeyeResistencia;
    }
    void mostrarDisparo();
    qreal preferenciaAtaque(TipoAtaque tipo, int distancia) const;
    Tactica tacticaActual() const
    {
        return popeyeTactica;
    }
    const MemoriaCombate& memoriaActual() const
    {
        return popeyeMemoria;
    }
    qreal retiradaRestante() const
    {
        return popeyeTiempoRetirada;
    }

private:
    qreal duracionSalto(const QPointF& destino) const;
    void popeyeActualizarSprite();
    // Geometria inmutable de la arena, copiada al construir Popeye.
    const vector<QRectF> popeyeSuperficies;
    const vector<QPointF> popeyeDestinos;
    array<array<QPixmap, 4>, 2> popeyeFotogramas;
    MemoriaCombate popeyeMemoria;
    QRandomGenerator popeyeAleatorio { 73 };
    QPointF popeyeObjetivo, popeyeVelocidadSalto;
    bool popeyeEnSuelo = true, popeyeIzquierda = true;
    int popeyeResistencia = resistenciaMaxima;
    qreal popeyeReloj = 0, popeyeEsperaMovimiento = 2, popeyePoseDisparo = 0;
    qreal popeyeTiempoRetirada = 0, popeyeBloqueoRetirada = 0;
    deque<pair<qreal, int>> popeyeDanosRecientes;
    Tactica popeyeTactica = Mantener;

    // === Escobar: estado e implementacion de este rol ===
public:

    QRectF escobarBoundingRect() const ;
    void escobarActualizar(qreal segundos) ;
    void cambiarPose(Pose nuevaPose);
    void mirarHacia(qreal posicionX);
    void escobarReiniciar();
    QPointF origenDisparo() const;
    QGraphicsRectItem* escobarObtenerCabeza() const
    {
        return escobarCabeza;
    }
    Pose poseActual() const
    {
        return escobarPose;
    }

private:
    void escobarActualizarSprite();
    array<array<QPixmap, 4>, 2> escobarFotogramas;
    QGraphicsRectItem* escobarCabeza = nullptr; // Item hijo; lo libera el personaje.
    Pose escobarPose = Sentado;
    bool escobarIzquierda = true;

};
#endif
