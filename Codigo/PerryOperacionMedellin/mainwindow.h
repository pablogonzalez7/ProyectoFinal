#ifndef MAINWINDOW_H
#define MAINWINDOW_H
#include <QMainWindow>
#include <QElapsedTimer>
#include <QTimer>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QPainterPath>
#include <QMediaPlayer>
#include <QList>
#include <QPixmap>
#include <QImage>
#include <QRandomGenerator>
#include <array>
#include <vector>
#include <QtGlobal>
#include "proyectil.h"
using namespace std;

// Configuracion y tipos compartidos del juego, integrados en MainWindow.h.
// Valores de la casa que se pueden ajustar durante las pruebas de dificultad.
namespace ConfiguracionCasa {
constexpr int ancho = 1440;
constexpr int alto = 800;
constexpr int anchoVista = 960;
constexpr int altoVista = 540;
constexpr int tamanoCelda = 40;
constexpr int columnas = ancho / tamanoCelda;
constexpr int filas = (alto + tamanoCelda - 1) / tamanoCelda;
constexpr int totalCeldas = columnas * filas;
constexpr qreal rapidezJugador = 220.0;
constexpr qreal rapidezCamuflado = 130.0;
constexpr qreal duracionCamuflaje = 4.0;
constexpr qreal rapidezPatrulla = 82.0;
constexpr qreal rapidezPersecucion = 170.0;
constexpr qreal factorAlarma = 1.25;
constexpr qreal radioVision = 170.0;
constexpr qreal pausaPatrulla = 1.1;
constexpr qreal tiempoRecogerLlave = 1.2;
constexpr qreal semianguloVision = 50.0;
constexpr qreal periodoPercepcion = 0.10;
constexpr qreal duracionBusqueda = 1.5;
constexpr qreal duracionAlarma = 30.0;
constexpr qreal demoraReinicio = 1.5;
}

namespace ConfiguracionCarretera {
constexpr qreal pixelesPorMetro=10.0;
constexpr qreal masa=1000.0; // kg
constexpr qreal gravedad=9.81;
constexpr qreal fuerzaMotor=6000.0; // N: modelo simplificado de traccion constante
constexpr qreal rozamientoSeco=0.02;
constexpr qreal rozamientoLodo=1.5; // Resistencia efectiva ajustada para el juego
constexpr qreal velocidadMaxima=28.0; // m/s
constexpr qreal velocidadMinima=6.0; // Limite jugable para no quedar inmovil en lodo
constexpr qreal longitudRecorrido=1200.0;
constexpr qreal velocidadPerseguidor=24.0;
constexpr qreal separacionInicial=35.0;
constexpr qreal separacionMaxima=60.0;
constexpr qreal duracionEscudo=1.0;
constexpr qreal recargaEscudo=7.0; // Desde activacion: 1 s activo y 6 s de espera.
constexpr qreal intervaloDisparo=2.0;
constexpr qreal avisoDisparo=0.55;
constexpr int cantidadProyectiles=12;
constexpr int cantidadObstaculos=6;
constexpr qreal separacion=340.0;
}

namespace ConfiguracionHacienda {
// Un metro corresponde a 100 pixeles. Valores ajustados para el salto jugable.
constexpr qreal pixelesPorMetro = 100.0;
constexpr qreal rapidezJugador = 250.0; // px/s = 2.5 m/s
constexpr qreal gravedad = 1400.0; // px/s^2 = 14 m/s^2
constexpr qreal impulsoSalto = 540.0; // px/s = 5.4 m/s
constexpr qreal pasoMaximo = 1.0 / 120.0;
constexpr qreal anchoMapa = 4480.0;
constexpr qreal alturaAgua = 465.0;
constexpr qreal radioAgarre = 45.0;
constexpr qreal pausaReagarre = 0.5;
constexpr qreal longitudLiana = 260.0;
constexpr qreal amplitudLiana = 0.85; // radianes
constexpr int vidasIniciales = 3;
constexpr qreal periodoHipopotamo = 8.5;
constexpr qreal inicioAviso = 4.5;
constexpr qreal inicioInmersion = 5.5;
constexpr qreal inicioSalida = 8.0;
}

