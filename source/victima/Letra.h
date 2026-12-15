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
