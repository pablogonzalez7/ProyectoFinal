// ===== Villano =====
#include "villano.h"
#include "sprite.h"
#include "configuracion.h"
#include "jugador.h"
#include "mainwindow.h"

#include <QBrush>
#include <QColor>
#include <QGraphicsPathItem>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QtMath>
#include <stdexcept>
#include <cmath>

using namespace std;

namespace
{
qreal longitudCuadrada(const QPointF& p) { return p.x() * p.x() + p.y() * p.y(); }
}

Villano::Villano(const MainWindow* nivelActual, const Jugador* objetivo, const QList<QPointF>& puntosPatrulla)
    : Personaje(ConfiguracionCasa::rapidezPatrulla), rolEnemigo(Rol::GuardiaCasa)
    , guardiaNivel(nivelActual)
    , guardiaJugador(objetivo)
    , guardiaPatrulla(puntosPatrulla)
    , guardiaCono(new QGraphicsPathItem(this))
{
    if (!guardiaNivel || !guardiaJugador || guardiaPatrulla.size() < 2)
    {
        throw invalid_argument("Un guardia necesita nivel, jugador y al menos dos puntos de patrulla.");
    }
    const QPixmap hoja(":/imagenes/policias.png");
    if (hoja.isNull())
        throw runtime_error("No se pudo cargar la hoja de policias.");
    for (int columna = 0; columna < 4; ++columna)
    {
        for (int fila = 0; fila < 2; ++fila)
        {
            const int ancho = hoja.width() / 4, alto = hoja.height() / 2;
            // Cada celda contiene la misma figura; se excluyen los margenes.
            const QRect recorte(columna * ancho + ancho * 22 / 100, fila * alto + alto * 4 / 100,
                ancho * 56 / 100, alto * 92 / 100);
            guardiaSprites[columna][fila]
                = Sprite::cargar(":/imagenes/policias.png", QSize(26, 40), recorte);
        }
    }
    guardiaCamino.reserve(ConfiguracionCasa::totalCeldas + 2);
    setAcceptedMouseButtons(Qt::NoButton);
    guardiaCono->setAcceptedMouseButtons(Qt::NoButton);
    guardiaCono->setPen(QPen(Qt::NoPen));
    guardiaCono->setZValue(-1);
    for (int i = 0; i < guardiaCantidadRayos; ++i)
    {
        const qreal angulo = qDegreesToRadians(-ConfiguracionCasa::semianguloVision
            + 2.0 * ConfiguracionCasa::semianguloVision * i / (guardiaCantidadRayos - 1));
        guardiaDireccionesRayos[i] = QPointF(qCos(angulo), qSin(angulo));
    }
    connect(guardiaJugador, SIGNAL(camuflajeCambiado(bool)), this, SLOT(responderCamuflaje(bool)));
    restablecer();
}

QPointF Villano::centro() const { return pos() + boundingRect().center(); }
Villano::Estado Villano::guardiaObtenerEstado() const { return guardiaEstado; }

qreal Villano::radioDeteccion() const
{
    // La linterna conserva su alcance; el disfraz impide reconocer a Perry.
    return guardiaPerfil.radio;
}

void Villano::responderCamuflaje(bool activo)
{
    guardiaEsperaPercepcion = 0.0;
    if (activo && guardiaEstado != Patrullando)
    {
        guardiaCambiarEstado(Patrullando);
        guardiaEsperaBusqueda = 0.0;
        guardiaEsperaPatrulla = 0.0;
        guardiaUltimaPosicionConocida = centro();
        irHacia(guardiaPatrulla.at(guardiaIndicePatrulla));
        actualizarCono(true);
    }
}

void Villano::guardiaCambiarEstado(Estado nuevoEstado)
{
    if (guardiaEstado != nuevoEstado)
    {
        guardiaEstado = nuevoEstado;
        update();
        emit estadoCambiado();
    }
}