enum class Dificultad
{
    Facil,
    Normal,
    Dificil
};
struct PerfilGuardia
{
    qreal radio = ConfiguracionCasa::radioVision;
    qreal semiangulo = ConfiguracionCasa::semianguloVision;
    bool investiga = true;
    bool comparteAvisos = false;
    bool revisaSectores = false;
};
inline PerfilGuardia perfilGuardia(Dificultad dificultad)
{
    PerfilGuardia perfil;
    if (dificultad == Dificultad::Facil)
    {
        perfil.radio = 150;
        perfil.semiangulo = 40;
        perfil.investiga = false;
    }
    else if (dificultad == Dificultad::Dificil)
    {
        perfil.radio = 200;
        perfil.semiangulo = 60;
        perfil.comparteAvisos = true;
        perfil.revisaSectores = true;
    }
    return perfil;
}
inline const char* nombreDificultad(Dificultad dificultad)
{
    if (dificultad == Dificultad::Facil)
        return "Facil";
    if (dificultad == Dificultad::Dificil)
        return "Dificil";
    return "Normal";
}

// Identificadores para comunicar escenas y sonido mediante senales Qt.
namespace Sonido
{
enum Evento
{
    Llave,
    Alarma,
    Disparo,
    Impacto,
    Escudo,
    Victoria,
    Derrota,
    Salto,
    Camuflaje,
    Total
};
enum Musica
{
    Sigilo,
    Accion,
    Perry,
    Popeye,
    VictoriaPopeye,
    TotalPistas
};
}

class Jugador; class Villano; class Objeto; class Llave; class Vehiculo; class Liana;
class Personaje; class Proyectil;
class QLabel; class QStackedWidget;
class QSoundEffect; class QAudioOutput; class QPainter; class QVideoSink;
class QGraphicsEllipseItem; class QGraphicsLineItem; class QGraphicsPixmapItem;
class QGraphicsRectItem; class QGraphicsSceneMouseEvent; class QGraphicsSimpleTextItem; class QGraphicsTextItem;
QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    enum Estado { EnJuego, Reiniciando, Completado, Conduciendo, Derrota, Llegada, Disfrazado, Sorpresa, Combate, Despejada, Completada, Victoria, Dialogo, Eleccion, Advertencia, Entrega, Portal, Recuperando };
public:
    explicit MainWindow(QWidget* padre = nullptr);
    ~MainWindow();

protected:
    void keyPressEvent(QKeyEvent* evento) override;
    void keyReleaseEvent(QKeyEvent* evento) override;
    bool eventFilter(QObject* objeto, QEvent* evento) override;

private slots:
    // QTimer emite timeout() y este slot actualiza los objetos del nivel.
    void moverFigura();

    void mostrarMenu();
    void elegirModo();

    void responderDerrotaCarretera();
    void limpiarTeclado();
    void entrarCarretera();
    void volverCasa();
    void entrarHacienda();
    void entrarZonaEscoltas();
    void entrarArena();
    void entrarDesenlace();

    void reiniciarHacienda();

