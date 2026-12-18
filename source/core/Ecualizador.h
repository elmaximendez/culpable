#pragma once

#include "Comun.h"

/*  El EQ de la Víctima, con "personalidades": cada una es un carácter propio,
    inspirado en cómo sonaban los equipos analógicos de una época, con sus propios
    controles. No copian ningún equipo con nombre.

    LÁMPARA (válvulas, suave para el brillo):
      frecuencias por pasos como en los aparatos viejos, curvas anchas, graves con
      "realce" y "atenuar" que se pueden usar a la vez (sube abajo y deja un pozo
      justo arriba), aire ancho y una válvula que suma armónicos pares (Calor).

    CONSOLA (más mordida):
      frecuencias continuas, pasa altos, dos medios con Q que se angosta cuanto más
      subís o bajás (Q proporcional) y un transformador que suma armónicos impares
      (Mordida).

    Lo comparten la Víctima (que procesa) y el Detective (que dicta la sentencia y
    necesita saber qué bandas tiene cada personalidad). */

namespace culpable::eq
{

enum Personalidad : int
{
    lampara = 0, // pasivo de válvulas (graves que suben y se atenúan a la vez)
    consola = 1, // de consola, Q proporcional y transformador
    grafico = 2, // gráfico de rack: 10 bandas fijas por octava, Q proporcional
    digital = 3, // quirúrgico y limpio: tres campanas con Q libre, pasa altos y pasa bajos
    dinamico = 4,// dos bandas que actúan sólo cuando esa zona se pasa del umbral
    claseA = 5,  // de inductores y pasos fijos, con el hierro del transformador
    aire = 6,    // bandas anchas fijas y un estante de aire muy ancho (hasta 40 kHz)
    cantidadPersonalidades
};

constexpr int kBandasGrafico = 10;
const std::array<float, kBandasGrafico>& frecuenciasGrafico();

// Pasos de la Clase A y del Aire
const std::vector<float>& pasosPasaAltosClaseA(); // 0 = apagado
const std::vector<float>& pasosGravesClaseA();
const std::vector<float>& pasosMediosClaseA();
const std::vector<float>& pasosAire();
constexpr int kBandasAire = 5;
const std::array<float, kBandasAire>& frecuenciasAire();

juce::String nombrePersonalidad (int p);
juce::String caracterPersonalidad (int p);

// Bandas de cada personalidad (lo que mueve una sentencia).
enum BandaLampara : int { lamGraves = 0, lamMedios, lamAire, lamSuavizar };
enum BandaConsola : int { conPasaAltos = 0, conGraves, conMediosGraves, conMediosAgudos, conAgudos };

// Frecuencias por pasos de la Lámpara.
const std::vector<float>& pasosGravesLampara();
const std::vector<float>& pasosMediosLampara();
const std::vector<float>& pasosAireLampara();
int pasoMasCercano (const std::vector<float>& pasos, float hz);

struct Ajustes
{
    bool encendido = true;
    int personalidad = lampara;

    struct Lampara
    {
        int gravesPaso = 2;   // 60 Hz
        float realce = 0, atenuar = 0; // 0..10
        int mediosPaso = 5;   // 2 kHz
        float mediosDb = 0;   // ±10
        int airePaso = 3;     // 10 kHz
        float aire = 0;       // 0..10
        float suavizar = 0;   // 0..10
        float calor = 0;      // 0..10
        float salidaDb = 0;
        bool operator== (const Lampara&) const = default;
    } lam;

    struct Consola
    {
        float pasaAltosHz = 20; // 20 = apagado
        float gravesHz = 100, gravesDb = 0;
        float mgHz = 400, mgDb = 0, mgQ = 1.0f;
        float maHz = 3000, maDb = 0, maQ = 1.0f;
        float agudosHz = 10000, agudosDb = 0;
        float mordida = 0;      // 0..10
        float salidaDb = 0;
        bool operator== (const Consola&) const = default;
    } con;

    struct Grafico
    {
        std::array<float, kBandasGrafico> db {};
        float salidaDb = 0;
        bool operator== (const Grafico&) const = default;
    } gra;

    struct Campana
    {
        float hz = 1000, db = 0, q = 1;
        bool operator== (const Campana&) const = default;
    };

    struct Digital
    {
        float pasaAltosHz = 20, pasaBajosHz = 20000; // en los extremos = apagados
        std::array<Campana, 3> c { { { 250, 0, 1 }, { 1500, 0, 1 }, { 6000, 0, 1 } } };
        bool operator== (const Digital&) const = default;
    } dig;

