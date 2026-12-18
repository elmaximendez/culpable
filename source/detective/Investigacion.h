#pragma once

#include "../core/Comisaria.h"
#include "../core/Perfiles.h"

#include <complex>

namespace culpable
{

enum class Sintoma : int
{
    automatico = -1,
    barro = 0,
    chillido,
    sibilancia,
    retumbe,
    tapaLaVoz,
    cantidad
};

struct InfoSintoma
{
    juce::String nombre, explicacion;
    float loHz, hiHz;
    int condicion; // bus::Condicion para la sentencia
};

InfoSintoma infoSintoma (Sintoma s);

enum class Papel
{
    culpable,
    complice,
    cancela,   // aporta en negativo: se cancela con el resto
    inocente,
    coartada,  // estaba en silencio en esa banda
    victima    // la voz principal (en "Tapa la voz")
};

juce::String nombrePapel (Papel p);

struct Sospechoso
{
    int lugar = -1;
    bus::Meta meta;
    float porcentaje = 0;   // aporte proyectado sobre el master; la suma da 100
    float coincidencia = 0; // "huella": parecido espectral con la evidencia (0..1)
    float energiaRelDb = -120;
    float ganancia = 1;     // fader estimado entre el Testigo y el master
    Papel papel = Papel::inocente;
    juce::String sentencia;
    bus::DatosSentencia datos; // lo que se ejecuta si se aprieta "Ejecutar sentencia"
    eq::Propuesta eq;          // sólo la Víctima: el EQ que se carga en su escena del crimen
};

struct Veredicto
{
    bool ok = false;
    juce::String error;
    Sintoma sintoma = Sintoma::barro;
    bool sintomaAutomatico = false;
    float excesoDb = 0;
    InfoSintoma info;
    int64_t posFin = 0;
    double sampleRate = 48000;
    int cuadrosUsados = 0;
    std::vector<Sospechoso> sospechosos; // ordenados de más a menos culpable
    float sinTestigo = 0;                // % que no explica ningún testigo
    juce::String informe;
    double segundosEscuchados = 0;
    juce::StringArray dentroDeBus;       // pistas que no cuentan aparte (ya están en un bus)
    std::vector<float> espectroDb; // master promediado en la ventana (para dibujar)
    float fraccionBanda = 0;       // energía de la banda / energía total del master
};

using Espectro = std::vector<std::complex<float>>;

/*  Expediente: lo que el Detective fue juntando mientras escuchaba. Guarda sólo
    sumas (no el audio), así puede escuchar un tema entero sin gastar memoria:
    con eso alcanza para estimar los faders y el aporte de cada pista. */
struct Expediente
{
    static constexpr int kBandas = (int) Sintoma::cantidad;

    struct Banda
    {
        std::array<double, bus::kSlots> cruce {};    // Re Σ X_i M*
        std::array<double, bus::kSlots> energia {};  // Σ |X_i|²
        std::array<double, bus::kSlots> absCruce {}; // Σ |X_i| |M|
        double master = 0;                           // Σ |M|²
        int cuadros = 0;
    };

    double sr = 48000.0;
    int64_t primerCuadro = std::numeric_limits<int64_t>::min();
    int64_t ultimoCuadro = std::numeric_limits<int64_t>::min();
    int cuadrosMaster = 0;   // cuadros analizados (con master sonando)
    int cuadrosPerdidos = 0; // no se alcanzaron a leer
    std::array<bus::Meta, bus::kSlots> metas;
    std::array<int, bus::kSlots> presentes {};
    std::vector<double> A = std::vector<double> ((size_t) (bus::kSlots * bus::kSlots), 0.0);
    std::vector<double> b = std::vector<double> ((size_t) bus::kSlots, 0.0);
    std::array<Banda, kBandas> bandas;
    Banda vozCantando;       // "Tapa la voz": sólo cuando canta la voz
    double maxVoz = 0;
    std::vector<double> potencia = std::vector<double> ((size_t) bus::kBins, 0.0);
    std::vector<float> envolvente; // nivel del master por cuadro (dB), para la escena

    double segundos() const { return (double) cuadrosMaster * bus::kSalto / sr; }

    /** Suma un cuadro. sujetos[i] vacío = ese lugar no tiene cuadro. Con enVentana en
        false sólo sirve para estimar faders. */
    void acumular (int64_t indice, const Espectro& master, const std::array<Espectro, bus::kSlots>& sujetos, bool enVentana);
};

/** Escucha larga: lee los cuadros nuevos de la Comisaría a medida que llegan. */
class Interrogatorio
{
public:
    void empezar (bus::Comisaria& c, int lugarDetective);
    /** Lee lo que haya llegado desde la última vez. inicioTramo: primer cuadro de la
        reproducción actual (si el DAW saltó, se sigue desde ahí). Devuelve cuántos sumó. */
    int recoger (bus::Comisaria& c, int64_t inicioTramo = std::numeric_limits<int64_t>::min());
    const Expediente& expediente() const { return x; }

private:
    Expediente x;
    int lugarDet = -1;
    int64_t siguiente = std::numeric_limits<int64_t>::min();
};

class Investigacion
{
public:
    /** Analiza los últimos "segundos" que quedan en la Comisaría. */
    static Veredicto investigar (bus::Comisaria& c, int lugarDetective, Sintoma s,
                                 const CodigoPenal& codigo, double segundos = 2.0);

    /** Arma el veredicto con lo que se juntó (escucha larga o ventana corta). */
    static Veredicto juzgar (const Expediente& x, Sintoma s, const CodigoPenal& codigo);

    /** La frecuencia donde más sobresale el master dentro de [lo, hi] (con la pendiente del género). */
    static float picoEnBanda (const std::vector<float>& espectroDb, double sr, float lo, float hi, float pendienteDbOct);

    /** El EQ que se le dicta a la voz para un síntoma (vacío si no corresponde). */
    static eq::Propuesta propuestaParaLaVoz (Sintoma s, float porcentajeVoz, float picoHz, float db);

    /** Mínimos cuadrados no negativos: A g = b con g >= 0 (A de n×n). */
    static std::vector<double> resolverGanancias (const std::vector<double>& A, const std::vector<double>& b, int n);
};

} // namespace culpable
