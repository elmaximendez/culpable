#pragma once

#include "Fonetica.h"

namespace culpable
{

/** Lo que el alineador necesita saber de cada cuadro de la toma. */
struct RasgosCuadro
{
    int64_t centro = 0;      // muestra de línea de tiempo
    float totalDb = -120;    // 80 Hz – 16 kHz
    float cuerpoDb = -120;   // 200 Hz – 3 kHz
    float sibDb = -120;      // banda de las eses
    float sonoridad = 0;     // 0..1: qué tan periódico (autocorrelación normalizada)
    float flujoDb = 0;       // cuánto subió el nivel respecto de dos cuadros antes (golpes)
};

struct FonoAlineado
{
    int fono = -1;            // índice en Fonetica::fonos
    int64_t inicio = 0, fin = 0;
};

struct Alineacion
{
    bool ok = false;
    std::vector<FonoAlineado> fonos;                    // los que sonaron, en orden
    std::vector<std::pair<int64_t, int64_t>> palabras;  // por palabra; (-1, -1) si no se cantó
    int lineasSaltadas = 0;
    juce::String error;
};

/*  Alineación forzada sin modelo de reconocimiento de voz: cada cuadro se puntúa
    contra cada clase de fono (silencio, vocal, sonora débil, sibilante, cierre de
    oclusiva, fricativa) con reglas acústicas simples, y Viterbi recorre la letra
    fono por fono con duraciones mínimas. Se pueden saltar consonantes que no
    sonaron (con un costo) y líneas enteras que no se cantaron. */
class Alineador
{
public:
    static Alineacion alinear (const Fonetica& letra, const std::vector<RasgosCuadro>& cuadros, double sr, int salto,
                               float techoDb, float umbralVozDb);
};

} // namespace culpable
