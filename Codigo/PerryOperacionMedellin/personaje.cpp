#include "personaje.h"

#include <QPainter>
#include <QColor>

using namespace std;

Personaje::Personaje(qreal velocidadInicial, QGraphicsItem *padre)
    : QGraphicsObject(padre)
    , velocidad(velocidadInicial)
    , spritePersonaje(this)
{
}

QRectF Personaje::boundingRect() const
{
    // Rectángulo local que ocupa el personaje.
    return QRectF(0, 0, 32, 40);
}

void Personaje::paint(QPainter *pintor,
                      const QStyleOptionGraphicsItem *,
                      QWidget *)
{
    if (!spritePersonaje.obtenerItem()->pixmap().isNull()) return;
    // Respaldo si falta un sprite.
    pintor->setPen(Qt::NoPen);
    pintor->setBrush(QColor(0, 180, 170));
    pintor->drawRect(boundingRect());
}

QGraphicsPixmapItem *Personaje::obtenerImagen() const { return spritePersonaje.obtenerItem(); }

void Personaje::mostrarFotograma(const QPixmap &fotograma)
{
    spritePersonaje.mostrar(fotograma, boundingRect());
}
