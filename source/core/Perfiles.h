#pragma once

#include "Comun.h"

namespace culpable
{

/*  Código penal: cuánto se tolera según el género.
    Los niveles son relativos al "cuerpo" de la voz (energía 200 Hz–3 kHz, mediana
    de los cuadros donde canta). Valores iniciales para calibrar con tomas reales. */
struct CodigoPenal
{
    const char* nombre;
    float tolSuaveDb;    // eses suaves (s, z, ce, ci)
    float tolDuraDb;     // duras (t, ch, k)
    float tolAsperezaDb; // vocales que raspan en 2–5 kHz
    float pendienteDbOct;// brillo esperado de la mezcla (para detectar síntomas solo)
    float tolRespiracionDb; // respiraciones: nivel tolerado respecto del cuerpo de la voz
};

inline const std::array<CodigoPenal, 6>& codigosPenales()
{
    static const std::array<CodigoPenal, 6> c { {
        { "Pop",             0.0f, 3.0f, -4.0f, -4.0f, -14.0f },
        { "Trap",            3.0f, 5.0f, -2.0f, -3.5f, -11.0f },
        { "R&B",            -3.0f, 1.0f, -6.0f, -4.5f, -13.0f },
        { "Rock",            1.0f, 4.0f, -3.0f, -4.0f, -12.0f },
        { "Reggaeton",       2.0f, 4.0f, -3.0f, -3.5f, -12.0f },
        { "Acustico / folk",-2.0f, 2.0f, -5.0f, -5.0f, -16.0f },
    } };
    return c;
}

inline juce::String nombreGenero (int i)
{
    static const char* nombres[] = { "Pop", "Trap", "R&B", "Rock", "Reggaetón", "Acústico / folk" };
    return T (nombres[juce::jlimit (0, 5, i)]);
}

/*  Constitución: reglas fijas de inteligibilidad, por encima de cualquier género.
    Ninguna sentencia puede borrar una consonante al punto de que la palabra no se entienda. */
struct Constitucion
{
    static constexpr float maxCorteSuave = 12.0f;   // dB
    static constexpr float maxCorteDura = 6.0f;     // t, ch, k necesitan su ataque
    static constexpr float maxCorteAspereza = 6.0f;
    static constexpr float maxCorteRespiracion = 18.0f; // borrarla del todo suena a puerta de ruido
    static constexpr float pisoInteligibleDb = -12.0f; // la ese nunca queda más de 12 dB debajo del cuerpo de la voz

    /** Recorta una sentencia propuesta (negativa) para que respete la constitución. */
    static float limitar (float corteDb, float nivelRelativoDb, int tipo /*0 suave 1 dura 2 aspereza 3 respiración*/)
    {
        const float maximo = tipo == 0 ? maxCorteSuave : tipo == 1 ? maxCorteDura : tipo == 2 ? maxCorteAspereza : maxCorteRespiracion;
        float c = juce::jlimit (-maximo, 0.0f, corteDb);
        if (tipo == 0 || tipo == 1)
            c = std::max (c, std::min (0.0f, pisoInteligibleDb - nivelRelativoDb));
        return c;
    }
};

} // namespace culpable
