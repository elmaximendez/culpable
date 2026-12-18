#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace culpable
{

/** Texto UTF-8 (los fuentes se guardan en UTF-8; en MSVC se compila con /utf-8). */
inline juce::String T (const char* utf8) { return juce::String::fromUTF8 (utf8); }

/** Mayúsculas que también entienden las tildes (toUpperCase depende del idioma del sistema). */
inline juce::String mayus (const juce::String& s)
{
    return s.toUpperCase()
            .replace (T ("á"), T ("Á")).replace (T ("é"), T ("É")).replace (T ("í"), T ("Í"))
            .replace (T ("ó"), T ("Ó")).replace (T ("ú"), T ("Ú")).replace (T ("ñ"), T ("Ñ"));
}

inline float aDb (double potencia) noexcept
{
    return (float) (10.0 * std::log10 (std::max (potencia, 1.0e-20)));
}

inline float desdeDbAGanancia (float db) noexcept
{
    return std::pow (10.0f, db / 20.0f);
}

/** "01:12.4" */
inline juce::String formatoTiempo (double segundos)
{
    segundos = std::max (0.0, segundos);
    const int minutos = (int) (segundos / 60.0);
    const double resto = segundos - minutos * 60.0;
    return juce::String (minutos).paddedLeft ('0', 2) + ":"
         + juce::String (resto, 1).paddedLeft ('0', 4);
}

/** "01:34.200" */
inline juce::String formatoTiempoMs (double segundos)
{
    segundos = std::max (0.0, segundos);
    const int minutos = (int) (segundos / 60.0);
    const double resto = segundos - minutos * 60.0;
    return juce::String (minutos).paddedLeft ('0', 2) + ":"
         + juce::String (resto, 3).paddedLeft ('0', 6);
}

/** Números con coma decimal y signo menos tipográfico: "−2,5 dB". */
inline juce::String textoDb (float db, int decimales = 1, bool conSignoMas = false)
{
    juce::String t = juce::String (std::abs (db), decimales).replaceCharacter ('.', ',');
    if (db < -0.05f)
        t = T ("−") + t;
    else if (conSignoMas && db > 0.05f)
        t = "+" + t;
    return t + " dB";
}

inline juce::String textoHz (float hz)
{
    if (hz >= 1000.0f)
    {
        const float k = hz / 1000.0f;
        const bool entero = std::abs (k - std::round (k)) < 0.05f;
        return juce::String (k, entero ? 0 : 1).replaceCharacter ('.', ',') + " kHz";
    }
    return juce::String (juce::roundToInt (hz)) + " Hz";
}

struct PosicionHost
{
    bool valida = false;
    bool reproduciendo = false;
    int64_t muestra = 0;
};

inline PosicionHost leerPosicion (juce::AudioPlayHead* cabezal)
{
    PosicionHost p;
    if (cabezal == nullptr)
        return p;

    if (auto pos = cabezal->getPosition())
    {
        if (auto t = pos->getTimeInSamples())
        {
            p.valida = true;
            p.muestra = *t;
        }
        p.reproduciendo = pos->getIsPlaying() || pos->getIsRecording();
    }
    return p;
}

/** Biquad propio (RBJ) para poder cambiar coeficientes en el hilo de audio sin reservar memoria. */
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    void pico (double sr, double hz, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0);
        const double w = juce::MathConstants<double>::twoPi * juce::jlimit (10.0, sr * 0.45, hz) / sr;
        const double alfa = std::sin (w) / (2.0 * q);
        const double c = std::cos (w);
        const double a0 = 1.0 + alfa / A;
        b0 = (float) ((1.0 + alfa * A) / a0);
        b1 = (float) ((-2.0 * c) / a0);
        b2 = (float) ((1.0 - alfa * A) / a0);
        a1 = (float) ((-2.0 * c) / a0);
        a2 = (float) ((1.0 - alfa / A) / a0);
    }

    void estanteAgudo (double sr, double hz, double db, double pendiente = 1.0)
    {
        const double A = std::pow (10.0, db / 40.0);
        const double w = juce::MathConstants<double>::twoPi * juce::jlimit (10.0, sr * 0.45, hz) / sr;
        const double c = std::cos (w), s = std::sin (w);
        const double alfa = s / 2.0 * std::sqrt ((A + 1.0 / A) * (1.0 / pendiente - 1.0) + 2.0);
        const double raiz = 2.0 * std::sqrt (A) * alfa;
        const double a0 = (A + 1) - (A - 1) * c + raiz;
        b0 = (float) (A * ((A + 1) + (A - 1) * c + raiz) / a0);
        b1 = (float) (-2 * A * ((A - 1) + (A + 1) * c) / a0);
        b2 = (float) (A * ((A + 1) + (A - 1) * c - raiz) / a0);
        a1 = (float) (2 * ((A - 1) - (A + 1) * c) / a0);
        a2 = (float) (((A + 1) - (A - 1) * c - raiz) / a0);
    }

    void estanteGrave (double sr, double hz, double db, double pendiente = 1.0)
    {
        const double A = std::pow (10.0, db / 40.0);
        const double w = juce::MathConstants<double>::twoPi * juce::jlimit (10.0, sr * 0.45, hz) / sr;
        const double c = std::cos (w), s = std::sin (w);
        const double alfa = s / 2.0 * std::sqrt ((A + 1.0 / A) * (1.0 / pendiente - 1.0) + 2.0);
        const double raiz = 2.0 * std::sqrt (A) * alfa;
        const double a0 = (A + 1) + (A - 1) * c + raiz;
        b0 = (float) (A * ((A + 1) - (A - 1) * c + raiz) / a0);
        b1 = (float) (2 * A * ((A - 1) - (A + 1) * c) / a0);
        b2 = (float) (A * ((A + 1) - (A - 1) * c - raiz) / a0);
        a1 = (float) (-2 * ((A - 1) + (A + 1) * c) / a0);
        a2 = (float) (((A + 1) + (A - 1) * c - raiz) / a0);
    }

    void pasaAltos (double sr, double hz, double q = 0.7071)
    {
        const double w = juce::MathConstants<double>::twoPi * juce::jlimit (10.0, sr * 0.45, hz) / sr;
        const double c = std::cos (w), alfa = std::sin (w) / (2.0 * q);
        const double a0 = 1.0 + alfa;
        b0 = (float) ((1.0 + c) / 2.0 / a0);
        b1 = (float) (-(1.0 + c) / a0);
        b2 = b0;
        a1 = (float) (-2.0 * c / a0);
        a2 = (float) ((1.0 - alfa) / a0);
    }

    /** Pasa banda con ganancia 1 en el centro. */
    void pasaBanda (double sr, double hz, double q)
    {
        const double w = juce::MathConstants<double>::twoPi * juce::jlimit (10.0, sr * 0.45, hz) / sr;
        const double c = std::cos (w), alfa = std::sin (w) / (2.0 * q);
        const double a0 = 1.0 + alfa;
        b0 = (float) (alfa / a0);
        b1 = 0;
        b2 = (float) (-alfa / a0);
        a1 = (float) (-2.0 * c / a0);
        a2 = (float) ((1.0 - alfa) / a0);
    }

    void pasaBajos (double sr, double hz, double q = 0.7071)
    {
        const double w = juce::MathConstants<double>::twoPi * juce::jlimit (10.0, sr * 0.45, hz) / sr;
        const double c = std::cos (w), alfa = std::sin (w) / (2.0 * q);
        const double a0 = 1.0 + alfa;
        b0 = (float) ((1.0 - c) / 2.0 / a0);
        b1 = (float) ((1.0 - c) / a0);
        b2 = b0;
        a1 = (float) (-2.0 * c / a0);
        a2 = (float) ((1.0 - alfa) / a0);
    }

    /** Respuesta en dB a la frecuencia dada. */
    float respuestaDb (double sr, double hz) const
    {
        const double w = juce::MathConstants<double>::twoPi * hz / sr;
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
        const auto h = ((double) b0 + (double) b1 * z1 + (double) b2 * z2) / (1.0 + (double) a1 * z1 + (double) a2 * z2);
        return (float) (20.0 * std::log10 (std::max (1.0e-9, std::abs (h))));
    }

    void plano() { b0 = 1; b1 = b2 = a1 = a2 = 0; }
};

