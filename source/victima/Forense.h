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
};

class Forense
{
public:
    static ResultadoForense analizar (const std::vector<Segmento>& tramos, double sr,
                                      const CodigoPenal& codigo, const std::optional<PerfilVoz>& previo,
                                      const juce::String& letra);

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
