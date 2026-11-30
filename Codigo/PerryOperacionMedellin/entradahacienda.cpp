#include "entradahacienda.h"
#include "eventossonido.h"
#include "guardiaentrada.h"
#include "jugador.h"
#include "proyectil.h"
#include "recursossprites.h"
#include "configuracionhacienda.h"
#include <QGraphicsRectItem>
#include <QPainter>
#include <QtMath>
#include <cmath>
using namespace std;

EntradaHacienda::EntradaHacienda(QObject *padre)
    : QGraphicsScene(padre), jugador(new Jugador(nullptr)),
      zonaGolpe(new QGraphicsRectItem(jugador))
{
    setSceneRect(0,0,960,540);
    paisaje=RecursosSprites::cargar(":/imagenes/entrada_hacienda.png",QSize(960,540));
    suelo=RecursosSprites::cargar(":/imagenes/suelo_hacienda.png",QSize(192,120));
    addItem(jugador);
    jugador->activarModoPlataformas();
    jugador->setZValue(5);
    zonaGolpe->setPen(Qt::NoPen);
    zonaGolpe->setBrush(Qt::NoBrush);
    guardias[0]=new GuardiaEntrada(550);
    guardias[1]=new GuardiaEntrada(760);
    guardias[2]=new GuardiaEntrada(650);
    guardias[3]=new GuardiaEntrada(850);
    for (auto *guardia : guardias) addItem(guardia);
    for (auto &bala : balas) { bala=new Proyectil; addItem(bala); }
    reiniciar();
}
void EntradaHacienda::establecerDificultad(Dificultad nueva)
{
    dificultad = nueva;
    cantidadGuardias = nueva == Dificultad::Facil ? 1 : nueva == Dificultad::Dificil ? 4 : 2;
    intervaloDisparo = nueva == Dificultad::Dificil ? 0.8 : 1.5;
}
void EntradaHacienda::reiniciar()
{
    estado=Disfrazado;
    corazones=3;
    sorpresa=0;
    inmunidad=0;
    duracionGolpe=0;
    recargaGolpe=0;
    esperaDerrota=0;
    golpeUsado=false;
    derrotaEmitida=false;
    for (int i=0; i<4; ++i) esperaDisparo[i]=intervaloDisparo+i*0.25;
    jugador->restablecer();
    jugador->setOpacity(1);
    jugador->setPos(70,376);
    jugador->aterrizar(420);
    jugador->establecerDisfrazEntrada(true);
    for (int i=0; i<4; ++i) {
        guardias[i]->reiniciar();
        guardias[i]->setVisible(i<cantidadGuardias);
        if (i>=cantidadGuardias) guardias[i]->cambiarEstado(GuardiaEntrada::Inconsciente);
    }
    for (auto *bala : balas) bala->desactivar();
    emit controlesLiberados();
    publicarInformacion();
    update();
}
void EntradaHacienda::establecerDireccion(int horizontal)
{
    if (estado==Derrota || estado==Completada) horizontal=0;
    jugador->establecerDireccion(QPointF(qBound(-1,horizontal,1),0));
}
void EntradaHacienda::saltar()
{
    if (estado!=Derrota && estado!=Completada) jugador->saltar();
}
void EntradaHacienda::transformar()
{
    // Solo una transformacion por intento: repetir C no prolonga la sorpresa.
    if (estado!=Disfrazado) return;
    estado=Sorpresa;
    emit sonidoSolicitado(Sonido::Camuflaje);
    sorpresa=dificultad==Dificultad::Dificil ? 0 : 3;
    jugador->establecerDisfrazEntrada(false);
    for (int i=0; i<cantidadGuardias; ++i) {
        guardias[i]->cambiarEstado(sorpresa>0 ? GuardiaEntrada::Sorprendido : GuardiaEntrada::Atacando);
        if (sorpresa<=0) esperaDisparo[i]=0;
    }
    if (sorpresa<=0) estado=Combate;
    publicarInformacion();
}
void EntradaHacienda::golpear()
{
    if (estado==Despejada) {
        if (jugador->x()<455 || jugador->x()>700 || !jugador->estaEnSuelo()) return;
        estado=Completada;
        establecerDireccion(0);
        emit controlesLiberados();
        publicarInformacion();
        emit entradaSuperada();
        return;
    }
    if ((estado!=Sorpresa && estado!=Combate) || recargaGolpe>0 || jugador->estaEnSuelo()) return;
    recargaGolpe=0.45;
    duracionGolpe=0.20;
    golpeUsado=false;
    if (!jugador->estaEnSuelo()) jugador->iniciarPatada();
    actualizarGolpe();
}
void EntradaHacienda::actualizarGolpe()
{
    // Solo una patada en el aire a la cabeza incapacita. El cuerpo no cuenta.
    if (duracionGolpe<=0 || golpeUsado || jugador->estaEnSuelo()) return;
    zonaGolpe->setRect(jugador->miraIzquierda() ? QRectF(-22,26,36,18) : QRectF(42,26,36,18));
    for (auto *guardia : guardias) {
        if (guardia->estaActivo() && zonaGolpe->collidesWithItem(guardia->obtenerCabeza())) {
            guardia->cambiarEstado(GuardiaEntrada::Inconsciente);
            emit sonidoSolicitado(Sonido::Impacto);
            golpeUsado=true;
            break;
        }
    }
    bool todosVencidos=true;
    for (int i=0; i<cantidadGuardias; ++i)
        if (guardias[i]->estaActivo()) todosVencidos=false;
    if (todosVencidos) {
        estado=Despejada;
        emit sonidoSolicitado(Sonido::Victoria);
        for (auto *bala : balas) bala->desactivar();
        update();
    }
}
void EntradaHacienda::disparar(GuardiaEntrada *guardia)
{
    const int direccion=guardia->miraIzquierda() ? -1 : 1;
    const QPointF origen=guardia->pos()+QPointF(direccion<0 ? -7 : 31,25);
    for (auto *bala : balas) {
        if (bala->estaActivo()) continue;
        bala->setRotation(direccion>0 ? 90 : -90);
        bala->activar(origen,origen+QPointF(direccion*100,0));
        emit sonidoSolicitado(Sonido::Disparo);
        break;
    }
}
void EntradaHacienda::recibirImpacto()
{
    if (inmunidad>0 || estado==Derrota) return;
    --corazones;
    emit sonidoSolicitado(Sonido::Impacto);
    inmunidad=0.9; // Evita que dos balas simultaneas gasten varias vidas.
    if (corazones==0) {
        estado=Derrota;
        esperaDerrota=1.2;
        establecerDireccion(0);
        for (auto *bala : balas) bala->desactivar();
        emit controlesLiberados();
    }
}
void EntradaHacienda::actualizarPaso(qreal dt)
{
    inmunidad=qMax(qreal(0),inmunidad-dt);
    recargaGolpe=qMax(qreal(0),recargaGolpe-dt);
    duracionGolpe=qMax(qreal(0),duracionGolpe-dt);
    jugador->setOpacity(inmunidad>0 ? 0.55 : 1);
    jugador->actualizar(dt);
    jugador->setX(qBound(qreal(0),jugador->x(),qreal(904)));
    if (jugador->velocidadVerticalActual()>=0 && jugador->sceneBoundingRect().bottom()>=420)
        jugador->aterrizar(420);
    if (estado==Sorpresa) {
        sorpresa=qMax(qreal(0),sorpresa-dt);
        if (sorpresa<=1e-8) {
            estado=Combate;
            for (auto *guardia : guardias)
                if (guardia->estaActivo()) guardia->cambiarEstado(GuardiaEntrada::Atacando);
        }
    }
    for (int i=0;i<cantidadGuardias;++i) {
        GuardiaEntrada *guardia=guardias[i];
        if (!guardia->estaActivo()) continue;
        guardia->seguir(jugador->sceneBoundingRect().center().x(),dt);
        guardia->actualizar(dt);
        if (estado==Combate) {
            esperaDisparo[i]-=dt;
            if (esperaDisparo[i]<=0) { disparar(guardia); esperaDisparo[i]+=intervaloDisparo; }
        }
    }
    actualizarGolpe();
    for (auto *bala : balas) {
        if (!bala->estaActivo()) continue;
        bala->actualizar(dt);
        if (bala->collidesWithItem(jugador->obtenerImagen())) {
            bala->desactivar();
            recibirImpacto();
        } else if (!sceneRect().intersects(bala->sceneBoundingRect())) bala->desactivar();
    }
}
void EntradaHacienda::actualizar(qreal segundos)
{
    if (!isfinite(segundos) || segundos<=0 || estado==Completada) return;
    if (estado==Derrota) {
        esperaDerrota-=segundos;
        if (esperaDerrota<=0 && !derrotaEmitida) { derrotaEmitida=true; emit partidaPerdida(); }
        return;
    }
    qreal restante=qMin(segundos,qreal(0.05));
    while (restante>1e-9 && estado!=Derrota) {
        const qreal dt=qMin(restante,ConfiguracionHacienda::pasoMaximo);
        actualizarPaso(dt);
        restante-=dt;
    }
    publicarInformacion();
}
QString EntradaHacienda::informacionActual() const
{
    QString consejo;
    if (estado==Disfrazado) consejo="Acercate sin sombrero. C: transformarte y sorprenderlos una sola vez.";
    else if (estado==Sorpresa) consejo=QString("Sorprendidos: %1 s. Salta y pulsa Enter para dar una patada en la cabeza.").arg(sorpresa,0,'f',1);
    else if (estado==Combate) consejo="Esquiva los disparos saltando. Enter en el aire: patada a la cabeza; en el cuerpo no los vence.";
    else if (estado==Despejada) consejo="Escoltas inconscientes. Acercate al arco y pulsa Enter.";
    else if (estado==Derrota) consejo="Sin corazones. Volviendo al inicio de la hacienda...";
    else consejo="Entrada superada. Entrando al combate contra Popeye...";
    int vencidos=0;
    for (int i=0; i<cantidadGuardias; ++i) vencidos += int(!guardias[i]->estaActivo());
    return QString("Entrada vigilada | Escoltas: %1/%2\n%3").arg(vencidos).arg(cantidadGuardias).arg(consejo);
}
void EntradaHacienda::publicarInformacion()
{
    const QString texto=informacionActual();
    if (texto!=ultimoTexto) { ultimoTexto=texto; emit informacionCambiada(texto); }
}
void EntradaHacienda::drawBackground(QPainter *p,const QRectF &)
{
    // El suelo visible del PNG se alinea con el suelo fisico y=420.
    p->drawPixmap(QRectF(0,-30,960,550),paisaje,QRectF(paisaje.rect()));
    p->drawTiledPixmap(QRectF(0,520,960,20),suelo);
    const bool abierta=estado==Despejada || estado==Completada;
    p->setFont(QFont("Arial",12,QFont::Bold));
    p->setPen(QColor("#244e49"));
    p->fillRect(QRectF(455,365,250,26),QColor(255,249,222,225));
    p->drawText(QRectF(455,365,250,26),Qt::AlignCenter,abierta ? "ENTRADA LIBRE - Enter" : "ENTRADA VIGILADA");
}
