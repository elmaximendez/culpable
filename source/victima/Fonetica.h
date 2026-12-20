#pragma once

#include "Letra.h"

namespace culpable
{

/*  La letra pasada a fonemas, por clases acústicas: lo que hace falta para
    alinearla con la toma sin un modelo de reconocimiento de voz.

    Español: reglas casi exactas (h muda, qu, gu, c y g suaves, ll/y rioplatense
    como sibilante posible). Inglés: reglas aproximadas (e final muda, kn, wr, gh,
    "tion" y "sion" con sh, "ture" con ch). El idioma se decide por línea, así que
    una letra que mezcla los dos también funciona. */

enum class ClaseFono : uint8_t
{
    vocal,     // a, e, i, o, u y diptongos (sonora, con energía)
    nasal,     // m, n, ñ, ng
    liquida,   // l, r, rr, w, y consonante en inglés, b/d/g suaves entre vocales
    sibilante, // s, z, ce, ci, sh, ll/y rioplatense
    africada,  // ch, j inglesa, g suave inglesa: cierre + sibilante
    fricativa, // f, j española, g+e/i española, th, v inglesa, h inglesa
    oclusiva,  // p, t, k, b, d, g, c dura, q: cierre + golpe
    cantidad
};

struct Fono
{
    ClaseFono clase = ClaseFono::vocal;
    int palabra = 0;     // índice en Fonetica::palabras
    juce::String texto;  // letras de la letra que lo escriben ("s", "ch", "ce", "tion"...)

    /** Puede sonar como ese (lo que encuentra la Víctima). */
    bool puedeSerEse() const;
    /** "Ese dura": t, k, ch, q, c dura (ataque fuerte). */
    bool esDura() const;
};

struct Fonetica
{
    juce::StringArray palabras;   // las mismas que Letra::analizar, en el mismo orden
    std::vector<int> lineaDePalabra;
    std::vector<bool> palabraEnIngles;
    std::vector<Fono> fonos;      // en orden; las palabras sin fonos (sólo "h") no aparecen
    int lineas = 0;

    static Fonetica transcribir (const juce::String& texto);

    /** "s i m p r e" con las clases, para las pruebas: V N L S A F O. */
    juce::String resumen (int palabra) const;
};

} // namespace culpable