void Villano::restablecer()
{
    guardiaAlarma = false;
    guardiaSectorBusqueda = 0;
    guardiaPasoAnimacion = 0;
    guardiaCambiarEstado(Patrullando);
    velocidad = ConfiguracionCasa::rapidezPatrulla;
    setPos(guardiaPatrulla.first() - boundingRect().center());
    guardiaIndicePatrulla = 1;
    const QPointF hacia = guardiaPatrulla.at(1) - guardiaPatrulla.first();
    const qreal longitud = qSqrt(longitudCuadrada(hacia));
    guardiaDireccionVista = longitud > 0.0 ? hacia / longitud : QPointF(1, 0);
    guardiaUltimaPosicionConocida = centro();
    guardiaEsperaPercepcion = 0.0;
    guardiaEsperaBusqueda = 0.0;
    guardiaEsperaPatrulla = 0.0;
    irHacia(guardiaPatrulla.at(guardiaIndicePatrulla));
    actualizarCono(true);
}

void Villano::establecerAlarma(bool activa)
{
    guardiaAlarma = activa;
    actualizarCono(true);
}

bool Villano::puedeVerJugador() const
{
    if (guardiaJugador->estaCamuflado())
    {
        return false;
    }
    const QPointF origen = centro();
    const QPointF objetivo = guardiaJugador->sceneBoundingRect().center();
    const QPointF diferencia = objetivo - origen;
    const qreal distancia2 = longitudCuadrada(diferencia);
    const qreal radio = radioDeteccion();
    if (distancia2 > radio * radio)
    {
        return false;
    }
    if (distancia2 > 1.0e-8)
    {
        const qreal producto = QPointF::dotProduct(guardiaDireccionVista, diferencia);
        const qreal coseno = qCos(qDegreesToRadians(guardiaPerfil.semiangulo));
        if (producto <= 0.0 || producto * producto < distancia2 * coseno * coseno)
        {
            return false;
        }
    }
    return guardiaNivel->hayLineaDeVision(origen, objetivo);
}

void Villano::irHacia(const QPointF& destino)
{
    guardiaNivel->calcularRuta(centro(), destino, guardiaCamino);
    guardiaPasoRuta = 0;
}

void Villano::comprobarJugador()
{
    if (puedeVerJugador())
    {
        const QPointF observado = guardiaJugador->sceneBoundingRect().center();
        const bool nuevaPersecucion = guardiaEstado != Persiguiendo;
        const bool cambioDestino = longitudCuadrada(observado - guardiaUltimaPosicionConocida) >= 16.0;
        guardiaUltimaPosicionConocida = observado;
        guardiaSectorBusqueda = 0;
        guardiaCambiarEstado(Persiguiendo);
        guardiaEsperaPatrulla = 0.0;
        guardiaEsperaBusqueda = 0.0;
        if (nuevaPersecucion || cambioDestino || guardiaPasoRuta >= guardiaCamino.size())
        {
            irHacia(guardiaUltimaPosicionConocida);
        }
        if (nuevaPersecucion && guardiaPerfil.comparteAvisos)
            emit jugadorDetectado(observado);
    }
    else if (guardiaEstado == Persiguiendo)
    {
        if (!guardiaPerfil.investiga)
        {
            guardiaCambiarEstado(Patrullando);
            irHacia(guardiaPatrulla.at(guardiaIndicePatrulla));
            return;
        }
        guardiaSectorBusqueda = 0;
        guardiaCambiarEstado(Investigando);
        guardiaEsperaBusqueda = 0.0;
        // Solo se investiga la ultima posicion vista, no la posicion oculta actual.
        irHacia(guardiaUltimaPosicionConocida);
    }
}

void Villano::seguirRuta(qreal segundosTranscurridos)
{
    qreal presupuesto = velocidad * segundosTranscurridos;
    while (presupuesto > 1.0e-8 && guardiaPasoRuta < guardiaCamino.size())
    {
        const QPointF diferencia = guardiaCamino.at(guardiaPasoRuta) - centro();
        const qreal distancia = qSqrt(longitudCuadrada(diferencia));
        if (distancia < 0.01)
        {
            ++guardiaPasoRuta;
            continue;
        }
        const qreal longitud = qMin(presupuesto, distancia);
        const QPointF deseado = diferencia * (longitud / distancia);
        const QPointF permitido = guardiaNivel->moverPersonaje(this, deseado);
        const qreal avance2 = longitudCuadrada(permitido);
        if (avance2 < 1.0e-12)
        {
            return;
        }
        guardiaPasoAnimacion = fmod(guardiaPasoAnimacion + qSqrt(avance2) / 12.0, 2.0);
        guardiaDireccionVista = permitido / qSqrt(avance2);
        presupuesto -= longitud;
        if (longitudCuadrada(guardiaCamino.at(guardiaPasoRuta) - centro()) < 0.0001)
        {
            ++guardiaPasoRuta;
        }
    }
}

