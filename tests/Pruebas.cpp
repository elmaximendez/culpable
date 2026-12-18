// Pruebas de la lógica de Culpable (sin DAW): letra, forense, proyección y comisaría.
#include "core/Cuadrador.h"
#include "detective/Investigacion.h"

#include <functional>
#include "victima/Forense.h"

#include <iostream>

using namespace culpable;

static int fallas = 0;
#define CHEQUEAR(cond, msg) do { if (! (cond)) { ++fallas; std::cout << "  FALLA: " << msg << "\n"; } else std::cout << "  ok: " << msg << "\n"; } while (0)

static void pruebaLetra()
{
    std::cout << "Letra\n";
    auto l = Letra::analizar (T ("Siempre te extraño,\nchica, ¿qué hacés?"));
    CHEQUEAR (l.palabras.size() == 6, "seis palabras");
    juce::StringArray c;
    for (auto& x : l.consonantes) c.add (x.texto + (x.dura ? "!" : ""));
    std::cout << "  consonantes: " << c.joinIntoString (" ") << "\n";
    CHEQUEAR (c.joinIntoString (" ") == "s t! x t! ch! c! q! c s", "consonantes esperadas");

    // eventos: suave, suave, dura(ch), suave(c de hacés), suave(s final)
    const auto a = alinearConLetra ({ false, false, true, false, false }, l);
    CHEQUEAR (a[0] == 0, "primer evento = s de siempre");
    CHEQUEAR (a[2] >= 0 && l.consonantes[(size_t) a[2]].palabra == 3, "evento duro cae en \"chica\"");
    CHEQUEAR (a[4] == 8, "último = s de hacés");
}

/** Voz sintética: vocales (armónicos de 180 Hz) y eses (ruido agudo). */
static Segmento vozSintetica (double sr, int& esesEsperadas, float nivelEse)
{
    Segmento s;
    s.inicio = 48000 * 3; // empieza a los 3 s del tema
    juce::Random r (7);
    juce::IIRFilter hp1, hp2;
    hp1.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 5000.0));
    hp2.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 5000.0));
    esesEsperadas = 0;
    double fase = 0;
    for (int frase = 0; frase < 8; ++frase)
    {
        const int vocal = (int) (0.35 * sr), ese = (int) (0.11 * sr), pausa = (int) (0.12 * sr);
        for (int i = 0; i < vocal; ++i)
        {
            fase += 180.0 / sr;
            float x = 0;
            for (int h = 1; h <= 20; ++h)
                x += (float) std::sin (juce::MathConstants<double>::twoPi * fase * h) / (float) h;
            s.muestras.push_back (0.2f * x);
        }
        for (int i = 0; i < ese; ++i)
        {
            const float env = std::sin (juce::MathConstants<float>::pi * (float) i / (float) ese);
            s.muestras.push_back (nivelEse * env * hp2.processSingleSampleRaw (hp1.processSingleSampleRaw (r.nextFloat() * 2.0f - 1.0f)));
        }
        ++esesEsperadas;
        for (int i = 0; i < pausa; ++i)
            s.muestras.push_back (0.0005f * (r.nextFloat() - 0.5f));
    }
    return s;
}

static void pruebaForense()
{
    std::cout << "Forense\n";
    const double sr = 48000;
    int esperadas = 0;
    auto s = vozSintetica (sr, esperadas, 0.9f);
    auto res = Forense::analizar ({ s }, sr, codigosPenales()[0], std::nullopt,
                                  T ("si se sabe sos ese sur sal sed"));
    int eses = 0, asp = 0;
    for (auto& e : res.evidencias)
    {
        if (e.tipo == TipoEvidencia::aspereza) ++asp; else ++eses;
        std::cout << "  #" << e.numero << " " << nombreTipo (e.tipo) << " t=" << formatoTiempo ((double) e.inicio / sr)
                  << " rel=" << e.nivelRelDb << " peligro=" << e.peligroDb << " sug=" << e.sugeridaDb
                  << " hz=" << e.frecuenciaHz << " palabra=" << e.palabra << "\n";
    }
    CHEQUEAR (eses == esperadas, "detecta las " + juce::String (esperadas) + " eses (encontró " + juce::String (eses) + ")");
    CHEQUEAR (res.perfil.essHz > 5000 && res.perfil.essHz < 14000, "aprende la frecuencia de las eses: " + juce::String (res.perfil.essHz));
    CHEQUEAR (! res.frases.empty(), "marca frases");
    CHEQUEAR (res.eventosAlineados > 0, "alinea con la letra");
    bool todasConClip = std::all_of (res.evidencias.begin(), res.evidencias.end(), [] (auto& e) { return ! e.clip.empty(); });
    CHEQUEAR (todasConClip, "cada evidencia tiene su recorte");
    bool constitucion = true;
    for (auto& e : res.evidencias)
        if (e.tipo != TipoEvidencia::aspereza && e.nivelRelDb + e.sugeridaDb < Constitucion::pisoInteligibleDb - 0.01f)
            constitucion = false;
    CHEQUEAR (constitucion, "ninguna sentencia viola la constitución");

    // Voz sin eses fuertes: no debería sugerir cortes grandes
    auto suave = vozSintetica (sr, esperadas, 0.05f);
    auto res2 = Forense::analizar ({ suave }, sr, codigosPenales()[0], std::nullopt, {});
    float peor = 0;
    for (auto& e : res2.evidencias) peor = std::min (peor, e.sugeridaDb);
    CHEQUEAR (peor > -3.0f, "eses suaves: sentencia leve (" + juce::String (peor) + " dB)");
}

