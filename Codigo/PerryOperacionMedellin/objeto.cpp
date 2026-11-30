#include "objeto.h"
#include "sprite.h"
#include "configuracionhacienda.h"
#include <QPainter>
#include <QPixmapCache>
#include <stdexcept>
#include <cmath>
// ===== Obstaculo =====
using namespace std;
void Objeto::iniciarObstaculo() {
    obstaculoSpriteBarrera = Sprite::cargar(":/imagenes/barrera.png", QSize(96,56));
    obstaculoSpriteLodo = Sprite::cargar(":/imagenes/lodo.png", QSize(112,150));
    setAcceptedMouseButtons(Qt::NoButton);
}
QRectF Objeto::obstaculoBoundingRect() const { return obstaculoTipo==Lodo ? QRectF(0,0,112,150) : QRectF(0,0,96,56); }
void Objeto::preparar(Tipo nuevoTipo,qreal centroX,qreal altura) {
    if(obstaculoTipo!=nuevoTipo) { prepareGeometryChange(); obstaculoTipo=nuevoTipo; }
    obstaculoGolpeado=false; setPos(centroX-obstaculoBoundingRect().width()/2,altura); update();
}
void Objeto::marcarGolpe() { obstaculoGolpeado=true; update(); }
void Objeto::obstaculoPaint(QPainter *p,const QStyleOptionGraphicsItem *,QWidget *) {
    p->save();
    if (obstaculoTipo == Barrera && obstaculoGolpeado) p->setOpacity(0.45);
    p->drawPixmap(0, 0, obstaculoTipo == Lodo ? obstaculoSpriteLodo : obstaculoSpriteBarrera);
    p->restore();
}


// ===== Plataforma =====
using namespace std;
QRectF Objeto::plataformaBoundingRect() const { return QRectF(0, 0, plataformaAncho, plataformaAlto); }
QRectF Objeto::superficie() const { return QRectF(x(), y(), plataformaAncho, 0); }
bool Objeto::plataformaPermiteApoyo() const { return true; }
void Objeto::plataformaActualizar(qreal) {}
void Objeto::plataformaReiniciar() {}
void Objeto::plataformaPaint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *)
{
    // Mosaico compartido: no estira la tierra segun el ancho de cada orilla.
    p->drawTiledPixmap(plataformaBoundingRect(),plataformaTexturaSuelo);
}


// ===== Hipopotamo =====
#include <QRandomGenerator>
using namespace std;
using namespace ConfiguracionHacienda;
bool Objeto::hipopotamoPermiteApoyo() const { return hipopotamoFase < inicioInmersion; }
bool Objeto::estaAvisando() const { return hipopotamoFase >= inicioAviso && hipopotamoFase < inicioInmersion; }
qreal Objeto::faseActual() const { return hipopotamoFase; }
void Objeto::hipopotamoReiniciar()
{
    // Cada hipopotamo empieza en un momento distinto del mismo ciclo.
    // El aviso sigue durando un segundo y no cambian dibujo ni colisiones.
    hipopotamoFase = hipopotamoCicloAleatorio ? QRandomGenerator::global()->generateDouble() * periodoHipopotamo : hipopotamoDesfaseInicial;
    update();
}
void Objeto::configurarCiclo(bool aleatorio, qreal desfase, qreal rapidez)
{
    hipopotamoCicloAleatorio = aleatorio;
    hipopotamoRapidezCiclo = rapidez;
    hipopotamoDesfaseInicial = desfase;
}
void Objeto::hipopotamoActualizar(qreal dt)
{
    hipopotamoFase = fmod(hipopotamoFase + dt * hipopotamoRapidezCiclo, periodoHipopotamo);
    update();
}
QRectF Objeto::hipopotamoBoundingRect() const { return QRectF(0, -26, 140, 126); }

void Objeto::cargarSprites()
{
    for (int i = 0; i < 4; ++i) {
        const QString clave = QString("hipopotamo_sprite_v1_%1").arg(i);
        if (QPixmapCache::find(clave, &hipopotamoSprites[i])) continue;
        const QPixmap hoja(":/imagenes/hipopotamos.png");
        if (hoja.isNull() || hoja.width() < 2 || hoja.width() != hoja.height() || hoja.width() % 2 != 0)
            throw runtime_error("No se pudo cargar la hoja cuadrada de hipopotamos con cuatro celdas.");
        // Cuatro celdas. Margenes transparentes recortados una sola vez.
        const int celda = hoja.width() / 2;
        hipopotamoSprites[i] = hoja.copy(QRect((i % 2) * celda, (i / 2) * celda + celda * 200 / 640,
                                     celda, celda * 390 / 640))
                         .scaled(140, 85, Qt::IgnoreAspectRatio, Qt::FastTransformation);
        QPixmapCache::insert(clave, hipopotamoSprites[i]);
    }
}