private:
    void prepararVentana();
    void prepararMenu(QWidget* pantallaJuego);
    void iniciarCinematicaFinal();
    void pintarCinematicaFinal(QPaintEvent*);
    void terminarCinematicaFinal();
    void ejecutarOpcionFinal();
    void conectarSonido(QObject* emisor);
    bool procesarTecla(QKeyEvent* evento);
    void actualizarTitulo();
    void actualizarDireccion();
    void actualizarMarcador();

    Ui::MainWindow* interfaz;
    QStackedWidget* pantallas = nullptr;
    int menuSeleccion=1;
    bool menuConfirmacion=false;
    bool enMenu = true;
    bool enCinematicaFinal = false;
    bool finalMenuVisible = false;
    int finalMenuSeleccion = 0;
    bool finalMenuConfirmacion = false;
    QTimer* finalCinematicaTimer = nullptr;
    QMediaPlayer* finalVideo = nullptr;
    QAudioOutput* finalVideoAudio = nullptr;
    QVideoSink* finalVideoSink = nullptr;
    QImage finalFotograma;

    Jugador* jugador = nullptr;

    QTimer* temporizador = nullptr;
    QElapsedTimer tiempo;

    bool enCarretera = false;
    bool enHacienda = false;
    bool enEntrada = false;
    bool enArena = false;
    bool enDesenlace = false;

    // Una variable por tecla: true mientras se mantiene presionada.
    bool teclaArriba = false;
    bool teclaAbajo = false;
    bool teclaIzquierda = false;
    bool teclaDerecha = false;

private:
    QGraphicsScene *escena = nullptr, *carretera = nullptr, *hacienda = nullptr,
        *entrada = nullptr, *arena = nullptr, *desenlace = nullptr;
    QGraphicsView *vista = nullptr;
    QWidget *introduccion = nullptr, *menu = nullptr, *finalCinematica = nullptr;
    QLabel *hud = nullptr;
    bool pausaUsuario=false, instruccionesActivas=false;
    QString firmaHUD, motivoDerrotaCasa;
    QGraphicsRectItem *casaReja=nullptr;
    Estado ultimoEstadoAudioFinal=EnJuego;
    void mostrarInstrucciones();
    void reanudarSiListo();
    QString instruccionesEtapa() const;
    QString mensajeContextual() const;
    QPainterPath corazon;
    int hudPerry = -1, hudPopeye = -1, hudDistancia = -2;
    QGraphicsPixmapItem *fondoCarretera = nullptr, *fondoRio = nullptr, *fondoEntrada = nullptr,
        *fondoArena = nullptr, *fondoFinal = nullptr;
    void iniciarAudio();
    void iniciarIntro();
    void iniciarMenu();
    void iniciarCasa();
    void iniciarCarretera();
    void iniciarRio();
    void iniciarEntrada();
    void iniciarArena();
    void iniciarFinal();
    void prepararHUD();
    void mostrarEstado(int vidasPerry, int vidasPopeye = -1, int metros = -1);
    void dibujarVidas(QPainter *, const QString &, int cantidad, qreal x);
    void dibujarHUD(QPainter *);
    void actualizarFondo();
    Estado fondoEntradaEstado = EnJuego, fondoCarreteraEstado = EnJuego;
signals:
    void controlesLiberados();
    void casaSuperada();
    void capturaOAlarmaAgotada();
    void sonidoSolicitado(int evento);
    void partidaPerdida();

    void entradaSuperada();
    void combateSuperado();
    void victoriaConseguida();
    void juegoPerdido();
    void reinicioSolicitado();

    void vidasAgotadas();

    void lianasSuperadas();
    // === MainWindow: estado e implementacion de este rol ===
public:

    void casaActualizar(qreal segundosReales);
    void reiniciarCasa();
    void casaEstablecerDificultad(Dificultad nueva);
    Dificultad casaDificultadActual() const { return casaDificultad; }
    Jugador* casaObtenerJugador() const;
    const QList<Villano*>& casaObtenerGuardias() const;
    Estado casaObtenerEstado() const;
    bool alarmaActivada() const;
    qreal segundosRestantes() const;
    int cantidadLlavesRecogidas() const;

    const QList<QGraphicsItem*>& casaObtenerObstaculos() const;
    QPointF moverPersonaje(Personaje* personaje, const QPointF& desplazamiento) const;
    bool hayLineaDeVision(const QPointF& origen, const QPointF& destino) const;
    QPointF recortarRayo(const QPointF& origen, const QPointF& destino) const;
    bool caminoLibre(const QPointF& origen, const QPointF& destino) const;
    void calcularRuta(const QPointF& origen, const QPointF& destino, QList<QPointF>& resultado) const;

