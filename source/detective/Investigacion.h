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
    caeEnMono,
    limitador,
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
};

struct Veredicto
{
    bool ok = false;
    juce::String error;
    Sintoma sintoma = Sintoma::barro;
    bool sintomaAutomatico = false;
    float excesoDb = 0;
    float vozEnSuBanda = -1;       // automático: % de 1–4 kHz que es de la voz mientras canta (−1: sin Víctima)
    InfoSintoma info;
    int64_t posFin = 0;
    double sampleRate = 48000;
    int cuadrosUsados = 0;
    std::vector<Sospechoso> sospechosos; // ordenados de más a menos culpable
    float sinTestigo = 0;                // % que no explica ningún testigo
    juce::String informe;
    std::vector<float> espectroDb; // master promediado en la ventana (para dibujar)
    std::vector<float> espectroMonoDb; // "Se cae en mono": el mismo master sumado a mono
    float fraccionBanda = 0;       // energía de la banda / energía total del master
    float perdidaMonoDb = 0;       // "Se cae en mono": cuánto se pierde por cancelación en la banda
    float picoDb = -100;           // "Pega en el limitador": pico del master (dBFS)
    float crestaDb = 0;            // pico sobre el promedio
};

class Investigacion
{
public:
    static Veredicto investigar (bus::Comisaria& c, int lugarDetective, Sintoma s,
                                 const CodigoPenal& codigo, double segundos = 2.0);

    /** Estima la ganancia (fader + paneo) entre cada pista y el master por mínimos
        cuadrados no negativos. pistas[i][f] es el espectro complejo del cuadro f. */
    static std::vector<double> estimarGanancias (const std::vector<std::vector<std::vector<std::complex<float>>>>& pistas,
                                                 const std::vector<std::vector<std::complex<float>>>& master,
                                                 int bin0, int bin1);

    /** Igual que la otra, pero cada pista es medio + signo · lateral (L con +1, R con −1). */
    static std::vector<double> estimarGanancias (const std::vector<std::vector<std::vector<std::complex<float>>>>& medio,
                                                 const std::vector<std::vector<std::vector<std::complex<float>>>>& lado,
                                                 const std::vector<std::vector<std::complex<float>>>& masterMedio,
                                                 const std::vector<std::vector<std::complex<float>>>& masterLado,
                                                 float signo, int bin0, int bin1);

    /** Aporte de cada pista (en %) a la energía del master en [bin0, bin1]. */
    static std::vector<double> proyectar (const std::vector<std::vector<std::vector<std::complex<float>>>>& pistas,
                                          const std::vector<std::vector<std::complex<float>>>& master,
                                          const std::vector<double>& ganancias,
                                          const std::vector<bool>& cuadrosValidos, int bin0, int bin1);
};

} // namespace culpable
