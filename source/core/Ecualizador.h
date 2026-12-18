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
    lampara = 0,
    consola = 1,
    cantidadPersonalidades
};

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

    bool operator== (const Ajustes&) const = default;
};

/** Hasta 6 biquads en cascada con los ajustes dados (sin la saturación). */
struct Filtros
{
    std::array<Biquad, 6> b;
    int n = 0;
};

Filtros armarFiltros (const Ajustes& a, double sr);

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

    std::atomic<float>* p[32] {};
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

private:
    void recalcular (const Ajustes& a);

    static constexpr int kSub = 32;
    static constexpr int kMaxCanales = 8;

    double sr = 48000;
    int canales = 2;
    Ajustes suave;   // los valores continuos van siguiendo a los pedidos
    bool hayAjustes = false;
    Filtros filtros;
    std::array<std::array<EstadoBiquad, 6>, kMaxCanales> estados {};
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