private slots:

    void compartirAvistamiento(const QPointF& posicion);

private:
    struct Nodo
    {
        QPointF centro;
        bool libre = false;
        array<int, 4> vecinos { { -1, -1, -1, -1 } };
    };

    void prepararNavegacion();
    int nodoMasCercano(const QPointF& punto) const;
    void actualizarObjetivos(qreal segundos, bool seMovio);

    void iniciarAlarma();
    void perder(const QString& motivo);

    bool hayChoque(Personaje* personaje) const;
    // Apuntadores no propietarios: la escena libera todos estos objetos.
    QList<QGraphicsItem*> casaObstaculos;
    static constexpr int casaCantidadParedes = 14;
    array<Nodo, ConfiguracionCasa::totalCeldas> casaNavegacion;
    array<Llave*, 2> casaLlaves { };
    QList<Villano*> casaGuardias;
    Jugador* casaJugador = nullptr;
    QGraphicsRectItem* casaPuerta = nullptr;

    Estado casaEstado = EnJuego;
    bool casaAlarma = false;
    Dificultad casaDificultad = Dificultad::Normal;
    int casaLlavesRecogidas = 0;
    int casaLlaveEnProceso = -1;
    qreal casaTiempoRecogida = 0.0;

    qreal casaTiempoRestante = ConfiguracionCasa::duracionAlarma;
    qreal casaEsperaReinicio = 0.0;

    // === Carretera: estado e implementacion de este rol ===
public:

    void carreteraActivarEscudo();
    Estado carreteraObtenerEstado() const { return carreteraEstado; }
    int resistenciaActual() const { return carreteraResistencia; }
    qreal distanciaPerseguidor() const { return carreteraSeparacion; }
    bool carreteraEscudoActivo() const { return carreteraTiempoEscudo>0; }
    const array<Proyectil *,ConfiguracionCarretera::cantidadProyectiles> &carreteraObtenerProyectiles() const { return carreteraProyectiles; }

    void carreteraActualizar(qreal segundos);
    void carreteraEstablecerDireccion(int direccion);
    void carreteraReiniciar();
    void carreteraEstablecerDificultad(Dificultad nueva);
    Dificultad carreteraDificultadActual() const { return carreteraDificultad; }

    qreal distanciaRecorrida() const { return carreteraDistancia; }
    Vehiculo *obtenerVehiculo() const { return carreteraVehiculo; }
    const array<Objeto *,ConfiguracionCarretera::cantidadObstaculos> &carreteraObtenerObstaculos() const { return carreteraObstaculos; }
    int cantidadPerseguidores() const { return carreteraDificultad == Dificultad::Dificil ? 2 : 1; }
    int cantidadChoques() const { return carreteraChoques; }
    bool estaEnLodo() const { return carreteraEnLodo; }

private:
    void carreteraDrawBackground(QPainter *, const QRectF &) ;
