#pragma once

#include "../core/Comun.h"

namespace culpable
{

enum class TipoEvidencia : int
{
    suave = 0,   // s, z, ce, ci  -> de-esser
    dura = 1,    // t, ch, k      -> de-esser con cuidado del ataque
    aspereza = 2,   // vocal larga que raspa entre 2 y 5 kHz -> EQ dinámico
    respiracion = 3 // respiración antes de una frase, inflada por la compresión -> ganancia
};

/** Las suaves y las duras son eses; las asperezas y las respiraciones, no. */
inline bool esEse (TipoEvidencia t) { return t == TipoEvidencia::suave || t == TipoEvidencia::dura; }

inline juce::String nombreTipo (TipoEvidencia t)
{
    switch (t)
    {
        case TipoEvidencia::suave: return T ("ese suave");
        case TipoEvidencia::dura: return T ("ese dura");
        case TipoEvidencia::aspereza: return T ("aspereza");
        case TipoEvidencia::respiracion: return T ("respiración");
    }
    return {};
}

struct Evidencia
{
    int numero = 0;                 // "Evidencia #034"
    TipoEvidencia tipo = TipoEvidencia::suave;
    int64_t inicio = 0, fin = 0;    // muestras de línea de tiempo
    float nivelRelDb = 0;           // nivel de la banda del delito relativo al cuerpo de la voz
    float peligroDb = 0;            // cuánto se pasa de lo que tolera el código penal
    float frecuenciaHz = 0;         // centro de la ese o del raspado
    float sugeridaDb = 0;           // sentencia sugerida (<= 0)
    float gananciaDb = 0;           // valor del fader (<= 0)
    juce::String palabra;           // palabra de la letra, si se pudo alinear
    juce::String letraConsonante;   // "s", "ch", "t", ...

    // Recorte cortito guardado en el proyecto para escucharla sola o en contexto.
    int64_t clipInicio = 0;
    std::vector<int16_t> clip;
};

struct PerfilVoz
{
    juce::String artista;
    float essHz = 6500.0f;     // dónde están sus eses
    float cuerpoDb = -30.0f;   // nivel típico del cuerpo de la voz
    float asperezaHz = 3200.0f;
    std::array<float, 10> huella {}; // energía por octava (31 Hz .. 16 kHz), relativa
    int tomasAnalizadas = 0;

    juce::ValueTree aArbol() const;
    static PerfilVoz desdeArbol (const juce::ValueTree&);

    static juce::File carpeta();
    bool guardar() const;
    static std::optional<PerfilVoz> cargar (const juce::String& artista);
};

} // namespace culpable
