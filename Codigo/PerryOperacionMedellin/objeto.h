#ifndef OBJETO_H
#define OBJETO_H
#include <QGraphicsItem>
#include <QPixmap>
#include <QPointF>
#include <array>
using namespace std;

class Objeto : public QGraphicsItem
{

public:
    enum Tipo { Barrera, Lodo };
public:
    enum class Rol { Obstaculo, Plataforma, Hipopotamo };
    explicit Objeto(Rol tipo, QGraphicsItem *padre = nullptr);
    Objeto(Rol tipo, qreal x, qreal y, qreal valor = 0, qreal altura = 120);
    Rol rolActual() const { return rolObjeto; }
    bool esHipopotamo() const { return rolObjeto == Rol::Hipopotamo; }
    QRectF boundingRect() const override;
    void paint(QPainter *, const QStyleOptionGraphicsItem *, QWidget *) override;
    void reiniciar();
    void actualizar(qreal segundos);
    bool permiteApoyo() const;
private:
    const Rol rolObjeto;
    void iniciarObstaculo();

    // === Obstaculo: estado e implementacion de este rol ===
public:

    QRectF obstaculoBoundingRect() const ;
    void obstaculoPaint(QPainter *,const QStyleOptionGraphicsItem *,QWidget *) ;
    void preparar(Tipo nuevoTipo,qreal centroX,qreal altura);
    Tipo obtenerTipo() const { return obstaculoTipo; }
    bool fueGolpeado() const { return obstaculoGolpeado; }
    void marcarGolpe();
private:
    QPixmap obstaculoSpriteBarrera, obstaculoSpriteLodo;
    Tipo obstaculoTipo=Barrera;
    bool obstaculoGolpeado=false;

    // === Plataforma: estado e implementacion de este rol ===
public:

    QRectF plataformaBoundingRect() const ;
    void plataformaPaint(QPainter *, const QStyleOptionGraphicsItem *, QWidget *) ;
    bool plataformaPermiteApoyo() const;
    void plataformaActualizar(qreal segundos);
    void plataformaReiniciar();
    QRectF superficie() const;
private:
    QPixmap plataformaTexturaSuelo;
protected:
    qreal plataformaAncho = 0;
    qreal plataformaAlto = 0;

    // === Hipopotamo: estado e implementacion de este rol ===
public:

    QRectF hipopotamoBoundingRect() const ;
    bool hipopotamoPermiteApoyo() const ;
    void hipopotamoActualizar(qreal segundos) ;
    void hipopotamoReiniciar() ;
    void configurarCiclo(bool aleatorio, qreal desfase, qreal rapidez = 1.0);
    void hipopotamoPaint(QPainter *, const QStyleOptionGraphicsItem *, QWidget *) ;
    bool estaAvisando() const;
    qreal faseActual() const;
private:
    array<QPixmap, 4> hipopotamoSprites;
    void cargarSprites();
    qreal hipopotamoFase = 0;
    qreal hipopotamoDesfaseInicial = 0;
    bool hipopotamoCicloAleatorio = true;
    qreal hipopotamoRapidezCiclo = 1.0;

};
#endif