private:
    Dificultad carreteraDificultad = Dificultad::Normal;
    Vehiculo *carreteraVehiculo = nullptr; // Lo libera la escena.
    QRectF carreteraCalzada{240,0,480,540};
    qreal carreteraDesplazamiento=0, carreteraDistancia=0;
    QPixmap carreteraTexturaAsfalto, carreteraTexturaLlano, carreteraFondoLlegada;
    qreal carreteraDesplazamientoTextura=0;
    int carreteraUltimoMetro=-1;
    array<Objeto *,ConfiguracionCarretera::cantidadObstaculos> carreteraObstaculos{};
    QRandomGenerator carreteraAleatorio{21};
    int carreteraSiguienteTipo=0;
    int carreteraChoques=0;
    bool carreteraEnLodo=false;

    Estado carreteraEstado=Conduciendo;
    Vehiculo *carreteraPerseguidor=nullptr;
    Vehiculo *carreteraSegundoPerseguidor=nullptr;
    QGraphicsLineItem *carreteraSegundoAviso=nullptr;
    qreal carreteraSegundoDisparo=4;
    QPointF carreteraSegundoDestino;
    array<QPixmap,2> carreteraSpritesEdificios;
    array<QGraphicsPixmapItem *,6> carreteraEdificios{};
    void colocarEdificio(int indice, qreal altura);
    void actualizarEdificios(qreal avance);
    void actualizarDisparo(Vehiculo *, QGraphicsLineItem *, qreal &, QPointF &, qreal);
    QGraphicsEllipseItem *carreteraDibujoEscudo=nullptr;
    QGraphicsLineItem *carreteraAvisoDisparo=nullptr;
    QGraphicsSimpleTextItem *carreteraAvisoFinal=nullptr;
    array<Proyectil *,ConfiguracionCarretera::cantidadProyectiles> carreteraProyectiles{};
    qreal carreteraSeparacion=35, carreteraTiempoEscudo=0, carreteraRecarga=0, carreteraInmunidad=0;
    qreal carreteraSiguienteDisparo=3, carreteraEsperaReinicio=0;
    int carreteraResistencia=3;
    bool carreteraReinicioEmitido=false;
    QPointF carreteraDestinoDisparo;
    void actualizarPersecucion(qreal paso);
    void finalizar(bool victoria,const QString &mensaje);

    void colocarObstaculo(Objeto *objeto,qreal altura);

    // === EntradaHacienda: estado e implementacion de este rol ===
public:

    void entradaActualizar(qreal segundos);
    void entradaEstablecerDireccion(int horizontal);
    void entradaSaltar();
    void transformar();
    void entradaGolpear();
    void entradaReiniciar();
    void entradaEstablecerDificultad(Dificultad nueva);
    Dificultad entradaDificultadActual() const { return entradaDificultad; }

    Estado entradaObtenerEstado() const { return entradaEstado; }
    int numeroGuardias() const { return entradaCantidadGuardias; }
    qreal intervaloDisparos() const { return entradaIntervaloDisparo; }
    int entradaCorazonesRestantes() const { return entradaCorazones; }
    qreal sorpresaRestante() const { return entradaSorpresa; }
    Jugador *entradaObtenerJugador() const { return entradaJugador; }
    const array<Villano *,4> &entradaObtenerGuardias() const { return entradaGuardias; }
    const array<Proyectil *,24> &entradaObtenerProyectiles() const { return entradaBalas; }

private:
    void entradaDrawBackground(QPainter *,const QRectF &) ;
private:
    Dificultad entradaDificultad = Dificultad::Normal;
    void entradaActualizarPaso(qreal segundos);
    void entradaRecibirImpacto();

    void entradaActualizarGolpe();
    void entradaDisparar(Villano *guardia);
    Jugador *entradaJugador = nullptr;
    // La escena libera estos objetos; los contenedores solo guardan referencias.
    array<Villano *,4> entradaGuardias{};
    array<Proyectil *,24> entradaBalas{};
    array<qreal,4> entradaEsperaDisparo{};
    QGraphicsRectItem *entradaZonaGolpe = nullptr; // Hijo del jugador.
    QPixmap entradaPaisaje, entradaSuelo;
    Estado entradaEstado=Disfrazado;
    int entradaCorazones=3;
    int entradaCantidadGuardias=2;
    qreal entradaIntervaloDisparo=1.5;
    qreal entradaSorpresa=0, entradaInmunidad=0, entradaDuracionGolpe=0, entradaRecargaGolpe=0, entradaEsperaDerrota=0;
    bool entradaGolpeUsado=false, entradaDerrotaEmitida=false;

    // === ArenaPopeye: estado e implementacion de este rol ===