struct EstadoBiquad
{
    float z1 = 0, z2 = 0;

    inline float procesar (const Biquad& f, float x) noexcept
    {
        const float y = f.b0 * x + z1;
        z1 = f.b1 * x - f.a1 * y + z2;
        z2 = f.b2 * x - f.a2 * y;
        return y;
    }

    void reset() { z1 = z2 = 0; }
};

/** Pasa un objeto armado en el hilo de mensajes al hilo de audio sin locks ni liberar memoria en audio. */
template <typename T>
class Buzon
{
public:
    ~Buzon()
    {
        delete pendiente.exchange (nullptr);
        delete basura.exchange (nullptr);
        delete actual;
    }

    /** Hilo de mensajes. */
    void enviar (std::unique_ptr<T> nuevo)
    {
        vaciarBasura();
        delete pendiente.exchange (nuevo.release());
    }

    /** Hilo de mensajes, periódicamente. */
    void vaciarBasura()
    {
        delete basura.exchange (nullptr);
    }

    /** Hilo de audio: devuelve el plan vigente. */
    T* tomar() noexcept
    {
        if (pendiente.load (std::memory_order_acquire) != nullptr && basura.load (std::memory_order_acquire) == nullptr)
        {
            if (auto* nuevo = pendiente.exchange (nullptr))
            {
                basura.store (actual, std::memory_order_release);
                actual = nuevo;
            }
        }
        return actual;
    }

private:
    std::atomic<T*> pendiente { nullptr };
    std::atomic<T*> basura { nullptr };
    T* actual = nullptr;
};

} // namespace culpable
