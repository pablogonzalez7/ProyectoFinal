#ifndef PROYECTIL_H
#define PROYECTIL_H
#include <QGraphicsItem>
#include <QPixmap>
#include <QPointF>
#include "memoriacombate.h"
class Proyectil : public QGraphicsItem {
public:
    explicit Proyectil(QGraphicsItem *padre=nullptr, bool combate=false);
    QRectF boundingRect() const override;
    void paint(QPainter*,const QStyleOptionGraphicsItem*,QWidget*) override;
    void activar(const QPointF& origen,const QPointF& destino,qreal rapidez=300);
    void activar(const QPointF& origen,const QPointF& destino,bool enemigo,TipoAtaque tipo,int identificador,qreal rapidez=0);
    void actualizar(qreal segundos,qreal factorVelocidad=1);
    void observar(const QPointF& posicionJugador);
    void desactivar();
    bool estaActivo() const { return activo; }
    bool esEnemigo() const { return enemigo; }
    qreal edadActual() const { return edad; }
    const ExperienciaDisparo& experiencia() const { return registro; }
private:
    const bool combate;
    bool activo=false, enemigo=false;
    QPointF origen,velocidad;
    qreal tiempo=0,edad=0;
    ExperienciaDisparo registro;
    QPixmap sprite;
};
#endif
