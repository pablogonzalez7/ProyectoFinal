#include "menuanimado.h"
#include "recursossprites.h"
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QShowEvent>
#include <QHideEvent>
#include <QtMath>
using namespace std;

MenuAnimado::MenuAnimado(QWidget* padre) : QWidget(padre)
{
    setObjectName("menuModos");
    prepararFondo();
    prepararTitulo();
    temporizador = new QTimer(this);
    temporizador->setObjectName("animacionMenu");
    temporizador->setInterval(80); // 12.5 repintados/s son suficientes para esta decoracion.
    connect(temporizador, SIGNAL(timeout()), this, SLOT(animar()));
}

void MenuAnimado::prepararFondo()
{
    // Composicion estatica calculada una vez. Se reutilizan los PNG del juego.
    fondo = QPixmap(960, 660);
    fondo.fill(QColor("#112c35"));
    QPainter p(&fondo);
    p.drawPixmap(0, 0, RecursosSprites::cargar(":/imagenes/panorama_hacienda.png", QSize(960, 660)));
    p.fillRect(fondo.rect(), QColor(4, 26, 39, 64));

    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(104, 239, 207, 210), 2));
    p.setBrush(QColor(9, 29, 44, 244));
    p.drawRoundedRect(QRectF(248, 203, 464, 357), 24, 24);
}

void MenuAnimado::prepararTitulo()
{
    titulo = QPixmap(600, 182);
    titulo.fill(Qt::transparent);
    QPainter p(&titulo);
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

void MenuAnimado::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.scale(width() / 960.0, height() / 660.0);
    p.drawPixmap(0, 0, fondo);
    p.drawPixmap(QPointF(180, 9), titulo);
}
void MenuAnimado::animar()
{
    paso = (paso + 1) % 600;
    update();
}
void MenuAnimado::showEvent(QShowEvent* evento)
{
    QWidget::showEvent(evento);
    temporizador->start();
}
void MenuAnimado::hideEvent(QHideEvent* evento)
{
    temporizador->stop();
    QWidget::hideEvent(evento);
}
