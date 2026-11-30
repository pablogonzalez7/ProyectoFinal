#ifndef SPRITE_H
#define SPRITE_H
#include <QPixmap>
#include <QGraphicsPixmapItem>
#include <QRect>
#include <QSize>
#include <QString>
class Sprite {
public:
    explicit Sprite(QGraphicsItem *padre);
    QGraphicsPixmapItem *obtenerItem() const { return imagen; }
    void mostrar(const QPixmap &fotograma, const QRectF &cuerpo);
    static QPixmap cargar(const QString &ruta, const QSize &tamano, const QRect &recorte = QRect());
private:
    // El padre grafico es propietario del item. Sprite administra su representacion.
    QGraphicsPixmapItem *imagen;
};
#endif