public:

    void arenaActualizar(qreal segundos);
    void arenaReiniciar();
    void arenaEstablecerDificultad(Dificultad nueva);
    Dificultad arenaDificultadActual() const { return arenaDificultad; }
    void arenaEstablecerDireccion(int horizontal);
    void arenaSaltar();
    void arenaGolpear();
    void arenaActivarEscudo();
    void activarAgilidad();
    void dispararA(const QPointF& destino);

    Estado arenaObtenerEstado() const
    {
        return arenaEstado;
    }
    Jugador* arenaObtenerJugador() const
    {
        return arenaJugador;
    }
    Villano* obtenerPopeye() const
    {
        return arenaPopeye;
    }
    int arenaCorazonesRestantes() const
    {
        return arenaCorazones;
    }
    bool arenaEscudoActivo() const
    {
        return arenaTiempoEscudo > 0;
    }
    bool agilidadActiva() const
    {
        return arenaTiempoAgilidad > 0;
    }
    bool tieneFatiga() const
    {
        return arenaTiempoFatiga > 0;
    }
    const array<Proyectil*, 24>& obtenerBalasEnemigas() const
    {
        return arenaBalasEnemigas;
    }
    const array<Proyectil*, 8>& obtenerBalasJugador() const
    {
        return arenaBalasJugador;
    }
    const vector<QRectF>& obtenerSuperficies() const
    {
        return arenaSuperficies;
    }

private:
    void arenaDrawBackground(QPainter*, const QRectF&) ;
    void arenaMousePressEvent(QGraphicsSceneMouseEvent*) ;
    void arenaMouseMoveEvent(QGraphicsSceneMouseEvent*) ;

private:
    Dificultad arenaDificultad = Dificultad::Normal;
    void arenaActualizarPaso(qreal segundos);
    void actualizarHabilidades(qreal segundos);
    void arenaActualizarJugador(qreal segundos);
    void actualizarProyectiles(qreal segundos);
    void arenaActualizarGolpe();
    void dispararEnemigo(TipoAtaque tipo);
    void terminarProyectil(Proyectil*, ResultadoAtaque resultado);
    void arenaRecibirImpacto();
    void comprobarVictoria();

    void apuntar(const QPointF& posicion);
    const vector<QRectF> arenaSuperficies { { 0, 460, 960, 80 }, { 170, 375, 170, 18 }, { 390, 300, 180, 18 },
        { 610, 375, 170, 18 } };
    const vector<QPointF> arenaDestinos { { 100, 460 }, { 480, 460 }, { 860, 460 }, { 245, 375 }, { 480, 300 },
        { 695, 375 } };
    Jugador* arenaJugador = nullptr;
    Villano* arenaPopeye = nullptr;
    // Items de la escena; los arrays y el vector no son propietarios.
    array<Proyectil*, 24> arenaBalasEnemigas { };
    array<Proyectil*, 8> arenaBalasJugador { };
    vector<QGraphicsRectItem*> arenaPisos;
    QGraphicsEllipseItem* arenaEscudo = nullptr;
    QGraphicsRectItem* arenaZonaGolpe = nullptr;
    QGraphicsLineItem *arenaMiraHorizontal = nullptr, *arenaMiraVertical = nullptr;
    QGraphicsSimpleTextItem* arenaAviso = nullptr;
    QPixmap arenaFondo;
    Estado arenaEstado = EnJuego;
    int arenaCorazones = 5, arenaSiguienteIdentificador = 0;
    qreal arenaInmunidad = 0, arenaEsperaDisparo = 0, arenaEsperaEnemigo = 2;
    qreal arenaTiempoEscudo = 0, arenaRecargaEscudo = 0, arenaTiempoAgilidad = 0, arenaTiempoFatiga = 0, arenaRecargaAgilidad = 0;
    qreal arenaTiempoGolpe = 0, arenaRecargaGolpe = 0, arenaSiguienteEspecial = 7, arenaAvisoEspecial = 0, arenaEsperaTransicion = 0;
    bool arenaGolpeUsado = false, arenaDerrotaEmitida = false, arenaContinuacionEmitida = false;
    int arenaDanoGolpe = 0;
    QPointF arenaObjetivoMouse { 800, 400 };

    // === Desenlace: estado e implementacion de este rol ===