void Villano::guardiaActualizar(qreal segundosTranscurridos)
{
    if (segundosTranscurridos <= 0.0)
    {
        return;
    }
    guardiaEsperaPercepcion -= segundosTranscurridos;
    if (guardiaEsperaPercepcion <= 0.0)
    {
        guardiaEsperaPercepcion = ConfiguracionCasa::periodoPercepcion;
        comprobarJugador();
    }
    velocidad
        = guardiaEstado == Patrullando ? ConfiguracionCasa::rapidezPatrulla : ConfiguracionCasa::rapidezPersecucion;
    if (guardiaAlarma)
    {
        velocidad *= ConfiguracionCasa::factorAlarma;
    }
    // La percepcion sigue activa durante las pausas; no son periodos de ceguera.
    if (guardiaEstado == Patrullando && guardiaEsperaPatrulla > 0.0)
    {
        guardiaPasoAnimacion = 0;
        update();
        guardiaEsperaPatrulla -= segundosTranscurridos;
        actualizarCono();
        return;
    }
    seguirRuta(segundosTranscurridos);
    if (guardiaPasoRuta >= guardiaCamino.size())
    {
        if (guardiaEstado == Patrullando)
        {
            guardiaEsperaPatrulla = ConfiguracionCasa::pausaPatrulla;
            guardiaIndicePatrulla = (guardiaIndicePatrulla + 1) % guardiaPatrulla.size();
            irHacia(guardiaPatrulla.at(guardiaIndicePatrulla));
        }
        else if (guardiaEstado == Investigando)
        {
            guardiaEsperaBusqueda += segundosTranscurridos;
            if (guardiaEsperaBusqueda >= ConfiguracionCasa::duracionBusqueda)
            {
                guardiaEsperaBusqueda = 0;
                if (guardiaPerfil.revisaSectores && revisarSiguienteSector())
                    return;
                guardiaCambiarEstado(Patrullando);
                irHacia(guardiaPatrulla.at(guardiaIndicePatrulla));
            }
        }
    }
    actualizarCono();
}

void Villano::actualizarCono(bool forzar)
{
    mostrarSpriteActual();
    const qreal radio = radioDeteccion();
    if (!forzar && longitudCuadrada(pos() - guardiaUltimaPosicionCono) < 16.0
        && longitudCuadrada(guardiaDireccionVista - guardiaUltimaDireccionCono) < 0.0001 && radio == guardiaUltimoRadioCono
        && guardiaEstado == guardiaUltimoEstadoCono && guardiaAlarma == guardiaUltimaAlarmaCono)
    {
        return;
    }
    QPainterPath forma;
    const QPointF origen = centro();
    forma.moveTo(boundingRect().center());
    for (const QPointF& rayo : guardiaDireccionesRayos)
    {
        const QPointF girado(guardiaDireccionVista.x() * rayo.x() - guardiaDireccionVista.y() * rayo.y(),
            guardiaDireccionVista.y() * rayo.x() + guardiaDireccionVista.x() * rayo.y());
        forma.lineTo(guardiaNivel->recortarRayo(origen, origen + girado * radio) - pos());
    }
    forma.closeSubpath();
    guardiaCono->setPath(forma);
    const QColor color = guardiaEstado == Persiguiendo
        ? QColor(255, 65, 65, 75)
        : (guardiaAlarma || guardiaEstado == Investigando ? QColor(255, 155, 35, 65) : QColor(255, 225, 95, 50));
    guardiaCono->setBrush(QBrush(color));
    guardiaUltimaPosicionCono = pos();
    guardiaUltimaDireccionCono = guardiaDireccionVista;
    guardiaUltimoRadioCono = radio;
    guardiaUltimoEstadoCono = guardiaEstado;
    guardiaUltimaAlarmaCono = guardiaAlarma;
}

void Villano::guardiaPaint(QPainter* pintor, const QStyleOptionGraphicsItem*, QWidget*)
{
    if (guardiaEstado == Persiguiendo)
    {
        pintor->setPen(QColor("#ff786b"));
        pintor->drawText(QRectF(24, 0, 8, 14), Qt::AlignCenter, "!");
    }
}

