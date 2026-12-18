#pragma once

#include "../core/Cadena.h"
#include "../core/Perfiles.h"

/*  Dinámica por banda: mide, mientras suena la voz, cuánto se mueve el nivel en
    cada zona de frecuencia. Una banda que casi no se mueve está sobrecomprimida
    (aplastada); una que salta mucho pide compresión (o un EQ dinámico en esa zona).

    Cómo se mide: la salida de la Víctima se separa en 5 bandas; cada 30 ms se toma
    el nivel RMS de cada una. Sólo cuentan las ventanas donde la voz canta (el nivel
    total no está a más de 30 dB de los picos) y donde esa banda suena (a menos de
    30 dB de sus propios picos: una ese no cuenta como "graves en silencio"). El "rango" de una banda es la
    distancia entre su nivel alto (percentil 95) y su nivel bajo (percentil 10).
    Se compara con lo esperado para una voz principal (ajustado por género) y con el
    rango de la voz entera: si una zona se mueve mucho menos que el resto, algo la
    está aplastando sólo a ella (un multibanda o un de-esser pasado). */

namespace culpable
{

class Dinamica
{
public:
    static constexpr int kBandas = 5;

    struct InfoBanda
    {
        const char* nombre;
        float loHz, hiHz;
        float minDb, maxDb; // rango esperado (P95 − P10) en una voz bien comprimida
    };
    static const std::array<InfoBanda, kBandas>& bandas();

    enum class Estado { sinDatos, aplastada, enRegla, salta };

    struct Lectura
    {
        Estado estado = Estado::sinDatos;
        float rangoDb = 0, p10 = 0, p95 = 0;
        float minDb = 0, maxDb = 0; // lo esperado con el código penal elegido
        float frenteAlTotalDb = 0;  // rango de la banda − rango de la voz entera
    };

    struct Informe
    {
        std::array<Lectura, kBandas> banda;
        Lectura total;
        double segundosVoz = 0;
        juce::String texto;
    };

    /** La cadena que propone Culpable para esta voz, según cómo se mueve antes de la
        cadena (informe de la entrada). */
    struct Propuesta
    {
        bool lista = false;
        cadena::Ajustes ajustes;
        cadena::Orden orden = cadena::ordenPorDefecto();
        juce::String texto;
    };
    static Propuesta proponer (const Informe& entrada, cadena::Ajustes actual);

    // --- Hilo de audio ----------------------------------------------------------
    void preparar (double sr);
    void procesar (const float* x, int n) noexcept;

    // --- Hilo de mensajes -------------------------------------------------------
    /** Vacía lo que midió el audio. Devuelve true si hubo ventanas nuevas. */
    bool recoger();
    void reiniciar();
    Informe informe (const CodigoPenal& codigo) const;
    double segundosMedidos() const { return (double) filas.size() * segVentana; }

private:
    struct Fila
    {
        float db[kBandas + 1]; // la última es la voz entera
    };

    // Audio
    std::array<std::array<Biquad, 2>, kBandas> filtros;
    std::array<std::array<EstadoBiquad, 2>, kBandas> estados {};
    std::array<double, kBandas + 1> suma {};
    int largoVentana = 1440, enVentana = 0;
    juce::AbstractFifo cola { 2048 };
    std::vector<Fila> buffer = std::vector<Fila> (2048);

    // Mensajes
    std::vector<Fila> filas;
    double segVentana = 0.03;
};

juce::String nombreEstado (Dinamica::Estado e);

} // namespace culpable