public:

    void finalReiniciar(int corazonesConservados);
    void finalActualizar(qreal segundos);
    void continuar();
    void elegir(bool aceptarTrato);
    void finalEstablecerDireccion(int direccion);
    void finalSaltar();
    void finalGolpear();
    void finalActivarEscudo();
    Estado finalObtenerEstado() const
    {
        return finalEstado;
    }
    int finalCorazonesRestantes() const
    {
        return finalCorazones;
    }
    bool finalEscudoActivo() const
    {
        return finalTiempoEscudo > 0;
    }
    Jugador* finalObtenerJugador() const
    {
        return finalJugador;
    }
    Villano* obtenerEscobar() const
    {
        return finalEscobar;
    }
    const array<Proyectil*, 8>& finalObtenerProyectiles() const
    {
        return finalBalas;
    }

private:
    void finalDrawBackground(QPainter*, const QRectF&) ;

private:
    bool permiteMovimiento() const;
    void finalActualizarPaso(qreal segundos);
    void finalActualizarJugador(qreal segundos);
    void finalActualizarGolpe();
    void actualizarBalas(qreal segundos);
    void finalDisparar();
    void finalRecibirImpacto();
    void empezarEntrega();
    void empezarPortal();
    void terminar();
    void limpiarBalas();
    void finalPublicarInformacion();
    void actualizarPanel();

    Jugador* finalJugador = nullptr;
    Villano* finalEscobar = nullptr;
    array<Proyectil*, 8> finalBalas { }; // Propiedad de QGraphicsScene.
    array<QGraphicsEllipseItem*, 3> finalAnillos { };
    QGraphicsEllipseItem* finalEscudo = nullptr;
    QGraphicsRectItem* finalZonaGolpe = nullptr;
    QGraphicsRectItem* finalPanel = nullptr;
    QGraphicsTextItem* finalTextoPanel = nullptr;
    QPixmap finalFondo;
    Estado finalEstado = Dialogo;
    int finalCorazones = 6;
    bool finalAceptoTrato = false, finalDerrotaEmitida = false, finalReinicioEmitido = false;
    qreal finalEspera = 0, finalEsperaDisparo = 0, finalInmunidad = 0;
    qreal finalTiempoEscudo = 0, finalRecargaEscudo = 0, finalTiempoGolpe = 0, finalRecargaGolpe = 0;
    qreal finalTiempoPortal = 0;

    // === Hacienda: estado e implementacion de este rol ===
public:

    void rioActualizar(qreal segundos);
    void rioEstablecerDireccion(int horizontal);
    void rioSaltar();
    void establecerAgarre(bool activo);
    bool estaEnLiana() const;
    const array<Liana *,2> &obtenerLianas() const;
    void rioReiniciar();
    void rioEstablecerDificultad(Dificultad nueva);
    Dificultad rioDificultadActual() const { return rioDificultad; }

    Jugador *rioObtenerJugador() const;
    const vector<Objeto *> &obtenerPlataformas() const;
    Estado rioObtenerEstado() const;
    int vidasRestantes() const;

private:
    void rioDrawBackground(QPainter *, const QRectF &) ;
private:
    Dificultad rioDificultad = Dificultad::Normal;
    void rioActualizarPaso(qreal dt);
    void perderVida();
    void reaparecer();

    // Propiedad de QGraphicsScene; el vector solamente guarda referencias.
    vector<Objeto *> rioPlataformas;
    QPixmap rioTexturaAgua;
    QPixmap rioFondoPanoramico;
    qreal rioDesplazamientoAgua = 0;
    array<Liana *,2> rioLianas{};
    Liana *rioLianaActual = nullptr;
    bool rioBuscandoAgarre = false;
    bool rioRioCompletado = false;
    qreal rioBloqueoAgarre = 0;
    QPointF desplazamientoManos() const;
    void intentarAgarrar();
    Jugador *rioJugador = nullptr;
    Objeto *rioApoyo = nullptr;
    Estado rioEstado = EnJuego;
    int rioVidas = 3;
    qreal rioEspera = 0;
    QPointF rioPuntoSeguro;