void Villano::mostrarSpriteActual()
{
    int orientacion = guardiaDireccionVista.y() < 0 ? 1 : 0;
    if (qAbs(guardiaDireccionVista.x()) >= qAbs(guardiaDireccionVista.y()))
        orientacion = guardiaDireccionVista.x() < 0 ? 2 : 3;
    mostrarFotograma(guardiaSprites[orientacion][int(guardiaPasoAnimacion) % 2]);
}

void Villano::establecerDificultad(Dificultad nueva)
{
    guardiaPerfil = perfilGuardia(nueva);
    for (int i = 0; i < guardiaCantidadRayos; ++i)
    {
        const qreal angulo
            = qDegreesToRadians(-guardiaPerfil.semiangulo + 2 * guardiaPerfil.semiangulo * i / (guardiaCantidadRayos - 1));
        guardiaDireccionesRayos[i] = QPointF(qCos(angulo), qSin(angulo));
    }
    actualizarCono(true);
}
void Villano::recibirAviso(const QPointF& posicionVista)
{
    if (!guardiaPerfil.comparteAvisos || guardiaJugador->estaCamuflado() || guardiaEstado == Persiguiendo)
        return;
    if (guardiaEstado == Investigando && longitudCuadrada(posicionVista - guardiaUltimaPosicionConocida) < 1600)
        return;
    // El aviso contiene una posicion observada, nunca la posicion oculta actual.
    guardiaUltimaPosicionConocida = posicionVista;
    guardiaSectorBusqueda = 0;
    guardiaEsperaBusqueda = 0;
    guardiaEsperaPatrulla = 0;
    guardiaCambiarEstado(Investigando);
    irHacia(posicionVista);
    actualizarCono(true);
}
bool Villano::revisarSiguienteSector()
{
    static const array<QPointF, 4> desplazamientos { { QPointF(80, 0), QPointF(0, 80), QPointF(-80, 0),
        QPointF(0, -80) } };
    while (guardiaSectorBusqueda < int(desplazamientos.size()))
    {
        const QPointF destino = guardiaUltimaPosicionConocida + desplazamientos[guardiaSectorBusqueda++];
        if (!guardiaNivel->caminoLibre(guardiaUltimaPosicionConocida, destino))
            continue;
        irHacia(destino);
        if (!guardiaCamino.isEmpty())
            return true;
    }
    return false;
}

// ===== GuardiaEntrada =====
#include <QGraphicsRectItem>
using namespace std;

Villano::Villano(qreal posicionInicial)
    : Personaje(42), rolEnemigo(Rol::Escolta), escoltaCabeza(new QGraphicsRectItem(2,4,20,12,this)), escoltaInicio(posicionInicial)
{
    escoltaCabeza->setPen(Qt::NoPen);
    escoltaCabeza->setBrush(Qt::NoBrush);
    const QPixmap hoja(":/imagenes/policias.png");
    const int ancho = hoja.width()/4, alto = hoja.height()/2;
    for (int lado=0; lado<2; ++lado) {
        for (int paso=0; paso<2; ++paso) {
            const QRect recorte((2+lado)*ancho+ancho*22/100,
                                paso*alto+alto*4/100,ancho*56/100,alto*92/100);
            escoltaFotogramas[lado][paso] = Sprite::cargar(
                ":/imagenes/policias.png",QSize(24,48),recorte);
        }
    }
    setZValue(4);
    escoltaReiniciar();
}
QRectF Villano::escoltaBoundingRect() const { return QRectF(0,0,24,48); }
void Villano::escoltaReiniciar()
{
    escoltaEstado=Acercandose;
    escoltaIzquierda=true;
    escoltaCaminando=false;
    escoltaTiempoAnimacion=0;
    setRotation(0);
    setOpacity(1);
    setPos(escoltaInicio,372);
    mostrarSprite();
}
void Villano::escoltaCambiarEstado(Estado nuevoEstado)
{
    escoltaEstado=nuevoEstado;
    escoltaCaminando=false;
    if (escoltaEstado==Inconsciente) {
        // Reutiliza el mismo sprite, acostado sobre el piso.
        setTransformOriginPoint(12,48);
        setRotation(-90);
        setY(360);
        setOpacity(0.65);
    }
    mostrarSprite();
    update();
}
void Villano::seguir(qreal posicionJugador,qreal segundos)
{
    escoltaCaminando=false;
    if (escoltaEstado==Sorprendido || escoltaEstado==Inconsciente) return;
    const qreal diferencia=posicionJugador-(x()+12);
    escoltaIzquierda=diferencia<0;
    const qreal separacion=escoltaEstado==Acercandose ? 100 : 135;
    if (abs(diferencia)>separacion) {
        const qreal avance=qMin(velocidad*segundos,abs(diferencia)-separacion);
        setX(qBound(qreal(100),x()+(escoltaIzquierda ? -avance : avance),qreal(840)));
        escoltaCaminando=true;
    }
}
void Villano::escoltaActualizar(qreal segundos)
{
    if (escoltaCaminando) escoltaTiempoAnimacion=fmod(escoltaTiempoAnimacion+segundos,0.36);
    else escoltaTiempoAnimacion=0;
    mostrarSprite();
}
void Villano::mostrarSprite()
{
    mostrarFotograma(escoltaFotogramas[escoltaIzquierda ? 0 : 1][escoltaTiempoAnimacion>=0.18 ? 1 : 0]);
}
void Villano::escoltaPaint(QPainter *p,const QStyleOptionGraphicsItem *o,QWidget *w)
{
    Personaje::paint(p,o,w);
    if (escoltaEstado==Sorprendido) {
        p->setPen(QColor("#ffe18c"));
        p->setFont(QFont("Arial",14,QFont::Bold));
        p->drawText(QRectF(0,0,24,20),Qt::AlignCenter,"!");
    }
}