    struct BandaDinamica
    {
        float hz = 3000, q = 2, umbralDb = -30, rangoDb = 0; // rango < 0: baja cuando se pasa
        bool operator== (const BandaDinamica&) const = default;
    };

    struct Dinamico
    {
        std::array<BandaDinamica, 2> b { { { 300, 1.2f, -30, 0 }, { 3500, 2, -30, 0 } } };
        float ataqueMs = 5, relajoMs = 120;
        bool operator== (const Dinamico&) const = default;
    } din;

    struct ClaseA
    {
        int pasaAltosPaso = 0, gravesPaso = 1, mediosPaso = 3;
        float gravesDb = 0, mediosDb = 0, agudosDb = 0;
        float hierro = 0, salidaDb = 0;
        bool operator== (const ClaseA&) const = default;
    } ca;

    struct Aire
    {
        std::array<float, kBandasAire> db {};
        int airePaso = 3;
        float aireDb = 0, salidaDb = 0;
        bool operator== (const Aire&) const = default;
    } ai;

    bool operator== (const Ajustes&) const = default;
};

/** Hasta 6 biquads en cascada con los ajustes dados (sin la saturación). */
struct Filtros
{
    std::array<Biquad, 12> b;
    int n = 0;
};

/** gananciasDinamicas: lo que están moviendo ahora las bandas del Dinámico (dB); sin
    eso se dibuja hasta dónde podrían llegar. */
Filtros armarFiltros (const Ajustes& a, double sr, const float* gananciasDinamicas = nullptr);

/** Respuesta de los filtros en dB (para dibujar la curva y para las pruebas). */
float respuestaDb (const Filtros& f, double sr, float hz);

/** Q proporcional de la Consola: se angosta cuanto más se mueve. */
float qProporcional (float q, float db);

// --- Parámetros -------------------------------------------------------------

juce::AudioProcessorValueTreeState::ParameterLayout crearParametros();

/** Punteros a los valores crudos, para leer en el hilo de audio sin buscar por nombre. */
struct Lector
{
    void conectar (juce::AudioProcessorValueTreeState& v);
    Ajustes leer() const noexcept;

    std::atomic<float>* p[96] {};
};

/** Pone un ajuste en un parámetro (hilo de mensajes; avisa al DAW). */
void escribir (juce::AudioProcessorValueTreeState& v, const char* id, float valorReal);
void escribirTodo (juce::AudioProcessorValueTreeState& v, const Ajustes& a);

// --- Sentencia de EQ (la dicta el Detective) -------------------------------

struct Movimiento
{
    int banda = 0;
    float hz = 1000, db = 0, q = 1;
};

struct Propuesta
{
    bool activa = false;
    int personalidad = consola;
    std::vector<Movimiento> movimientos;

    juce::String describir() const;
};

/** Aplica la propuesta sobre unos ajustes (cambia de personalidad y enciende el EQ). */
Ajustes aplicar (Ajustes a, const Propuesta& p);

// --- Motor ------------------------------------------------------------------

/** Procesa el EQ: filtros con los parámetros suavizados (sin clics al mover una
    perilla) y la saturación con anti-aliasing por antiderivada (sin latencia). */
class Motor
{
public:
    void preparar (double sr, int canales);
    void reiniciar();
    void procesar (juce::AudioBuffer<float>& buffer, const Ajustes& a) noexcept;
    /** Cuánto mueve ahora cada banda del Dinámico (dB). */
    float gananciaDinamica (int i) const noexcept { return gDin[(size_t) i].load (std::memory_order_relaxed); }

private:
    void recalcular (const Ajustes& a);
    bool detectarDinamico (const juce::AudioBuffer<float>& buffer, int i0, int m) noexcept;

    static constexpr int kSub = 32;
    static constexpr int kMaxCanales = 8;

    double sr = 48000;
    int canales = 2;
    Ajustes suave;   // los valores continuos van siguiendo a los pedidos
    bool hayAjustes = false;
    Filtros filtros;
    std::array<std::array<EstadoBiquad, 12>, kMaxCanales> estados {};

    // Dinámico: detector por banda
    std::array<Biquad, 2> detector;
    std::array<EstadoBiquad, 2> estDetector {};
    std::array<float, 2> envDin { -120.0f, -120.0f }, gDinActual {};
    std::array<std::atomic<float>, 2> gDin {};
    float ganSalida = 1;

    struct EstadoSat
    {
        double x1 = 0, g1 = 0; // entrada y antiderivada anteriores (ADAA)
        float dcX = 0, dcY = 0;
    };
    std::array<EstadoSat, kMaxCanales> sat {};
    float rDc = 0.999f;
};

} // namespace culpable::eq