public:
    bool estaHabilitado() const { return habilitado; }
    bool estaPausado() const { return pausado; }
    int volumenActual() const { return volumen; }
    int pistaActual() const { return pista; }
    QSoundEffect *obtenerEfecto(int evento) const;
    QMediaPlayer *obtenerMusica() const { return musica; }
    QAudioOutput *obtenerSalidaMusica() const { return salidaMusica; }
public slots:
    void reproducir(int evento);
    void establecerHabilitado(bool activo);
    void establecerPausa(bool pausa);
    void establecerVolumen(int porcentaje);
    void establecerMusica(int nuevaPista);
    void reiniciarMusica(int nuevaPista);
    void reiniciarPerry();
    void celebrarVictoriaPopeye();
    void detenerMusica();
    void sonarCamuflaje(bool activo);
signals:
    void efectoReproducido(int evento);
    void musicaIniciada(int pista);
private slots:
    void revisarEstadoMusica(QMediaPlayer::MediaStatus estado);
    void informarErrorMusica();
private:
    void cargarPista(int nuevaPista);
    void actualizarMusica();
    void detenerEfectos();
    // Objetos hijos: Qt los libera al destruir MainWindow.
    array<QSoundEffect *, Sonido::Total> efectos{};
    array<qint64, Sonido::Total> ultimoSonido{};
    // Un reproductor para todas las canciones: decodificacion progresiva del MP3.
    QMediaPlayer *musica;
    QAudioOutput *salidaMusica;
    QElapsedTimer reloj;
    bool habilitado = true, pausado = false;
    bool celebrando = false, victoriaEmitida = false, musicaTerminada = false;
    int volumen = 70, pista = Sonido::Perry, pistaPendiente = -1;

    // === Introduccion: estado e implementacion de este rol ===
public:

    bool estaActiva() const { return introActiva; }
    qreal tiempoActual() const { return introSegundos; }
    void avanzar(qreal dt);
public slots:
    void iniciar();
    void terminarIntroduccion();

private:
    void introPaintEvent(QPaintEvent *) ;
    void introKeyPressEvent(QKeyEvent *) ;
    void introKeyReleaseEvent(QKeyEvent *) ;
private slots:
    void introAnimar();
    void errorAudio();
private:
    void dibujarLaboratorio(QPainter &p);
    void dibujarHacienda(QPainter &p);
    void dibujarPortal(QPainter &p, QPointF centro, qreal escala);
    void dibujarActor(QPainter &p, const QPixmap &sprite, QPointF pies,
                      qreal altura, qreal giro = 0, qreal escala = 1, bool espejo = false);
    void dibujarSubtitulo(QPainter &p);
    QPixmap introLaboratorio, introHacienda, introDoctor, introDoctorAccion;
    array<QPixmap,4> introPerry, introPopeye, introEscobar;
    array<QPixmap,2> introPolicias;
    QTimer *introTimer = nullptr;
    QMediaPlayer *introMusica = nullptr;
    QAudioOutput *introSalida = nullptr;
    QElapsedTimer introReloj;
    qreal introSegundos = 0;
    bool introActiva = false, introPausada = false, introSilenciada = false;
    int introTeclaSalto = 0;

    // === MenuAnimado: estado e implementacion de este rol ===
public:

private:
    void menuPaintEvent(QPaintEvent*) ;

private:
    void prepararFondo();
    void prepararTitulo();
    QPixmap menuFondo, menuTitulo;

};
#endif