// ===== Popeye =====
#include <QTransform>
#include <QLineF>
#include <algorithm>
using namespace std;
Villano::Villano(const vector<QRectF>& pisos, const vector<QPointF>& puntos)
    : Personaje(0), rolEnemigo(Rol::Popeye)
    , popeyeSuperficies(pisos)
    , popeyeDestinos(puntos)
{
    const QPixmap hoja(":/imagenes/popeye.png");
    for (int i = 0; i < 4; ++i)
    {
        popeyeFotogramas[0][i] = Sprite::cargar(":/imagenes/popeye.png", QSize(44, 64),
            QRect(i * hoja.width() / 4, 0, hoja.width() / 4, hoja.height()));
        popeyeFotogramas[1][i] = popeyeFotogramas[0][i].transformed(QTransform().scale(-1, 1));
    }
    setZValue(5);
    setAcceptedMouseButtons(Qt::NoButton);
    popeyeReiniciar();
}
QRectF Villano::popeyeBoundingRect() const
{
    return QRectF(0, 0, 44, 64);
}
void Villano::popeyeReiniciar(int vidasIniciales)
{
    popeyeMemoria = MemoriaCombate();
    popeyeDanosRecientes.clear();
    popeyeAleatorio.seed(73);
    popeyeResistencia = qBound(1, vidasIniciales, resistenciaMaxima);
    popeyeReloj = 0;
    popeyeEsperaMovimiento = 2;
    popeyePoseDisparo = 0;
    popeyeTiempoRetirada = 0;
    popeyeBloqueoRetirada = 0;
    popeyeTactica = Mantener;
    popeyeEnSuelo = true;
    popeyeIzquierda = true;
    popeyeVelocidadSalto = QPointF();
    popeyeObjetivo = QPointF(100, 438);
    setRotation(0);
    setOpacity(1);
    setPos(838, 396);
    popeyeActualizarSprite();
}
void Villano::percibir(const QPointF& posicionJugador)
{
    popeyeObjetivo = posicionJugador;
    popeyeIzquierda = popeyeObjetivo.x() < x() + 22;
}
qreal Villano::duracionSalto(const QPointF& destino) const
{
    const qreal diferencia = destino.y() - (y() + 64);
    const qreal discriminante = 540 * 540 + 2 * 1400 * diferencia;
    return discriminante >= 0 ? (540 + sqrt(discriminante)) / 1400 : -1;
}
bool Villano::puedeSaltarA(int destino) const
{
    if (destino < 0 || destino >= int(popeyeDestinos.size()))
        return false;
    const qreal duracion = duracionSalto(popeyeDestinos[destino]);
    const qreal distancia = abs(popeyeDestinos[destino].x() - (x() + 22));
    return duracion > 0 && distancia / duracion <= 420
        && (distancia > 35 || abs(popeyeDestinos[destino].y() - (y() + 64)) > 5);
}
qreal Villano::preferenciaAtaque(TipoAtaque tipo, int distancia) const
{
    if (tipo == Oscilatorio || distancia < 0 || distancia > 2)
        return 0;
    const qreal efectividad
        = qreal(popeyeMemoria.aciertos[tipo][distancia] + 1) / (popeyeMemoria.intentos[tipo][distancia] + 2);
    int coincidencias = 0;
    const int respuesta = tipo == Superior ? -1 : tipo == Inferior ? 1 : 0;
    for (int evasion : popeyeMemoria.evasiones)
        if (evasion == respuesta)
            ++coincidencias;
    return efectividad + (popeyeMemoria.evasiones.empty() ? 0 : 0.35 * coincidencias / popeyeMemoria.evasiones.size());
}
DecisionPopeye Villano::razonar()
{
    DecisionPopeye decision;
    int dano = 0;
    for (const auto& evento : popeyeDanosRecientes)
        dano += evento.second;
    if (dano >= 3 && popeyeBloqueoRetirada <= 0)
    {
        popeyeTiempoRetirada = 4;
        popeyeBloqueoRetirada = 7;
    }
    int fallos = 0;
    for (bool acierto : popeyeMemoria.ultimosAciertos)
        if (!acierto)
            ++fallos;
    popeyeTactica = popeyeTiempoRetirada > 0                             ? Retirarse
        : popeyeMemoria.ultimosAciertos.size() == 5 && fallos >= 4 ? Acercarse
                                                             : Mantener;
    const qreal distancia = QLineF(popeyeObjetivo, sceneBoundingRect().center()).length();
    const int grupo = distancia < 230 ? 0 : distancia < 480 ? 1 : 2;
    qreal mejor = -1;
    for (int tipo = 0; tipo < 3; ++tipo)
    {
        const qreal valor = preferenciaAtaque(TipoAtaque(tipo), grupo);
        if (valor > mejor)
        {
            mejor = valor;
            decision.ataque = TipoAtaque(tipo);
        }
    }
    if (popeyeAleatorio.bounded(100) < 20)
        decision.ataque = TipoAtaque(popeyeAleatorio.bounded(3));
    // La distancia preferida tambien procede de resultados, no de las teclas.
    qreal distanciaDeseada = 320, eficaciaMejor = 0.5;
    for (int grupoDistancia = 0; grupoDistancia < 3; ++grupoDistancia)
    {
        int intentos = 0, aciertos = 0;
        for (int tipo = 0; tipo < 3; ++tipo)
        {
            intentos += popeyeMemoria.intentos[tipo][grupoDistancia];
            aciertos += popeyeMemoria.aciertos[tipo][grupoDistancia];
        }
        const qreal eficacia = qreal(aciertos + 1) / (intentos + 2);
        if (intentos >= 2 && eficacia > eficaciaMejor)
        {
            eficaciaMejor = eficacia;
            distanciaDeseada = grupoDistancia == 0 ? 170 : grupoDistancia == 1 ? 350 : 600;
        }
    }
    qreal mejorDestino = 1e9;
    for (int i = 0; i < int(popeyeDestinos.size()); ++i)
    {
        if (!puedeSaltarA(i))
            continue;
        const qreal nuevaDistancia = abs(popeyeDestinos[i].x() - popeyeObjetivo.x());
        qreal valor = abs(nuevaDistancia - distanciaDeseada);
        if (popeyeTactica == Retirarse)
            valor = -nuevaDistancia;
        else if (popeyeTactica == Acercarse)
            valor = nuevaDistancia;
        if (valor < mejorDestino)
        {
            mejorDestino = valor;
            decision.destino = i;
        }
    }
    return decision;
}
void Villano::actuar(const DecisionPopeye& decision)
{
    if (!popeyeEnSuelo || popeyeResistencia <= 0)
        return;
    if (!puedeSaltarA(decision.destino))
    {
        popeyeEsperaMovimiento = 1;
        return;
    }
    const QPointF destino = popeyeDestinos[decision.destino];
    popeyeVelocidadSalto = QPointF((destino.x() - (x() + 22)) / duracionSalto(destino), -540);
    popeyeEnSuelo = false;
    popeyeEsperaMovimiento = 2;
    popeyeActualizarSprite();
}
void Villano::popeyeActualizar(qreal dt)
{
    if (popeyeResistencia <= 0 && popeyeEnSuelo)
        return;
    popeyeReloj += dt;
    popeyePoseDisparo = qMax(qreal(0), popeyePoseDisparo - dt);
    popeyeTiempoRetirada = qMax(qreal(0), popeyeTiempoRetirada - dt);
    popeyeBloqueoRetirada = qMax(qreal(0), popeyeBloqueoRetirada - dt);
    while (!popeyeDanosRecientes.empty() && popeyeReloj - popeyeDanosRecientes.front().first > 5)
        popeyeDanosRecientes.pop_front();
    if (popeyeEnSuelo)
        popeyeEsperaMovimiento -= dt;
    else
    {
        const qreal piesAnteriores = y() + 64;
        moveBy(popeyeVelocidadSalto.x() * dt, popeyeVelocidadSalto.y() * dt + 700 * dt * dt);
        popeyeVelocidadSalto.ry() += 1400 * dt;
        if (popeyeVelocidadSalto.y() >= 0)
        {
            qreal altura = 1e9;
            for (const QRectF& piso : popeyeSuperficies)
                if (x() + 22 >= piso.left() && x() + 22 <= piso.right() && piesAnteriores <= piso.top() + 0.01
                    && y() + 64 >= piso.top())
                    altura = qMin(altura, piso.top());
            if (altura < 1e8)
            {
                setY(altura - 64);
                popeyeEnSuelo = true;
                popeyeVelocidadSalto = QPointF();
            }
        }
    }
    popeyeActualizarSprite();
}
void Villano::recibirDano(int cantidad)
{
    if (popeyeResistencia <= 0 || cantidad <= 0)
        return;
    popeyeResistencia = qMax(0, popeyeResistencia - cantidad);
    popeyeDanosRecientes.push_back({ popeyeReloj, cantidad });
    if (popeyeDanosRecientes.size() > 32)
        popeyeDanosRecientes.pop_front();
    if (popeyeEnSuelo)
        popeyeEsperaMovimiento = 0;
    // En vuelo recibe dano, pero conserva su velocidad y trayectoria.
    if (!popeyeResistencia)
        setOpacity(0.45);
}
void Villano::aprender(const ExperienciaDisparo& experiencia)
{
    if (experiencia.tipo == Oscilatorio || experiencia.distancia < 0 || experiencia.distancia > 2)
        return;
    if (find(popeyeMemoria.identificadores.begin(), popeyeMemoria.identificadores.end(), experiencia.identificador)
        != popeyeMemoria.identificadores.end())
        return;
    popeyeMemoria.identificadores.push_back(experiencia.identificador);
    if (popeyeMemoria.identificadores.size() > 64)
        popeyeMemoria.identificadores.pop_front();
    if (experiencia.resultado == Bloqueado)
    {
        ++popeyeMemoria.bloqueados;
        return;
    }
    ++popeyeMemoria.experiencias;
    ++popeyeMemoria.intentos[experiencia.tipo][experiencia.distancia];
    const bool acierto = experiencia.resultado == Acierto;
    if (acierto)
        ++popeyeMemoria.aciertos[experiencia.tipo][experiencia.distancia];
    popeyeMemoria.ultimosAciertos.push_back(acierto);
    if (popeyeMemoria.ultimosAciertos.size() > 5)
        popeyeMemoria.ultimosAciertos.pop_front();
    if (experiencia.observada)
    {
        popeyeMemoria.evasiones.push_back(experiencia.respuesta);
        if (popeyeMemoria.evasiones.size() > 5)
            popeyeMemoria.evasiones.pop_front();
    }
}
void Villano::mostrarDisparo()
{
    popeyePoseDisparo = 0.2;
    popeyeActualizarSprite();
}
void Villano::popeyeActualizarSprite()
{
    const int pose = !popeyeEnSuelo ? 3 : popeyePoseDisparo > 0 ? 2 : 0;
    mostrarFotograma(popeyeFotogramas[popeyeIzquierda ? 0 : 1][pose]);
}

