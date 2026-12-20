#pragma once

#include "../core/Comun.h"

namespace culpable
{

/*  Letra pegada por el usuario y su alineación con las eses detectadas.

    v1: alineación por secuencia. Se extraen de la letra las consonantes que pueden
    sonar como ese (suaves: s, z, ce, ci, x, sh; duras: t, ch, k, q, c+a/o/u) y se
    alinean en orden con los eventos detectados en el audio usando programación
    dinámica (se permite saltar consonantes que no sonaron y eventos sin letra).
    Es una aproximación: la alineación forzada fonema a fonema queda para después. */

namespace letras
{
inline juce::juce_wchar sinTilde (juce::juce_wchar c)
{
    // minúscula sin depender del locale del sistema
    if (c >= 'A' && c <= 'Z') c += 32;
    else if (c >= 0xc0 && c <= 0xde && c != 0xd7) c += 32;
    switch (c)
    {
        case 0xe1: case 0xe0: case 0xe4: case 0xe2: return 'a';
        case 0xe9: case 0xe8: case 0xeb: case 0xea: return 'e';
        case 0xed: case 0xec: case 0xef: case 0xee: return 'i';
        case 0xf3: case 0xf2: case 0xf6: case 0xf4: return 'o';
        case 0xfa: case 0xf9: case 0xfc: case 0xfb: return 'u';
        case 0xe7: return 's'; // ç
        default: return c;
    }
}

inline bool esLetra (juce::juce_wchar c)
{
    // iswalpha depende del locale: con "C" no reconoce á, ñ, ü...
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '\''
        || (c >= 0xc0 && c <= 0x24f && c != 0xd7 && c != 0xf7);
}
} // namespace letras

struct ConsonanteLetra
{
    int palabra = 0;       // índice en Letra::palabras
    juce::String texto;    // "s", "ch", ...
    bool dura = false;
};

struct Letra
{
    juce::StringArray palabras;
    std::vector<ConsonanteLetra> consonantes;

    static Letra analizar (const juce::String& texto);
};

/** Para cada evento (en orden temporal, true = duro) devuelve el índice de la consonante
    de la letra que le corresponde, o -1. */
std::vector<int> alinearConLetra (const std::vector<bool>& eventosDuros, const Letra& letra);

} // namespace culpable