static void pruebaComisariaYProyeccion()
{
    std::cout << "Comisaria + Detective\n";
    auto c = bus::Comisaria::obtener();
    CHEQUEAR (c->ok(), "mapea la memoria compartida");
    if (! c->ok()) return;

    const double sr = 48000;
    const int lugarDet = c->reclamar (-1), lugarA = c->reclamar (-1), lugarB = c->reclamar (-1), lugarC = c->reclamar (-1);
    c->escribirMeta (lugarDet, bus::rolDetective, 0, 0, "Master", sr);
    c->escribirMeta (lugarA, bus::rolTestigo, bus::posPista, 0, "Guitarra 2", sr);
    c->escribirMeta (lugarB, bus::rolTestigo, bus::posPista, 0, "Pad", sr);
    c->escribirMeta (lugarC, bus::rolTestigo, bus::posPista, 0, "Bajo", sr);
    for (int l : { lugarDet, lugarA, lugarB, lugarC }) c->latido (l);

    Cuadrador cd, ca, cb, cc;
    juce::Random r (3);
    juce::IIRFilter fA, fB, fC;
    fA.setCoefficients (juce::IIRCoefficients::makeBandPass (sr, 320, 1.0));
    fB.setCoefficients (juce::IIRCoefficients::makeBandPass (sr, 350, 0.7));
    fC.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 200));
    const float gA = 0.9f, gB = 0.5f, gC = 0.7f; // "faders" entre el testigo y el master

    const int bloque = 512;
    std::vector<float> a ((size_t) bloque), b ((size_t) bloque), cc_ ((size_t) bloque), m ((size_t) bloque);
    int64_t pos = 1000 * bloque;
    Cuadrador ce;
    int lugarE = -1; // "Synth lead": misma señal que el Pad, dentro del bus de teclados
    auto sonar = [&] (int bloques, std::function<void (int)> cada)
    {
        for (int n = 0; n < bloques; ++n, pos += bloque)
        {
            for (int i = 0; i < bloque; ++i)
            {
                a[(size_t) i] = fA.processSingleSampleRaw (r.nextFloat() - 0.5f);
                b[(size_t) i] = fB.processSingleSampleRaw (r.nextFloat() - 0.5f) * 0.6f;
                cc_[(size_t) i] = fC.processSingleSampleRaw (r.nextFloat() - 0.5f) * 1.5f;
                m[(size_t) i] = gA * a[(size_t) i] + gB * b[(size_t) i] + gC * cc_[(size_t) i];
            }
            ca.procesar (a.data(), bloque, pos, true, [&] (int64_t p, const float* x) { c->escribirCuadro (lugarA, p, x); });
            cb.procesar (b.data(), bloque, pos, true, [&] (int64_t p, const float* x) { c->escribirCuadro (lugarB, p, x); });
            cc.procesar (cc_.data(), bloque, pos, true, [&] (int64_t p, const float* x) { c->escribirCuadro (lugarC, p, x); });
            if (lugarE >= 0)
                ce.procesar (b.data(), bloque, pos, true, [&] (int64_t p, const float* x) { c->escribirCuadro (lugarE, p, x); });
            cd.procesar (m.data(), bloque, pos, true, [&] (int64_t p, const float* x) { c->escribirCuadro (lugarDet, p, x); });
            if (cada) cada (n);
        }
    };
    sonar (400, nullptr);

    auto v = Investigacion::investigar (*c, lugarDet, Sintoma::barro, codigosPenales()[0]);
    CHEQUEAR (v.ok, "el detective arma el veredicto " + v.error);
    float suma = 0;
    for (auto& s : v.sospechosos)
    {
        suma += s.porcentaje;
        std::cout << "  " << s.meta.nombre << ": " << s.porcentaje << "% fader=" << s.ganancia << " huella=" << s.coincidencia
                  << " " << nombrePapel (s.papel) << " | " << s.sentencia << "\n";
    }
    std::cout << "  " << v.informe << "\n";
    CHEQUEAR (std::abs (suma - 100.0f) < 2.0f, "los porcentajes suman 100 (" + juce::String (suma) + ")");
    bool fadersBien = true;
    for (auto& s : v.sospechosos)
    {
        const float esperado = s.meta.nombre == "Guitarra 2" ? gA : s.meta.nombre == "Pad" ? gB : gC;
        if (std::abs (s.ganancia - esperado) > 0.05f) fadersBien = false;
    }
    CHEQUEAR (fadersBien, "estima los faders de cada pista");
    CHEQUEAR (! v.sospechosos.empty() && v.sospechosos.front().meta.nombre == "Guitarra 2", "la Guitarra 2 es la culpable del barro");

    auto r2 = Investigacion::investigar (*c, lugarDet, Sintoma::automatico, codigosPenales()[0]);
    CHEQUEAR (r2.ok, "síntoma automático: " + r2.info.nombre);

    std::cout << "Escucha larga\n";
    {
        Interrogatorio inter;
        inter.empezar (*c, lugarDet);
        sonar (1500, [&] (int n) { if (n % 40 == 0) { for (int l : { lugarDet, lugarA, lugarB, lugarC }) c->latido (l); inter.recoger (*c); } });
        inter.recoger (*c);
        const auto& x = inter.expediente();
        auto vl = Investigacion::juzgar (x, Sintoma::barro, codigosPenales()[0]);
        CHEQUEAR (x.segundos() > 15.0 && x.cuadrosPerdidos == 0,
                  "escucha " + juce::String (x.segundos(), 1) + " s sin perder cuadros");
        CHEQUEAR (vl.ok && ! vl.sospechosos.empty() && vl.sospechosos.front().meta.nombre == "Guitarra 2",
                  "con la escucha larga también culpa a la Guitarra 2 " + vl.error);
        float sumaL = 0;
        for (auto& s : vl.sospechosos) sumaL += s.porcentaje;
        CHEQUEAR (std::abs (sumaL - 100.0f) < 2.0f, "escucha larga: los porcentajes suman 100 (" + juce::String (sumaL) + ")");
    }

    std::cout << "Bus de grupo\n";
    {
        lugarE = c->reclamar (-1);
        c->escribirMeta (lugarB, bus::rolTestigo, bus::posBus, 0, "Bus teclados", sr, bus::tipoTeclados);
        c->escribirMeta (lugarE, bus::rolTestigo, bus::posPista, 0, "Synth lead", sr, bus::tipoTeclados);
        Interrogatorio inter;
        inter.empezar (*c, lugarDet);
        sonar (600, [&] (int n) { if (n % 40 == 0) { for (int l : { lugarDet, lugarA, lugarB, lugarC, lugarE }) c->latido (l); inter.recoger (*c); } });
        inter.recoger (*c);
        auto vb = Investigacion::juzgar (inter.expediente(), Sintoma::barro, codigosPenales()[0]);
        bool synthAparte = false;
        float sumaB = 0;
        for (auto& s : vb.sospechosos)
        {
            sumaB += s.porcentaje;
            synthAparte = synthAparte || s.meta.nombre == "Synth lead";
        }
        CHEQUEAR (vb.ok && ! synthAparte && vb.dentroDeBus.contains ("Synth lead"), "la pista que entra por el bus no se cuenta aparte");
        CHEQUEAR (std::abs (sumaB - 100.0f) < 2.0f, "con bus: los porcentajes suman 100 (" + juce::String (sumaB) + ")");
        CHEQUEAR (bus::adivinarTipoCanal ("Drum Bus") == bus::tipoBateria && bus::adivinarTipoCanal ("Bajo DI") == bus::tipoBajo,
                  "adivina el tipo por el nombre");
        c->liberar (lugarE);
    }

    for (int l : { lugarDet, lugarA, lugarB, lugarC }) c->liberar (l);
}

int main()
{
    pruebaLetra();
    pruebaForense();
    pruebaComisariaYProyeccion();
    std::cout << (fallas == 0 ? "\nTODO OK\n" : "\nHAY FALLAS: " + std::to_string (fallas) + "\n");
    return fallas == 0 ? 0 : 1;
}
