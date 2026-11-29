#include "proyectil.h"
#include "sprite.h"
#include <QPainter>
#include <QtMath>
#include <cmath>
using namespace std;
Proyectil::Proyectil(QGraphicsItem* padre, bool modoCombate)
    : QGraphicsItem(padre), combate(modoCombate)
{
    sprite = Sprite::cargar(":/imagenes/bala.png", QSize(8, 14));
    setZValue(combate ? 8 : 4);
    setAcceptedMouseButtons(Qt::NoButton);
    hide();
}
QRectF Proyectil::boundingRect() const
{
    return combate ? QRectF(-8,-8,16,16) : QRectF(-4,-7,8,14);
}
void Proyectil::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    if (!combate) { p->drawPixmap(-4,-7,sprite); return; }

    const QColor color = registro.tipo == Oscilatorio ? QColor("#ed7cff")
        : enemigo                                     ? QColor("#ff7259")
                                                      : QColor("#40ecff");
    p->setPen(QPen(color, 2));
    p->setBrush(QColor(color.red(), color.green(), color.blue(), 95));
    p->drawEllipse(QRectF(-7, -7, 14, 14));
    p->save();
    p->rotate(qRadiansToDegrees(atan2(velocidad.y(), velocidad.x())) + 90);
    p->drawPixmap(-4, -7, sprite);
    p->restore();

}
void Proyectil::activar(const QPointF& origen, const QPointF& destino, qreal rapidez)
{
    const QPointF delta = destino - origen;
    const qreal longitud = qSqrt(QPointF::dotProduct(delta, delta));
    velocidad = longitud > 0 ? delta * (rapidez / longitud) : QPointF(0, -rapidez);
    setPos(origen);
    activo = true;
    show();
}
void Proyectil::actualizar(qreal segundos,qreal factorVelocidad)
{
    if (!combate) { if (activo) moveBy(velocidad.x()*segundos,velocidad.y()*segundos); return; }

    if (!activo)
        return;
    edad += segundos;
    tiempo += segundos * factorVelocidad;
    QPointF posicion = origen + velocidad * tiempo;
    // La trayectoria se fija al disparar. Nunca vuelve a leer al objetivo.
    if (registro.tipo == Superior)
        posicion.ry() -= 65 * tiempo * tiempo;
    else if (registro.tipo == Inferior)
        posicion.ry() += 65 * tiempo * tiempo;
    else if (registro.tipo == Oscilatorio)
        posicion.ry() += 62 * (cos(12 * tiempo) - 1);
    setPos(posicion);

}
void Proyectil::desactivar()
{
    activo = false;
    hide();
}

void Proyectil::activar(const QPointF& inicio,const QPointF& destino,bool hostil,TipoAtaque tipo,int identificador,qreal rapidez)
{
    origen = inicio;
    enemigo = hostil;
    tiempo = 0;
    edad = 0;
    const QPointF delta = destino - inicio;
    const qreal longitud = qSqrt(QPointF::dotProduct(delta, delta));
    if (rapidez <= 0) rapidez = tipo == Oscilatorio ? 180 : hostil ? 280 : 520;
    velocidad = longitud > 0.001 ? delta * (rapidez / longitud) : QPointF(rapidez, 0);
    if (tipo == Oscilatorio)
        velocidad = QPointF(delta.x() < 0 ? -rapidez : rapidez, 0);
    registro = ExperienciaDisparo();
    registro.identificador = identificador;
    registro.tipo = tipo;
    registro.distancia = longitud < 230 ? 0 : longitud < 480 ? 1 : 2;
    registro.posicionInicial = destino;
    setPos(origen);
    activo = true;
    show();
}
void Proyectil::observar(const QPointF& posicionJugador)
{
    if (!enemigo || registro.observada || edad < 0.4)
        return;
    const qreal cambio = posicionJugador.y() - registro.posicionInicial.y();
    registro.respuesta = cambio < -8 ? -1 : cambio > 8 ? 1 : 0;
    registro.observada = true;
}
