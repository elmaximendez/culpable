#pragma once

#include "../core/Comisaria.h"
#include "../core/Perfiles.h"
#include "Evidencia.h"
#include "Alineador.h"
#include "Letra.h"

#include <map>

namespace culpable
{

/** Un tramo continuo de la toma, grabado durante el modo investigación. */
struct Segmento
{
    int64_t inicio = 0;
    std::vector<float> muestras;
};

/** Huella de la voz para detectar "Evidencia alterada": nivel por bloque de 256 muestras. */
struct TramoHuella
{
    static constexpr int kBloque = 256;
    int64_t primerBloque = 0; // índice absoluto (posición / kBloque)
    std::vector<int8_t> db;   // dBFS redondeado, -100 = silencio
};

/** Lo que vio un Testigo de la cadena de la voz (o la propia Víctima) en cada cuadro de la Comisaría. */
struct MedicionCadena
{
    int lugar = -1;
    int paso = 0;          // 1, 2, ... ; la Víctima usa 1000
    juce::String nombre;
    std::map<int64_t, std::pair<float, float>> cuadros; // índice -> (energía eses, energía cuerpo)
};

/** "Asfixia": la voz sobrecomprimida. Se nota en dos cosas: las respiraciones quedan casi
    tan fuertes como el canto, y el nivel casi no cambia entre frase y frase. */
struct Asfixia
{
    int respiraciones = 0;
    float respiracionDb = -100; // mediana del nivel de las respiraciones respecto del cuerpo de la voz
    float rangoDb = -1;         // cuánto se mueve el nivel cantado (p90 − p10 de ventanas de 250 ms); −1: no se pudo medir
    bool respiracionesInfladas = false, sinDinamica = false;
    bool hay() const { return respiracionesInfladas || sinDinamica; }

    static constexpr float kRangoMinimoDb = 6.0f; // menos que esto, la voz no respira
};

struct ResultadoForense
{
    std::vector<Evidencia> evidencias;
    PerfilVoz perfil;
    std::vector<bus::Intervalo> frases;
    std::vector<TramoHuella> huella;
    int eventosAlineados = 0;
    bool alineacionFonetica = false;                      // la letra se alineó fono por fono
    int lineasSinCantar = 0;                              // líneas de la letra que no están en la toma
    std::vector<std::pair<int64_t, int64_t>> palabras;    // cuándo suena cada palabra (-1 si no se cantó)
    Asfixia asfixia;
};

class Forense
{
public:
    static ResultadoForense analizar (const std::vector<Segmento>& tramos, double sr,
                                      const CodigoPenal& codigo, const std::optional<PerfilVoz>& previo,
                                      const juce::String& letra);

    /** Texto del diagnóstico de asfixia para el informe (vacío si no hay nada que decir). */
    static juce::String informeAsfixia (const Asfixia& a, const CodigoPenal& codigo);

    /** Mide energía de eses y de cuerpo en un cuadro de la Comisaría. */
    static std::pair<float, float> medirCuadro (const float* re, const float* im, double sr);

    /** "Cadena de custodia": en qué paso de la cadena de la voz empezó el problema. */
    static juce::String informeCadena (const std::vector<MedicionCadena>& mediciones,
                                       const std::vector<Evidencia>& evidencias,
                                       const CodigoPenal& codigo);

    /** Calcula la sentencia sugerida de una evidencia según el código penal y la constitución. */
    static void dictarSugerencia (Evidencia& e, const CodigoPenal& codigo);

    /** Nivel por bloque de 256 muestras (para la huella). */
    static int8_t nivelBloque (const float* x, int n);
};

} // namespace culpable
