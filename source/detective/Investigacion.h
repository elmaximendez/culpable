#pragma once

#include "../core/Comisaria.h"
#include "../core/Perfiles.h"

#include <complex>

namespace culpable
{

enum class Sintoma : int
{
    automatico = -1,
    // Síntomas generales de la mezcla
    barro = 0,
    chillido,
    sibilancia,
    retumbe,
    tapaLaVoz,
    caeEnMono,
    limitador,
    // Delitos contra la voz
    asfixia,
    fuegoAmigo,
    suplantacion,
    celular,
    cantidad
};

constexpr int kPrimerDelito = (int) Sintoma::asfixia;

struct InfoSintoma
{
    juce::String nombre, explicacion;
    float loHz, hiHz;
    int condicion; // bus::Condicion para la sentencia
    bool necesitaVictima = false;
};

InfoSintoma infoSintoma (Sintoma s);

enum class Papel
{
    culpable,
    complice,
    cancela,    // aporta en negativo, o se cancela en mono
    inocente,
    coartada,   // estaba en silencio en esa banda
    victima,    // la voz principal
    desaparece  // en el celular deja de oírse
};

juce::String nombrePapel (Papel p);

struct Sospechoso
{
    int lugar = -1;
    int pista = -1;         // índice en la Ventana
    bus::Meta meta;
    float porcentaje = 0;   // aporte proyectado sobre el master; la suma da 100
    float coincidencia = 0; // "huella": parecido espectral con la evidencia (0..1)
    float energiaRelDb = -120;
    float ganancia = 1;     // fader estimado entre el Testigo y el master
    float correlacion = 1;  // entre L y R en la banda (se cae en mono si es negativa)
    float retrasoMs = 0;    // coros: cuánto se le corren a la voz
    Papel papel = Papel::inocente;
    juce::String nota;      // dato extra para el informe ("en el resto: 22%")
    juce::String sentencia;
    eq::Propuesta eq;          // sólo la Víctima: el EQ que se carga en su escena del crimen
    bus::DatosSentencia datos; // lo que se ejecuta si se aprieta "Ejecutar sentencia"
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
    std::vector<float> espectroDb; // master promediado en la ventana (para dibujar)
    float fraccionBanda = 0;       // energía de la banda / energía total del master
};

using Espectro = std::vector<std::complex<float>>;

/** Lo que la Comisaría tiene de los últimos segundos: el master y cada pista,
    cuadro por cuadro, con los faders ya estimados. Se lee una vez y se puede
    analizar con varios síntomas (la Patrulla lo aprovecha). */
struct Ventana
{
    bool ok = false;
    juce::String error;
    double sr = 48000;
    int64_t K = 0;          // índice del último cuadro
    int total = 0;          // cuadros leídos (≈4 s)
    int cuadrosVentana = 0; // los últimos "segundos"

    std::vector<Espectro> master, masterLado;
    std::vector<float> masterPico;
    std::vector<bool> enVentana; // cuadros de la ventana de análisis con master

    std::vector<int> lugares;
    std::vector<bus::Meta> metas;
    std::vector<std::vector<Espectro>> pistas, lados; // lado vacío si la pista es mono
    std::vector<std::vector<float>> picos;
    std::vector<double> ganancias;
    int victima = -1; // índice en pistas
    juce::StringArray dentroDeBus; // pistas que no cuentan aparte (ya están en un bus)

    int64_t indice (int f) const { return K - total + 1 + f; }
    double segundosDe (int f) const { return (double) (indice (f) * bus::kSalto) / sr; }
};

class Investigacion
{
public:
    static Veredicto investigar (bus::Comisaria& c, int lugarDetective, Sintoma s,
                                 const CodigoPenal& codigo, double segundos = 2.0);

    static Ventana leerVentana (bus::Comisaria& c, int lugarDetective, double segundos = 2.0);
    static Veredicto analizar (const Ventana& w, Sintoma s, const CodigoPenal& codigo);

    /** Cuánto se pasa la mezcla en ese síntoma (dB). Para barro, chillido, sibilancia,
        retumbe y "se cae en mono"; para asfixia, cuánto espacio le falta a la voz.
        Devuelve la banda donde lo vio. */
    static float exceso (const Ventana& w, Sintoma s, const CodigoPenal& codigo, float* loHz = nullptr, float* hiHz = nullptr);

    /** Cuadros de la ventana donde la voz principal canta (energía en la banda > 1% del máximo). */
    static std::vector<bool> cantando (const Ventana& w, float loHz = 300.0f, float hiHz = 4000.0f);

    /** Estima la ganancia (fader + paneo) entre cada pista y el master por mínimos
        cuadrados no negativos. pistas[i][f] es el espectro complejo del cuadro f. */
    static std::vector<double> estimarGanancias (const std::vector<std::vector<Espectro>>& pistas,
                                                 const std::vector<Espectro>& master,
                                                 int bin0, int bin1);

    /** Aporte de cada pista (en %) a la energía del master en [bin0, bin1].
        peso (opcional): peso de potencia por bin (por ejemplo, el parlante de un celular). */
    static std::vector<double> proyectar (const std::vector<std::vector<Espectro>>& pistas,
                                          const std::vector<Espectro>& master,
                                          const std::vector<double>& ganancias,
                                          const std::vector<bool>& cuadrosValidos, int bin0, int bin1,
                                          const std::vector<float>* peso = nullptr);

    /** Retraso de a respecto de b en muestras (positivo: a llega tarde), por correlación
        cruzada con fase (GCC-PHAT) sobre los cuadros marcados. fuerza: 0..1. */
    static int retraso (const std::vector<Espectro>& a, const std::vector<Espectro>& b, const std::vector<bool>& usar,
                        double sr, float loHz, float hiHz, int maxMuestras, float* fuerza = nullptr);

    /** Respuesta (en potencia) del parlante de un celular, por bin. */
    static std::vector<float> pesoCelular (double sr);

    /** La frecuencia donde más sobresale el master dentro de [lo, hi] (con la pendiente del género). */
    static float picoEnBanda (const std::vector<float>& espectroDb, double sr, float lo, float hi, float pendienteDbOct);

    /** El EQ que se le dicta a la voz para un síntoma (vacío si no corresponde). */
    static eq::Propuesta propuestaParaLaVoz (Sintoma s, float porcentajeVoz, float picoHz, float db);
};

} // namespace culpable
