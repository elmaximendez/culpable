#pragma once

#include "Comisaria.h"

namespace culpable
{

/** Corta el audio en cuadros FFT alineados a la línea de tiempo del DAW
    (cada cuadro termina en un múltiplo de bus::kSalto) y los publica en la Comisaría. */
class Cuadrador
{
public:
    Cuadrador()
        : fft (bus::kOrdenFft),
          ventana ((size_t) bus::kTamFft),
          historia ((size_t) bus::kTamFft, 0.0f),
          historiaLado ((size_t) bus::kTamFft, 0.0f),
          trabajo ((size_t) bus::kTamFft * 2, 0.0f),
          trabajoLado ((size_t) bus::kTamFft * 2, 0.0f)
    {
        for (int i = 0; i < bus::kTamFft; ++i)
            ventana[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) bus::kTamFft);
    }

    void reiniciar()
    {
        std::fill (historia.begin(), historia.end(), 0.0f);
        std::fill (historiaLado.begin(), historiaLado.end(), 0.0f);
        escritura = 0;
        esperado = std::numeric_limits<int64_t>::min();
    }

    /** emitir (int64_t posFin, const float* reimIntercalado) */
    template <typename Fn>
    void procesar (const float* x, int n, int64_t pos, bool activo, Fn&& emitir)
    {
        procesar (x, nullptr, n, pos, activo, [&] (int64_t p, const float* medio, const float*) { emitir (p, medio); });
    }

    /** Medio y lateral. lado puede ser nullptr (pista mono).
        emitir (int64_t posFin, const float* reimMedio, const float* reimLado o nullptr) */
    template <typename Fn>
    void procesar (const float* x, const float* lado, int n, int64_t pos, bool activo, Fn&& emitir)
    {
        if (! activo)
        {
            esperado = std::numeric_limits<int64_t>::min();
            return;
        }
        if (pos != esperado)
        {
            std::fill (historia.begin(), historia.end(), 0.0f);
            std::fill (historiaLado.begin(), historiaLado.end(), 0.0f);
            escritura = 0;
        }

        constexpr int mascara = bus::kTamFft - 1;
        for (int i = 0; i < n; ++i)
        {
            historia[(size_t) escritura] = x[i];
            historiaLado[(size_t) escritura] = lado != nullptr ? lado[i] : 0.0f;
            escritura = (escritura + 1) & mascara;
            ++pos;
            if (pos % bus::kSalto == 0)
            {
                for (int k = 0; k < bus::kTamFft; ++k)
                    trabajo[(size_t) k] = historia[(size_t) ((escritura + k) & mascara)] * ventana[(size_t) k];
                std::fill (trabajo.begin() + bus::kTamFft, trabajo.end(), 0.0f);
                fft.performRealOnlyForwardTransform (trabajo.data(), true);

                bool hayLado = false;
                if (lado != nullptr)
                {
                    for (int k = 0; k < bus::kTamFft; ++k)
                    {
                        const float v = historiaLado[(size_t) ((escritura + k) & mascara)];
                        hayLado = hayLado || std::abs (v) > 0.0f;
                        trabajoLado[(size_t) k] = v * ventana[(size_t) k];
                    }
                    if (hayLado)
                    {
                        std::fill (trabajoLado.begin() + bus::kTamFft, trabajoLado.end(), 0.0f);
                        fft.performRealOnlyForwardTransform (trabajoLado.data(), true);
                    }
                }
                emitir (pos, trabajo.data(), hayLado ? trabajoLado.data() : nullptr);
            }
        }
        esperado = pos;
    }

    const std::vector<float>& laVentana() const { return ventana; }

private:
    juce::dsp::FFT fft;
    std::vector<float> ventana, historia, historiaLado, trabajo, trabajoLado;
    int escritura = 0;
    int64_t esperado = std::numeric_limits<int64_t>::min();
};

/** Mezcla a mono en un buffer preasignado. */
inline const float* aMono (const juce::AudioBuffer<float>& b, std::vector<float>& destino)
{
    const int n = b.getNumSamples();
    if ((int) destino.size() < n)
        destino.resize ((size_t) n); // sólo si el DAW manda bloques más grandes que los anunciados
    const int canales = b.getNumChannels();
    if (canales == 0)
    {
        std::fill (destino.begin(), destino.begin() + n, 0.0f);
        return destino.data();
    }
    juce::FloatVectorOperations::copy (destino.data(), b.getReadPointer (0), n);
    for (int c = 1; c < canales; ++c)
        juce::FloatVectorOperations::add (destino.data(), b.getReadPointer (c), n);
    if (canales > 1)
        juce::FloatVectorOperations::multiply (destino.data(), 1.0f / (float) canales, n);
    return destino.data();
}

/** Lateral (L−R)/2 en un buffer preasignado; nullptr si hay menos de dos canales. */
inline const float* aLado (const juce::AudioBuffer<float>& b, std::vector<float>& destino)
{
    const int n = b.getNumSamples();
    if (b.getNumChannels() < 2)
        return nullptr;
    if ((int) destino.size() < n)
        destino.resize ((size_t) n);
    const float* l = b.getReadPointer (0);
    const float* r = b.getReadPointer (1);
    for (int i = 0; i < n; ++i)
        destino[(size_t) i] = 0.5f * (l[i] - r[i]);
    return destino.data();
}

/** Bin FFT (con kTamFft) para una frecuencia. */
inline int binDe (double hz, double sr)
{
    return juce::jlimit (0, bus::kBins - 1, (int) std::lround (hz * bus::kTamFft / sr));
}

} // namespace culpable
