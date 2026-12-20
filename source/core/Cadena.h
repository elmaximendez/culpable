#pragma once

#include "Ecualizador.h"

/*  La cadena de la escena del crimen (Víctima): EQ, compresor, saturación y
    limitador, en el orden que elija el usuario y cada uno con su apagado.

    COMPRESOR: con "Foco" puede escuchar y actuar sólo en una zona de la voz
      (graves, cuerpo, medios, presencia o aire), para cuando la dinámica por banda
      dice que salta una sola banda. En "Toda la voz" es un compresor común.
      Con foco, sólo se toca esa banda: salida = x + (g − 1)·banda(x), así que sin
      compresión el audio queda idéntico.
    SATURACIÓN: Cinta (suave, simétrica, redondea los agudos), Válvula (asimétrica,
      armónicos pares) y Transistor (más dura). Anti-aliasing por antiderivada.
    LIMITADOR: suave, sin anticipación (no agrega latencia): agarra los picos que
      pasan del techo con un codo y suelta despacio. */

namespace culpable::cadena
{

enum Modulo : int
{
    modEq = 0,
    modCompresor,
    modSaturacion,
    modLimitador,
    cantidadModulos
};

juce::String nombreModulo (int m);
juce::String nombreCortoModulo (int m);

enum Foco : int { focoToda = 0, focoGraves, focoCuerpo, focoMedios, focoPresencia, focoAire, cantidadFocos };
juce::String nombreFoco (int f);
/** Zona de cada foco (igual que las bandas de la dinámica). */
std::pair<float, float> zonaFoco (int f);

enum Caracter : int { cinta = 0, valvula, transistor, excitador, cantidadCaracteres };
juce::String nombreCaracter (int c);

/** Modelos de compresor, por cómo se comportan los clásicos (sin copiar ninguno):
    FET (rapidísimo, con mordida; con el ratio al máximo hace "todos los botones"),
    Óptico (lento y suave, suelta según cuánto comprimió), VCA (limpio y preciso) y
    Válvula (ratio variable: cuanto más fuerte llega, más aprieta, con codo muy ancho). */
enum ModeloCompresor : int { fet = 0, optico, vca, valvulaMu, diodo, opticoValvula, cantidadModelos };
juce::String nombreModelo (int m);
juce::String caracterModelo (int m);

/** Tipos de limitador: Suave (codo ancho, suelta despacio) y Clip (recorta redondo). */
enum TipoLimitador : int { limSuave = 0, limClip, cantidadTiposLim };
juce::String nombreTipoLimitador (int t);
juce::String caracterCaracter (int c);

struct Ajustes
{
    struct Compresor
    {
        bool encendido = false;
        int modelo = vca;
        int foco = focoToda;
        float umbralDb = -18, ratio = 3, ataqueMs = 10, relajoMs = 120, gananciaDb = 0, mezcla = 100;
        bool operator== (const Compresor&) const = default;
    } comp;

    struct Saturacion
    {
        bool encendido = false;
        int caracter = cinta;
        float drive = 2, tonoDb = 0, mezcla = 100, salidaDb = 0;
        bool operator== (const Saturacion&) const = default;
    } sat;

    struct Limitador
    {
        bool encendido = false;
        int tipo = limSuave;
        float entradaDb = 0, techoDb = -1, relajoMs = 80;
        bool operator== (const Limitador&) const = default;
    } lim;

    bool operator== (const Ajustes&) const = default;
};

/** El orden de la cadena: cuatro módulos, cada uno una vez. */
using Orden = std::array<int, cantidadModulos>;
Orden ordenPorDefecto();
juce::String ordenATexto (const Orden& o);
Orden ordenDesdeTexto (const juce::String& t);
uint32_t empacar (const Orden& o);
Orden desempacar (uint32_t v);

// --- Parámetros (se suman a los del EQ) -------------------------------------

void agregarParametros (juce::AudioProcessorValueTreeState::ParameterLayout& l);

struct Lector
{
    void conectar (juce::AudioProcessorValueTreeState& v);
    Ajustes leer() const noexcept;
    std::atomic<float>* p[32] {};
};

void escribirTodo (juce::AudioProcessorValueTreeState& v, const Ajustes& a);

/** Curvas, para dibujar: salida (dB) del compresor para una entrada (dB), estática. */
float curvaCompresor (const Ajustes::Compresor& c, float entradaDb);
/** Salida de la saturación para una entrada (lineal), estática. */
float curvaSaturacion (const Ajustes::Saturacion& s, float x);

// --- Motores ----------------------------------------------------------------

class Compresor
{
public:
    void preparar (double sr, int canales);
    void reiniciar();
    void procesar (juce::AudioBuffer<float>&, const Ajustes::Compresor&) noexcept;
    /** Reducción de ganancia del último bloque (dB, positiva). */
    float reduccionDb() const noexcept { return reduccion.load (std::memory_order_relaxed); }

private:
    static constexpr int kMax = 8;
    double sr = 48000;
    int canales = 2, focoArmado = -1;
    Biquad pa, pb;
    std::array<EstadoBiquad, kMax> detPa {}, detPb {}, banPa {}, banPb {};
    float env = 0;       // nivel del detector (dB)
    float gSuave = 1;
    std::vector<float> banda; // banda filtrada de un canal (sólo con foco)
    std::atomic<float> reduccion { 0 };
};

class Saturador
{
public:
    void preparar (double sr, int canales);
    void reiniciar();
    void procesar (juce::AudioBuffer<float>&, const Ajustes::Saturacion&) noexcept;

private:
    static constexpr int kMax = 8;
    double sr = 48000;
    int canales = 2;
    struct Estado { double x1 = 0, g1 = 0; float dcX = 0, dcY = 0, lp = 0; EstadoBiquad tono, ex; };
    std::array<Estado, kMax> est {};
    float rDc = 0.999f, aLp = 1;
    Biquad tono, exPa;
    float tonoArmado = 1000;
    bool exArmado = false;
    float driveSuave = 0;
};

class Limitador
{
public:
    void preparar (double sr, int canales);
    void reiniciar();
    void procesar (juce::AudioBuffer<float>&, const Ajustes::Limitador&) noexcept;
    float reduccionDb() const noexcept { return reduccion.load (std::memory_order_relaxed); }

private:
    double sr = 48000;
    float g = 1;
    std::atomic<float> reduccion { 0 };
};

} // namespace culpable::cadena