void Objeto::hipopotamoPaint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *)
{
    qreal hundimiento = 0;
    if (hipopotamoFase >= inicioInmersion && hipopotamoFase < 6) hundimiento = (hipopotamoFase - inicioInmersion) * 2;
    else if (hipopotamoFase >= 6 && hipopotamoFase < inicioSalida) hundimiento = 1;
    else if (hipopotamoFase >= inicioSalida) hundimiento = (periodoHipopotamo - hipopotamoFase) * 2;

    if (hundimiento >= 0.999) {
        p->drawPixmap(0, -26, hipopotamoSprites[3]);
        return;
    }
    const int indice = estaAvisando() ? 2 : (fmod(hipopotamoFase, 2.0) > 1.7 ? 1 : 0);
    p->save();
    p->setClipRect(QRectF(0, -26, 140, 85));
    p->setOpacity(1.0 - hundimiento);
    p->drawPixmap(QPointF(0, -26 + hundimiento * 35), hipopotamoSprites[indice]);
    p->restore();
    if (hundimiento > 0) {
        p->save();
        p->setOpacity(hundimiento);
        p->drawPixmap(0, -26, hipopotamoSprites[3]);
        p->restore();
    }
    // Marca discreta alineada con la superficie fisica de aterrizaje.
    if (hipopotamoPermiteApoyo()) {
        p->setPen(QPen(QColor(estaAvisando() ? "#ffe18c" : "#c7eed9"), 2));
        p->drawLine(QPointF(12, 0), QPointF(75, 0));
    }
    if (estaAvisando()) {
        p->setPen(QColor("#ffe18c"));
        p->drawText(QRectF(108, -26, 28, 20), Qt::AlignCenter, "!");
    }
}


// === Despacho de comportamiento segun el rol ===
Objeto::Objeto(Rol tipo,QGraphicsItem *padre) : QGraphicsItem(padre),rolObjeto(tipo)
{
    if (tipo==Rol::Obstaculo) iniciarObstaculo();
    else throw std::invalid_argument("Constructor de objeto incompatible con el rol");
}
Objeto::Objeto(Rol tipo,qreal x,qreal y,qreal valor,qreal altura)
    : rolObjeto(tipo), plataformaTexturaSuelo(Sprite::cargar(":/imagenes/suelo_hacienda.png",QSize(192,120))),
      plataformaAncho(tipo==Rol::Hipopotamo?140:valor), plataformaAlto(tipo==Rol::Hipopotamo?100:altura),
      hipopotamoFase(tipo==Rol::Hipopotamo?valor:0), hipopotamoDesfaseInicial(tipo==Rol::Hipopotamo?valor:0)
{
    setPos(x,y);
    if (tipo==Rol::Hipopotamo) cargarSprites();
    else if (tipo!=Rol::Plataforma) throw std::invalid_argument("Constructor de plataforma incompatible con el rol");
}
QRectF Objeto::boundingRect() const
{
    switch (rolObjeto) {
    case Rol::Obstaculo: return obstaculoBoundingRect();
    case Rol::Plataforma: return plataformaBoundingRect();
    case Rol::Hipopotamo: return hipopotamoBoundingRect();
    default: break;
    }
    return {};
}

void Objeto::paint(QPainter *p, const QStyleOptionGraphicsItem *o, QWidget *w)
{
    switch (rolObjeto) {
    case Rol::Obstaculo: obstaculoPaint(p,o,w); return;
    case Rol::Plataforma: plataformaPaint(p,o,w); return;
    case Rol::Hipopotamo: hipopotamoPaint(p,o,w); return;
    default: break;
    }
}

void Objeto::reiniciar()
{
    switch (rolObjeto) {
    case Rol::Plataforma: plataformaReiniciar(); return;
    case Rol::Hipopotamo: hipopotamoReiniciar(); return;
    default: break;
    }
}

void Objeto::actualizar(qreal dt)
{
    switch (rolObjeto) {
    case Rol::Plataforma: plataformaActualizar(dt); return;
    case Rol::Hipopotamo: hipopotamoActualizar(dt); return;
    default: break;
    }
}

bool Objeto::permiteApoyo() const
{
    switch (rolObjeto) {
    case Rol::Plataforma: return plataformaPermiteApoyo();
    case Rol::Hipopotamo: return hipopotamoPermiteApoyo();
    default: break;
    }
    return false;
}