// ===== Escobar =====
using namespace std;

Villano::Villano()
    : Personaje(0), rolEnemigo(Rol::Escobar)
    , escobarCabeza(new QGraphicsRectItem(this))
{
    escobarCabeza->setPen(Qt::NoPen);
    escobarCabeza->setBrush(Qt::NoBrush);
    escobarCabeza->setAcceptedMouseButtons(Qt::NoButton);
    const QPixmap hoja(":/imagenes/escobar.png");
    for (int i = 0; i < 4; ++i)
    {
        const QSize tamano = i == Incapacitado ? QSize(80, 40) : QSize(64, 72);
        escobarFotogramas[0][i] = Sprite::cargar(":/imagenes/escobar.png", tamano,
            QRect(i * hoja.width() / 4, 0, hoja.width() / 4, hoja.height()));
        escobarFotogramas[1][i] = escobarFotogramas[0][i].transformed(QTransform().scale(-1, 1));
    }
    setAcceptedMouseButtons(Qt::NoButton);
    setZValue(4);
    escobarReiniciar();
}
QRectF Villano::escobarBoundingRect() const
{
    return QRectF(0, 0, 64, 72);
}
void Villano::escobarActualizar(qreal) { }
void Villano::escobarReiniciar()
{
    escobarPose = Sentado;
    escobarIzquierda = true;
    setOpacity(1);
    setPos(740, 388);
    show();
    escobarActualizarSprite();
}
void Villano::cambiarPose(Pose nuevaPose)
{
    escobarPose = nuevaPose;
    escobarActualizarSprite();
}
void Villano::mirarHacia(qreal posicionX)
{
    const bool nuevaIzquierda = posicionX < x() + 32;
    if (escobarIzquierda == nuevaIzquierda)
        return;
    escobarIzquierda = nuevaIzquierda;
    escobarActualizarSprite();
}
QPointF Villano::origenDisparo() const
{
    return mapToScene(QPointF(escobarIzquierda ? 0 : 64, 28));
}
void Villano::escobarActualizarSprite()
{
    mostrarFotograma(escobarFotogramas[escobarIzquierda ? 0 : 1][escobarPose]);
    // En la pose de disparo la cabeza esta detras del brazo extendido.
    const qreal xCabeza = escobarPose == Apuntando ? (escobarIzquierda ? 34 : 6) : 22;
    escobarCabeza->setRect(xCabeza, 3, 24, 22);
}

// === Despacho de comportamiento segun el rol ===
void Villano::actualizar(qreal dt)
{
    switch (rolEnemigo) {
    case Rol::GuardiaCasa: guardiaActualizar(dt); return;
    case Rol::Escolta: escoltaActualizar(dt); return;
    case Rol::Popeye: popeyeActualizar(dt); return;
    case Rol::Escobar: escobarActualizar(dt); return;
    default: break;
    }
}

QRectF Villano::boundingRect() const
{
    switch (rolEnemigo) {
    case Rol::Escolta: return escoltaBoundingRect();
    case Rol::Popeye: return popeyeBoundingRect();
    case Rol::Escobar: return escobarBoundingRect();
    default: break;
    }
    return Personaje::boundingRect();
}

void Villano::paint(QPainter *p, const QStyleOptionGraphicsItem *o, QWidget *w)
{
    switch (rolEnemigo) {
    case Rol::GuardiaCasa: guardiaPaint(p,o,w); return;
    case Rol::Escolta: escoltaPaint(p,o,w); return;
    default: break;
    }
    Personaje::paint(p,o,w);
}

void Villano::reiniciar(int vidas) { switch (rolEnemigo) { case Rol::GuardiaCasa: restablecer(); break; case Rol::Escolta: escoltaReiniciar(); break; case Rol::Popeye: popeyeReiniciar(vidas); break; case Rol::Escobar: escobarReiniciar(); break; } }
Villano::Estado Villano::obtenerEstado() const
{
    switch (rolEnemigo) {
    case Rol::GuardiaCasa: return guardiaObtenerEstado();
    case Rol::Escolta: return escoltaObtenerEstado();
    default: break;
    }
    return Inconsciente;
}

void Villano::cambiarEstado(Estado nuevo)
{
    switch (rolEnemigo) {
    case Rol::GuardiaCasa: guardiaCambiarEstado(nuevo); return;
    case Rol::Escolta: escoltaCambiarEstado(nuevo); return;
    default: break;
    }
}

QGraphicsRectItem* Villano::obtenerCabeza() const
{
    switch (rolEnemigo) {
    case Rol::Escolta: return escoltaObtenerCabeza();
    case Rol::Escobar: return escobarObtenerCabeza();
    default: break;
    }
    return nullptr;
}

