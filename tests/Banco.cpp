// Banco de pruebas: una sesión simulada con Víctima, Testigos y Detective, como si
// estuvieran en un DAW (mismo reloj de línea de tiempo), más capturas de las ventanas.
#include "core/Cuadrador.h"
#include "detective/DetectiveEditor.h"
#include "detective/DetectiveProcessor.h"
#include "testigo/TestigoEditor.h"
#include "testigo/TestigoProcessor.h"
#include "victima/VictimaEditor.h"
#include "victima/VictimaProcessor.h"

#include <iostream>
#include <map>
#include <functional>

using namespace culpable;

static int fallas = 0;
#define CHEQUEAR(cond, msg) do { if (! (cond)) { ++fallas; std::cout << "  FALLA: " << msg << "\n"; } else std::cout << "  ok: " << msg << "\n"; } while (0)

struct Cabezal : juce::AudioPlayHead
{
    int64_t muestra = 0;
    bool sonando = false;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setTimeInSamples (muestra);
        p.setTimeInSeconds ((double) muestra / 48000.0);
        p.setIsPlaying (sonando);
        return p;
    }
};

constexpr double kSr = 48000.0;
constexpr int kBloque = 512;

struct Senales
{
    std::vector<float> voz, hats, pad;
    std::vector<std::pair<int64_t, int64_t>> eses;
};

static Senales generar (double segundos)
{
    Senales s;
    const int n = (int) (segundos * kSr);
    s.voz.assign ((size_t) n, 0.0f);
    s.hats.assign ((size_t) n, 0.0f);
    s.pad.assign ((size_t) n, 0.0f);
    juce::Random r (11);

    juce::IIRFilter hp1, hp2, hh1, hh2, bp;
    hp1.setCoefficients (juce::IIRCoefficients::makeHighPass (kSr, 5000.0));
    hp2.setCoefficients (juce::IIRCoefficients::makeHighPass (kSr, 5000.0));
    hh1.setCoefficients (juce::IIRCoefficients::makeHighPass (kSr, 7000.0));
    hh2.setCoefficients (juce::IIRCoefficients::makeHighPass (kSr, 7000.0));
    bp.setCoefficients (juce::IIRCoefficients::makeBandPass (kSr, 900.0, 0.5));

    // Voz: arranca a 0,5 s; vocal 0,35 s + ese 0,11 s + pausa 0,12 s
    int i = (int) (0.5 * kSr);
    double fase = 0;
    while (i < n - (int) (0.6 * kSr))
    {
        for (int k = 0; k < (int) (0.35 * kSr); ++k, ++i)
        {
            fase += 180.0 / kSr;
            float x = 0;
            for (int h = 1; h <= 20; ++h)
                x += (float) std::sin (juce::MathConstants<double>::twoPi * fase * h) / (float) h;
            s.voz[(size_t) i] = 0.2f * x;
        }
        const int ese = (int) (0.11 * kSr);
        s.eses.emplace_back (i, i + ese);
        for (int k = 0; k < ese; ++k, ++i)
        {
            const float env = std::sin (juce::MathConstants<float>::pi * (float) k / (float) ese);
            s.voz[(size_t) i] = 0.8f * env * hp2.processSingleSampleRaw (hp1.processSingleSampleRaw (r.nextFloat() * 2.0f - 1.0f));
        }
        i += (int) (0.12 * kSr);
    }

    // Hi-hat: un golpe cada 0,145 s (cae seguido sobre las eses)
    for (int g = 0; g < n; g += (int) (0.145 * kSr))
        for (int k = 0; k < (int) (0.04 * kSr) && g + k < n; ++k)
            s.hats[(size_t) (g + k)] = 1.2f * std::exp (-(float) k / (0.01f * (float) kSr)) * hh2.processSingleSampleRaw (hh1.processSingleSampleRaw (r.nextFloat() * 2.0f - 1.0f));

    for (int k = 0; k < n; ++k)
        s.pad[(size_t) k] = 0.15f * bp.processSingleSampleRaw (r.nextFloat() - 0.5f);
    return s;
}

struct Sesion
{
    Cabezal cabezal;
    TestigoProcessor entradaVoz, hats, pad;
    VictimaProcessor victima;
    DetectiveProcessor detective;
    Biquad brillo;              // un "EQ" en la cadena de la voz que sube las eses
    std::array<EstadoBiquad, 2> estBrillo {};
    juce::AudioBuffer<float> bv { 2, kBloque }, bh { 2, kBloque }, bp { 2, kBloque }, bm { 2, kBloque };
    juce::MidiBuffer midi;

    Sesion()
    {
        for (juce::AudioProcessor* p : std::initializer_list<juce::AudioProcessor*> { &entradaVoz, &hats, &pad, &victima, &detective })
        {
            p->setPlayHead (&cabezal);
            p->setPlayConfigDetails (2, 2, kSr, kBloque);
            p->prepareToPlay (kSr, kBloque);
        }
        entradaVoz.setPosicion (bus::posCadenaVoz, 1);
        entradaVoz.setNombreManual ("Voz (entrada)");
        hats.setNombreManual ("Hi-hat");
        pad.setNombreManual ("Pad");
        victima.nombrePista = "Voz principal";
        brillo.estanteAgudo (kSr, 4500.0, 5.0);
    }

    /** Reproduce [desde, hasta) segundos. Devuelve la salida de la Víctima y la de los hats. */
    void tocar (const Senales& s, double desde, double hasta, std::vector<float>* salidaVoz = nullptr,
                std::vector<float>* salidaHats = nullptr, double marcarEn = -1.0)
    {
        cabezal.sonando = true;
        for (int64_t p = (int64_t) (desde * kSr); p + kBloque <= (int64_t) (hasta * kSr); p += kBloque)
        {
            cabezal.muestra = p;
            for (int c = 0; c < 2; ++c)
            {
                bv.copyFrom (c, 0, s.voz.data() + p, kBloque);
                bh.copyFrom (c, 0, s.hats.data() + p, kBloque);
                bp.copyFrom (c, 0, s.pad.data() + p, kBloque);
            }
            entradaVoz.processBlock (bv, midi);
            for (int c = 0; c < 2; ++c)
            {
                auto* d = bv.getWritePointer (c);
                for (int i = 0; i < kBloque; ++i)
                    d[i] = estBrillo[(size_t) c].procesar (brillo, d[i]);
            }
            victima.processBlock (bv, midi);
            hats.processBlock (bh, midi);
            pad.processBlock (bp, midi);

            if (salidaVoz != nullptr)
                salidaVoz->insert (salidaVoz->end(), bv.getReadPointer (0), bv.getReadPointer (0) + kBloque);
            if (salidaHats != nullptr)
                salidaHats->insert (salidaHats->end(), bh.getReadPointer (0), bh.getReadPointer (0) + kBloque);

            for (int c = 0; c < 2; ++c)
            {
                bm.copyFrom (c, 0, bv, c, 0, kBloque);
                bm.addFrom (c, 0, bh, c, 0, kBloque, 0.8f); // fader del hi-hat
                bm.addFrom (c, 0, bp, c, 0, kBloque);
            }
            detective.processBlock (bm, midi);

            if (marcarEn > 0 && (double) p / kSr >= marcarEn)
            {
                detective.marcar();
                marcarEn = -1;
            }
            if ((p / kBloque) % 64 == 0)
                bombear (5);
        }
        cabezal.sonando = false;
    }

    void parar (int ms)
    {
        cabezal.sonando = false;
        for (int k = 0; k < ms / 10; ++k)
        {
            for (juce::AudioProcessor* p : std::initializer_list<juce::AudioProcessor*> { &entradaVoz, &victima, &hats, &pad, &detective })
            {
                juce::AudioBuffer<float> b (2, kBloque);
                b.clear();
                p->processBlock (b, midi);
            }
            bombear (10);
        }
    }

    static void bombear (int ms)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (ms);
    }
};

static double energiaEn (const std::vector<float>& x, int64_t desde, const std::vector<std::pair<int64_t, int64_t>>& tramos, double hasta)
{
    double e = 0;
    for (auto [a, b] : tramos)
        for (auto p = a; p < b; ++p)
            if (p >= desde && (double) p / kSr < hasta && p - desde < (int64_t) x.size())
                e += (double) x[(size_t) (p - desde)] * x[(size_t) (p - desde)];
    return e;
}

static void capturar (juce::Component& c, const juce::File& destino)
{
    // CULPABLE_ESCALA=3 saca las capturas a 3× (las de la web).
    const float escala = juce::jlimit (1.0f, 4.0f, juce::SystemStats::getEnvironmentVariable ("CULPABLE_ESCALA", "1").getFloatValue());
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, escala);
    juce::PNGImageFormat png;
    destino.deleteFile();
    juce::FileOutputStream out (destino);
    png.writeImageToStream (img, out);
    std::cout << "  captura: " << destino.getFullPathName() << "\n";
}

// ---------------------------------------------------------------------------
// Sesión 2: un tema con verso y estribillo para los síntomas y delitos nuevos,
// la Patrulla, la Reconstrucción de los hechos y el Tablero de corcho.

struct Tema
{
    static constexpr double kLargo = 12.5;
    static constexpr double kEstribillo = 6.0;
    std::vector<float> voz, synth, reverb, coros, anchoL, anchoR, bombo, guitarras;
};

static Tema generarTema()
{
    Tema t;
    const auto base = generar (Tema::kLargo);
    const int n = (int) base.voz.size();
    t.voz = base.voz;
    for (auto* v : { &t.synth, &t.reverb, &t.coros, &t.anchoL, &t.anchoR, &t.bombo, &t.guitarras })
        v->assign ((size_t) n, 0.0f);
    juce::Random r (21);

    // Synth: la misma melodía que la voz (181 Hz), en el mismo registro.
    double fase = 0;
    for (int i = 0; i < n; ++i)
    {
        fase += 181.0 / kSr;
        float x = 0;
        for (int h = 1; h <= 12; ++h)
            x += (float) std::sin (juce::MathConstants<double>::twoPi * fase * h) / (float) h;
        t.synth[(size_t) i] = 0.16f * x;
    }

    // Reverb (retorno): cuatro peines en paralelo sobre la voz, ~1,2 s de cola.
    {
        const int retardos[] = { 1557, 1617, 1491, 1422 };
        std::vector<std::vector<float>> linea (4);
        for (int k = 0; k < 4; ++k) linea[(size_t) k].assign ((size_t) retardos[k], 0.0f);
        std::array<int, 4> idx {};
        juce::IIRFilter hp;
        hp.setCoefficients (juce::IIRCoefficients::makeHighPass (kSr, 250.0));
        for (int i = 0; i < n; ++i)
        {
            const float x = hp.processSingleSampleRaw (t.voz[(size_t) i]);
            float y = 0;
            for (int k = 0; k < 4; ++k)
            {
                auto& l = linea[(size_t) k];
                const float salida = l[(size_t) idx[(size_t) k]];
                l[(size_t) idx[(size_t) k]] = x + 0.86f * salida;
                idx[(size_t) k] = (idx[(size_t) k] + 1) % retardos[k];
                y += salida;
            }
            t.reverb[(size_t) i] = 0.35f * y;
        }
    }

    // Coros: la misma voz, 12 ms tarde y más fuerte que la principal.
    const int d = (int) (0.012 * kSr);
    for (int i = d; i < n; ++i)
        t.coros[(size_t) i] = 1.25f * t.voz[(size_t) (i - d)];

    // Ensanchado: L y R casi en contrafase alrededor de 250 Hz.
    juce::IIRFilter bp1, lp, bpG;
    bp1.setCoefficients (juce::IIRCoefficients::makeBandPass (kSr, 250.0, 1.0));
    lp.setCoefficients (juce::IIRCoefficients::makeLowPass (kSr, 120.0));
    bpG.setCoefficients (juce::IIRCoefficients::makeBandPass (kSr, 1500.0, 0.4));
    for (int i = 0; i < n; ++i)
    {
        const float a = 4.0f * bp1.processSingleSampleRaw (r.nextFloat() - 0.5f);
        t.anchoL[(size_t) i] = a;
        t.anchoR[(size_t) i] = -0.9f * a;
    }

    // Bombo: un golpe cada medio segundo, 55 Hz.
    for (int i = 0; i < n; ++i)
    {
        const int f = i % 24000;
        t.bombo[(size_t) i] = (f < 4800 ? 1.6f * std::exp (-(float) f / 1400.0f) * std::sin (juce::MathConstants<float>::twoPi * 55.0f * (float) f / (float) kSr) : 0.0f)
                            + 0.01f * lp.processSingleSampleRaw (r.nextFloat() - 0.5f);
    }

    // Guitarras: suaves en el verso, 9 dB más fuertes en el estribillo.
    for (int i = 0; i < n; ++i)
    {
        const float nivel = (double) i / kSr < Tema::kEstribillo ? 0.5f : 0.5f * 2.8f;
        t.guitarras[(size_t) i] = nivel * bpG.processSingleSampleRaw (r.nextFloat() - 0.5f);
    }
    return t;
}

struct Sesion2
{
    Cabezal cabezal;
    VictimaProcessor voz;
    TestigoProcessor synth, reverb, coros, ancho, bombo, guitarras;
    DetectiveProcessor detective;
    std::vector<TestigoProcessor*> testigos { &synth, &reverb, &coros, &ancho, &bombo, &guitarras };
    std::map<TestigoProcessor*, float> fader;
    juce::AudioBuffer<float> b { 2, kBloque }, m { 2, kBloque };
    juce::MidiBuffer midi;

    Sesion2()
    {
        std::vector<juce::AudioProcessor*> todos { &voz, &detective };
        for (auto* t : testigos) todos.push_back (t);
        for (auto* p : todos)
        {
            p->setPlayHead (&cabezal);
            p->setPlayConfigDetails (2, 2, kSr, kBloque);
            p->prepareToPlay (kSr, kBloque);
        }
        voz.nombrePista = "Voz principal";
        synth.setNombreManual ("Synth");
        reverb.setNombreManual ("Reverb");
        reverb.setPosicion (bus::posRetorno, 1);
        coros.setNombreManual ("Coros");
        coros.setPosicion (bus::posCoros, 1);
        ancho.setNombreManual ("Ensanchado");
        bombo.setNombreManual ("Bombo");
        guitarras.setNombreManual ("Guitarras");
        fader = { { &synth, 0.9f }, { &reverb, 0.8f }, { &coros, 0.7f }, { &ancho, 0.8f }, { &bombo, 0.9f }, { &guitarras, 1.0f } };
    }

    void tocar (const Tema& t, double desde, double hasta)
    {
        cabezal.sonando = true;
        int bloques = 0;
        for (int64_t p = (int64_t) (desde * kSr); p + kBloque <= (int64_t) (hasta * kSr); p += kBloque, ++bloques)
        {
            cabezal.muestra = p;
            m.clear();
            auto pista = [&] (juce::AudioProcessor& proc, const std::vector<float>& L, const std::vector<float>& R, float g)
            {
                b.copyFrom (0, 0, L.data() + p, kBloque);
                b.copyFrom (1, 0, R.data() + p, kBloque);
                proc.processBlock (b, midi);
                m.addFrom (0, 0, b, 0, 0, kBloque, g);
                m.addFrom (1, 0, b, 1, 0, kBloque, g);
            };
            pista (voz, t.voz, t.voz, 1.0f);
            pista (synth, t.synth, t.synth, fader[&synth]);
            pista (reverb, t.reverb, t.reverb, fader[&reverb]);
            pista (coros, t.coros, t.coros, fader[&coros]);
            pista (ancho, t.anchoL, t.anchoR, fader[&ancho]);
            pista (bombo, t.bombo, t.bombo, fader[&bombo]);
            pista (guitarras, t.guitarras, t.guitarras, fader[&guitarras]);
            detective.processBlock (m, midi);
            if (bloques % 16 == 0)
                detective.patrulla().paso();
            if (bloques % 64 == 0)
                Sesion::bombear (5);
        }
        cabezal.sonando = false;
        detective.patrulla().paso();
    }

    const Veredicto& interrogar (Sintoma s)
    {
        detective.sintoma = (int) s;
        detective.marcar();
        const auto& v = detective.veredicto();
        std::cout << "  -- " << v.info.nombre << (v.ok ? "" : " ERROR: " + v.error) << "\n" << v.informe << "\n";
        for (auto& x : v.sospechosos)
            std::cout << "     " << x.meta.nombre << ": " << juce::String (x.porcentaje, 1) << "% " << nombrePapel (x.papel)
                      << (x.nota.isNotEmpty() ? " (" + x.nota + ")" : juce::String()) << (x.sentencia.isNotEmpty() ? " | " + x.sentencia : juce::String()) << "\n";
        return v;
    }
};

static const Sospechoso* buscar (const Veredicto& v, const juce::String& nombre)
{
    for (auto& s : v.sospechosos)
        if (s.meta.nombre == nombre)
            return &s;
    return nullptr;
}

static void sesionDos (const juce::File& carpeta)
{
    std::cout << "\nSesion 2: sintomas y delitos nuevos\n";
    const auto t = generarTema();
    auto se2 = std::make_unique<Sesion2>();
    auto& s2 = *se2;
    Sesion::bombear (200);

    std::cout << "Patrulla (primera pasada)\n";
    s2.tocar (t, 0.0, Tema::kLargo);
    auto casos = s2.detective.patrulla().casos();
    for (auto& c : casos)
        std::cout << "  Caso #" << c.numero << " " << formatoTiempo (c.inicio) << "-" << formatoTiempo (c.fin) << " "
                  << infoSintoma (c.sintoma).nombre << " -> " << c.culpable << (c.cerrado ? " [CERRADO]" : "") << "\n";
    const auto casoMono = std::find_if (casos.begin(), casos.end(), [] (const Caso& c) { return c.sintoma == Sintoma::caeEnMono; });
    CHEQUEAR (casoMono != casos.end() && casoMono->culpable == "Ensanchado", "la patrulla anota el caso \"se cae en mono\" contra el Ensanchado");
    const auto secciones = s2.detective.patrulla().informeSecciones();
    std::cout << secciones << "\n";
    CHEQUEAR (s2.detective.patrulla().caidaEstribilloDb() >= 1.5f, "desaparición en el estribillo: la voz se hunde "
              + textoDb (s2.detective.patrulla().caidaEstribilloDb()));
    s2.detective.patrulla().sacarFoto();

    std::cout << "Interrogatorios\n";
    s2.tocar (t, 2.0, 5.6); // un verso, para los delitos contra la voz
    {
        const auto& v = s2.interrogar (Sintoma::suplantacion);
        CHEQUEAR (v.ok && ! v.sospechosos.empty() && v.sospechosos.front().meta.nombre == "Synth"
                  && v.sospechosos.front().papel == Papel::culpable, "suplantación: el Synth toca en el registro de la voz");
    }
    {
        const auto& v = s2.interrogar (Sintoma::fuegoAmigo);
        const auto* rev = buscar (v, "Reverb");
        const auto* cor = buscar (v, "Coros");
        CHEQUEAR (rev != nullptr && (rev->papel == Papel::culpable || rev->papel == Papel::complice) && rev->datos.activa,
                  "fuego amigo: la reverb se come el arranque de las frases");
        CHEQUEAR (cor != nullptr && (cor->papel == Papel::culpable || cor->papel == Papel::complice) && std::abs (cor->retrasoMs - 12.0f) < 1.5f,
                  "fuego amigo: los coros se corren " + juce::String (cor != nullptr ? cor->retrasoMs : 0.0f, 1) + " ms");
    }
    {
        const auto& v = s2.interrogar (Sintoma::asfixia);
        CHEQUEAR (v.ok && v.informe.contains ("espacio"), "asfixia: mide el espacio de la voz");
    }
    {
        const auto& v = s2.interrogar (Sintoma::celular);
        const auto* bo = buscar (v, "Bombo");
        CHEQUEAR (bo != nullptr && bo->papel == Papel::desaparece, "prueba en el celular: el bombo desaparece");
    }
    {
        const auto& v = s2.interrogar (Sintoma::limitador);
        CHEQUEAR (v.ok && ! v.sospechosos.empty() && v.sospechosos.front().meta.nombre == "Bombo", "pega en el limitador: el bombo");
    }
    {
        const auto& v = s2.interrogar (Sintoma::caeEnMono);
        CHEQUEAR (v.ok && ! v.sospechosos.empty() && v.sospechosos.front().meta.nombre == "Ensanchado", "se cae en mono: el Ensanchado");
        s2.detective.ejecutarSentencia();
        for (int k = 0; k < 20; ++k) Sesion::bombear (20);
        CHEQUEAR (s2.ancho.haySentencia(), "el Testigo del Ensanchado recibe la sentencia: " + s2.ancho.textoSentencia());
    }

    std::cout << "Patrulla (segunda pasada, con la sentencia y el synth +4 dB)\n";
    s2.fader[&s2.synth] *= 1.585f;
    s2.tocar (t, 0.0, Tema::kLargo);
    casos = s2.detective.patrulla().casos();
    bool monoCerrado = false;
    for (auto& c : casos)
    {
        std::cout << "  Caso #" << c.numero << " " << infoSintoma (c.sintoma).nombre << " -> " << c.culpable << (c.cerrado ? " [CASO CERRADO]" : "") << "\n";
        monoCerrado = monoCerrado || (c.sintoma == Sintoma::caeEnMono && c.cerrado);
    }
    CHEQUEAR (monoCerrado, "después de la sentencia, el caso de mono queda CERRADO");

    std::cout << "Reconstruccion de los hechos\n";
    juce::String informe;
    const auto cambios = s2.detective.patrulla().queCambio (informe);
    std::cout << informe << "\n";
    const auto synth = std::find_if (cambios.begin(), cambios.end(), [] (const Cambio& c) { return c.nombre == "Synth"; });
    CHEQUEAR (synth != cambios.end() && std::abs (synth->nivelDb - 4.0f) < 1.5f, "el Synth está 4 dB más fuerte que en la foto");
    const auto an = std::find_if (cambios.begin(), cambios.end(), [] (const Cambio& c) { return c.nombre == "Ensanchado"; });
    CHEQUEAR (an != cambios.end() && an->anchoDb < -2.0f, "el Ensanchado está más angosto");

    std::cout << "Tablero de corcho\n";
    const auto fichas = s2.detective.patrulla().fichas();
    const auto choques = s2.detective.patrulla().choques();
    for (size_t i = 0; i < choques.size() && i < 5; ++i)
        std::cout << "  " << choques[i].a << " <-> " << choques[i].b << ": " << juce::roundToInt (choques[i].puntaje * 100) << "% en " << textoHz (choques[i].hz) << "\n";
    CHEQUEAR (fichas.size() == 7, "una foto por pista (" + juce::String ((int) fichas.size()) + ")");
    CHEQUEAR (! choques.empty() && choques.front().puntaje > 0.05f, "hilo rojo entre las pistas que chocan");

    std::cout << "Estado guardado\n";
    {
        juce::MemoryBlock estado;
        s2.detective.getStateInformation (estado);
        DetectiveProcessor copia;
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        CHEQUEAR (copia.patrulla().casos().size() == casos.size() && copia.patrulla().hayFoto(), "el expediente y la foto vuelven con el proyecto");
    }

    std::cout << "Capturas del Detective\n";
    {
        s2.detective.sobrio = true;
        s2.tocar (t, 6.5, 10.0);
        s2.interrogar (Sintoma::caeEnMono);
        const char* nombres[] = { "detective-alto.png", "detective-patrulla.png", "detective-reconstruccion.png", "detective-tablero.png" };
        for (int v = 0; v < 4; ++v)
        {
            s2.detective.vista = v;
            std::unique_ptr<juce::AudioProcessorEditor> ed (s2.detective.createEditor());
            for (int k = 0; k < 30; ++k) Sesion::bombear (25);
            if (v == 2)
            {
                // En la reconstrucción, apretar "¿Qué cambió?" antes de sacar la captura.
                std::function<juce::Button*(juce::Component&)> buscarBoton = [&] (juce::Component& c) -> juce::Button*
                {
                    if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->isVisible() && b->getParentComponent()->isVisible() && b->getButtonText().contains ("cambi"))
                        return b;
                    for (auto* h : c.getChildren())
                        if (auto* r = buscarBoton (*h))
                            return r;
                    return nullptr;
                };
                auto* boton = buscarBoton (*ed);
                CHEQUEAR (boton != nullptr, "la vista de reconstrucción tiene el botón \"¿Qué cambió?\"");
                if (boton != nullptr)
                    boton->triggerClick();
                for (int k = 0; k < 60; ++k) Sesion::bombear (25);
            }
            if (v == 1)
            {
                // En la patrulla, abrir el primer caso para que el expediente no quede vacío.
                std::function<VistaPatrulla*(juce::Component&)> buscarVista = [&] (juce::Component& c) -> VistaPatrulla*
                {
                    if (auto* vp = dynamic_cast<VistaPatrulla*> (&c))
                        return vp;
                    for (auto* h : c.getChildren())
                        if (auto* r = buscarVista (*h))
                            return r;
                    return nullptr;
                };
                if (auto* vp = buscarVista (*ed))
                    vp->elegirCaso (0);
                for (int k = 0; k < 60; ++k) Sesion::bombear (25);
            }
            capturar (*ed, carpeta.getChildFile (nombres[v]));
        }
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto carpeta = juce::File (argc > 1 ? juce::String (argv[1]) : juce::String ("/tmp/culpable-capturas"));
    carpeta.createDirectory();

    // Una licencia de prueba en una carpeta temporal: nunca toca la del equipo.
    const auto carpetaLicencia = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("culpable-banco", {});
    Licencia::usarCarpeta (carpetaLicencia);
    juce::SharedResourcePointer<Licencia> licencia;
    std::cout << "Licencia\n";
    {
        VictimaProcessor victima;
        TestigoProcessor testigo;
        DetectiveProcessor detective;
        victima.prepareToPlay (kSr, 512);
        auto a = victima.ajustesEq();
        a.encendido = true;
        a.personalidad = eq::grafico;
        a.gra.db.fill (6.0f);
        eq::escribirTodo (victima.parametros, a);
        auto cambia = [&]
        {
            juce::Random r (1);
            juce::MidiBuffer midi;
            float maximo = 0;
            for (int k = 0; k < 20; ++k)
            {
                juce::AudioBuffer<float> b (2, 512), copia;
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 512; ++i)
                        b.setSample (c, i, 0.1f * (r.nextFloat() - 0.5f));
                copia.makeCopyOf (b);
                victima.processBlock (b, midi);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 512; ++i)
                        maximo = std::max (maximo, std::abs (b.getSample (c, i) - copia.getSample (c, i)));
            }
            return maximo;
        };
        CHEQUEAR (cambia() == 0.0f, "sin activar, el audio pasa idéntico (ni procesa ni se corta)");

        std::unique_ptr<juce::AudioProcessorEditor> ev (victima.createEditor()), et (testigo.createEditor()), ed (detective.createEditor());
        auto panel = [] (juce::AudioProcessorEditor& e) -> PanelActivacion*
        {
            for (auto* c : e.getChildren())
                if (auto* p = dynamic_cast<PanelActivacion*> (c))
                    return p;
            return nullptr;
        };
        Sesion::bombear (300);
        for (auto* e : { ev.get(), et.get(), ed.get() })
            CHEQUEAR (panel (*e) != nullptr && panel (*e)->isVisible() && panel (*e)->getBounds() == e->getLocalBounds(), "el panel de activación tapa la ventana");
        capturar (*ev, carpeta.getChildFile ("activar-victima.png"));
        capturar (*ed, carpeta.getChildFile ("activar-detective.png"));
        panel (*et)->mostrar (Licencia::Resultado::sinLugar);
        capturar (*et, carpeta.getChildFile ("activar-testigo.png"));

        const auto r = licencia->activar ("BANCO", [] (const juce::String&, bool)
        { return Licencia::Respuesta { 200, R"({"success":true,"uses":1,"purchase":{"refunded":false}})" }; });
        CHEQUEAR (r == Licencia::Resultado::activada, "se activa");
        Sesion::bombear (500);
        for (auto* e : { ev.get(), et.get(), ed.get() })
            CHEQUEAR (! panel (*e)->isVisible(), "el panel se va solo al activar");
        CHEQUEAR (cambia() > 0.001f, "activado, procesa");
    }

    const auto s = generar (9.0);
    auto sesion = std::make_unique<Sesion>();
    auto& se = *sesion;
    Sesion::bombear (100);

    std::cout << "Modo investigacion\n";
    se.victima.letra = T ("si se sabe sos ese sur sal sed son sin");
    se.victima.artista = "Banco";
    se.victima.abrirCaso();
    se.tocar (s, 0.0, 8.5);
    se.parar (1500);
    for (int k = 0; k < 200 && se.victima.estado() != VictimaProcessor::Estado::casoAbierto; ++k)
        Sesion::bombear (20);
    CHEQUEAR (se.victima.estado() == VictimaProcessor::Estado::casoAbierto, "la investigación se cierra sola al parar");
    int eses = 0;
    for (auto& e : se.victima.evidencias())
        if (e.tipo != TipoEvidencia::aspereza) ++eses;
    CHEQUEAR (eses == (int) s.eses.size(), "encuentra " + juce::String (eses) + " de " + juce::String ((int) s.eses.size()) + " eses");
    std::cout << se.victima.informe() << "\n" << se.victima.informeCadena() << "\n";
    CHEQUEAR (se.victima.informeCadena().contains ("suben"), "cadena de custodia: detecta que el EQ sube las eses");

    std::cout << "Sentencia en la Victima\n";
    se.victima.sentenciaSugerida();
    se.victima.ejecutarSentencia();
    Sesion::bombear (50);
    std::vector<float> antes, despues;
    // "antes": la entrada de la víctima tal cual (sin sentencia) se mide con Apelar
    se.victima.apelar (true);
    se.tocar (s, 1.0, 8.0, &antes);
    se.victima.apelar (false);
    se.tocar (s, 1.0, 8.0, &despues);
    const double eA = energiaEn (antes, (int64_t) kSr, s.eses, 8.0) / std::pow (10.0, se.victima.compensacionAntesDb() / 10.0);
    const double eD = energiaEn (despues, (int64_t) kSr, s.eses, 8.0);
    const float bajaDb = aDb (eD) - aDb (eA);
    CHEQUEAR (bajaDb < -2.0f, "las eses bajan " + textoDb (bajaDb) + " con la sentencia");
    double fueraA = 0, fueraD = 0;
    for (size_t k = 0; k < antes.size(); ++k)
    {
        const int64_t p = (int64_t) kSr + (int64_t) k;
        bool enEse = false;
        for (auto [a, b] : s.eses) enEse = enEse || (p >= a - 400 && p < b + 400);
        if (! enEse) { fueraA += (double) antes[k] * antes[k]; fueraD += (double) despues[k] * despues[k]; }
    }
    CHEQUEAR (std::abs (aDb (fueraD) - aDb (fueraA) + se.victima.compensacionAntesDb()) < 0.2f,
              "fuera de las eses el audio queda igual (transparente)");

    std::cout << "Detective: sibilancia con complices\n";
    se.detective.sintoma = (int) Sintoma::sibilancia;
    se.tocar (s, 1.0, 5.0, nullptr, nullptr, 4.5);
    Sesion::bombear (50);
    const auto& v = se.detective.veredicto();
    CHEQUEAR (v.ok, "veredicto " + v.error);
    float suma = 0;
    bool hatsAcusado = false, vozAcusada = false;
    for (auto& x : v.sospechosos)
    {
        suma += x.porcentaje;
        std::cout << "  " << x.meta.nombre << ": " << x.porcentaje << "% fader=" << x.ganancia << " " << nombrePapel (x.papel) << " | " << x.sentencia << "\n";
        if (x.meta.nombre == "Hi-hat" && x.porcentaje > 10) hatsAcusado = true;
        if (x.meta.rol == bus::rolVictima && x.porcentaje > 10) vozAcusada = true;
    }
    CHEQUEAR (std::abs (suma + v.sinTestigo - 100.0f) < 0.5f && std::abs (v.sinTestigo) < 5.0f, "los porcentajes suman 100");
    CHEQUEAR (hatsAcusado && vozAcusada, "acusa a la voz y al hi-hat como cómplice");
    bool entradaNoCuenta = true;
    for (auto& x : v.sospechosos)
        if (x.meta.nombre == "Voz (entrada)") entradaNoCuenta = false;
    CHEQUEAR (entradaNoCuenta, "el testigo de la cadena de la voz no se cuenta dos veces");

    std::cout << "Ejecutar sentencia del Detective en el Testigo del hi-hat\n";
    se.detective.ejecutarSentencia();
    for (int k = 0; k < 20; ++k) Sesion::bombear (20);
    CHEQUEAR (se.hats.haySentencia(), "el Testigo recibe la sentencia: " + se.hats.textoSentencia());
    std::vector<float> hatsAntes, hatsDespues;
    se.detective.apelar (true);
    se.tocar (s, 1.0, 8.0, nullptr, &hatsAntes);
    se.detective.apelar (false);
    se.tocar (s, 1.0, 8.0, nullptr, &hatsDespues);
    const float bajaHats = aDb (energiaEn (hatsDespues, (int64_t) kSr, s.eses, 8.0)) - aDb (energiaEn (hatsAntes, (int64_t) kSr, s.eses, 8.0));
    std::vector<std::pair<int64_t, int64_t>> fuera;
    for (size_t k = 0; k + 1 < s.eses.size(); ++k)
        fuera.emplace_back (s.eses[k].second + 2400, s.eses[k + 1].first - 2400);
    const float cambioFuera = aDb (energiaEn (hatsDespues, (int64_t) kSr, fuera, 8.0)) - aDb (energiaEn (hatsAntes, (int64_t) kSr, fuera, 8.0));
    CHEQUEAR (bajaHats < -1.0f, "el hi-hat baja " + textoDb (bajaHats) + " sólo cuando cae sobre una ese");
    CHEQUEAR (std::abs (cambioFuera) < 0.5f, "fuera de las eses el hi-hat no cambia (" + textoDb (cambioFuera) + ")");

    std::cout << "El Detective dicta el EQ de la voz\n";
    {
        se.detective.deshacer();
        se.detective.sintoma = (int) Sintoma::chillido;
        se.tocar (s, 1.0, 5.0, nullptr, nullptr, 4.5);
        Sesion::bombear (50);
        const auto& vc = se.detective.veredicto();
        const Sospechoso* voz = nullptr;
        for (auto& x : vc.sospechosos)
        {
            std::cout << "  " << x.meta.nombre << ": " << x.porcentaje << "% " << nombrePapel (x.papel) << " | " << x.sentencia << "\n";
            if (x.meta.rol == bus::rolVictima)
                voz = &x;
        }
        CHEQUEAR (voz != nullptr && voz->eq.activa && voz->eq.personalidad == eq::consola,
                  "chillido en la voz: la sentencia propone un corte con la Consola");
        se.detective.ejecutarSentencia();
        for (int k = 0; k < 20; ++k) Sesion::bombear (20);
        const auto a = se.victima.ajustesEq();
        CHEQUEAR (a.encendido && a.personalidad == eq::consola && a.con.maDb < -1.0f && a.con.maHz > 2000.0f && a.con.maHz < 5000.0f,
                  "Ejecutar sentencia carga el EQ en la Víctima: " + se.victima.sentenciaEqDetective());
        se.detective.apelar (true);
        CHEQUEAR (se.victima.eqEnApelacion(), "Apelar: la Víctima escucha el EQ como estaba");
        se.detective.apelar (false);
        CHEQUEAR (se.victima.dinamica().segundosVoz > 3.0, "mide la dinámica por banda mientras suena ("
                  + juce::String (se.victima.dinamica().segundosVoz, 1) + " s de voz)");
        std::cout << se.victima.dinamica().texto << "\n";
    }

    std::cout << "La cadena: proponer, antes y después, orden\n";
    {
        se.tocar (s, 0.5, 8.0);
        for (int k = 0; k < 20; ++k) Sesion::bombear (20);
        se.victima.proponerCadena();
        std::cout << "  " << se.victima.textoPropuesta() << "\n";
        const auto c = se.victima.ajustesCadena();
        CHEQUEAR (c.lim.encendido && se.victima.puedeDeshacerPropuesta(), "propone la cadena entera desde la dinámica");
        std::vector<float> conCadena, sinCadena;
        se.tocar (s, 1.0, 8.0, &conCadena);
        se.victima.setAntesCadena (true);
        se.tocar (s, 1.0, 8.0, &sinCadena);
        se.victima.setAntesCadena (false);
        auto energia = [] (const std::vector<float>& x) { double e = 0; for (auto v : x) e += (double) v * v; return aDb (e); };
        const float diferencia = energia (sinCadena) - energia (conCadena);
        CHEQUEAR (std::abs (diferencia) < 1.5f, T ("Antes y Después suenan al mismo volumen (") + textoDb (diferencia, 1, true) + ")");
        auto o = se.victima.orden();
        std::swap (o[1], o[3]);
        se.victima.setOrden (o);
        juce::MemoryBlock estado;
        se.victima.getStateInformation (estado);
        VictimaProcessor copia;
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        CHEQUEAR (copia.orden() == o && copia.ajustesCadena() == se.victima.ajustesCadena(), "el orden y la cadena vuelven con el proyecto");
        std::swap (o[1], o[3]);
        se.victima.setOrden (o);
    }

    // La captura de la web: el caso abierto y la sentencia aplicada, antes de alterar la evidencia.
    {
        const auto artistaAntes = se.victima.artista;
        se.victima.artista = "Lu";
        se.victima.sobrio = true;
        se.tocar (s, 1.0, 4.2);
        std::unique_ptr<juce::AudioProcessorEditor> ev (se.victima.createEditor());
        for (int k = 0; k < 40; ++k) Sesion::bombear (25);
        capturar (*ev, carpeta.getChildFile ("victima-web.png"));
        ev.reset();
        se.victima.artista = artistaAntes;
    }

    std::cout << "Evidencia alterada\n";
    {
        Senales otra = s;
        for (size_t k = (size_t) (2.0 * kSr); k < (size_t) (5.0 * kSr); ++k)
            otra.voz[k] *= 0.1f; // otra toma, mucho más baja
        se.tocar (otra, 1.0, 5.5);
        for (int k = 0; k < 10; ++k) Sesion::bombear (20);
        CHEQUEAR (se.victima.evidenciaAlterada(), "detecta que la voz cambió");
    }

    std::cout << "Estado guardado\n";
    {
        juce::MemoryBlock estado;
        se.victima.getStateInformation (estado);
        VictimaProcessor copia;
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        CHEQUEAR (copia.evidencias().size() == se.victima.evidencias().size() && ! copia.evidencias().front().clip.empty(),
                  "las eses vuelven con el proyecto (" + juce::String ((int) estado.getSize() / 1024) + " KB)");
    }

    std::cout << "Capturas\n";
    {
        se.victima.sobrio = true;
        se.detective.sobrio = true;
        se.tocar (s, 1.0, 5.0);
        std::unique_ptr<juce::AudioProcessorEditor> ev (se.victima.createEditor());
        std::unique_ptr<juce::AudioProcessorEditor> et (se.hats.createEditor());
        std::unique_ptr<juce::AudioProcessorEditor> ed (se.detective.createEditor());
        for (int k = 0; k < 40; ++k) Sesion::bombear (25);
        capturar (*ev, carpeta.getChildFile ("victima.png"));

        // La Lámpara con un ajuste de brillo
        {
            auto a = se.victima.ajustesEq();
            auto otra = a;
            otra.personalidad = eq::lampara;
            otra.lam.gravesPaso = 2;
            otra.lam.realce = 4.0f;
            otra.lam.atenuar = 5.0f;
            otra.lam.mediosPaso = 7;
            otra.lam.mediosDb = 2.0f;
            otra.lam.airePaso = 4;
            otra.lam.aire = 4.0f;
            otra.lam.calor = 3.5f;
            eq::escribirTodo (se.victima.parametros, otra);
            for (int k = 0; k < 10; ++k) Sesion::bombear (25);
            capturar (*ev, carpeta.getChildFile ("victima-lampara.png"));
            otra.personalidad = eq::grafico;
            otra.gra.db = { 0, -2, 0, -3, 0, 1.5f, 3, 2, 0, 2.5f };
            eq::escribirTodo (se.victima.parametros, otra);
            for (int k = 0; k < 10; ++k) Sesion::bombear (25);
            capturar (*ev, carpeta.getChildFile ("victima-grafico.png"));
            otra.personalidad = eq::claseA;
            otra.ca.pasaAltosPaso = 2;
            otra.ca.gravesPaso = 1;
            otra.ca.gravesDb = -3.0f;
            otra.ca.mediosPaso = 3;
            otra.ca.mediosDb = 4.0f;
            otra.ca.agudosDb = 2.0f;
            otra.ca.hierro = 4.0f;
            eq::escribirTodo (se.victima.parametros, otra);
            for (int k = 0; k < 10; ++k) Sesion::bombear (25);
            capturar (*ev, carpeta.getChildFile ("victima-clasea.png"));
            otra.personalidad = eq::aire;
            otra.ai.db = { 0, -1.5f, -2.0f, 0, 1.0f };
            otra.ai.airePaso = 3;
            otra.ai.aireDb = 6.0f;
            eq::escribirTodo (se.victima.parametros, otra);
            for (int k = 0; k < 10; ++k) Sesion::bombear (25);
            capturar (*ev, carpeta.getChildFile ("victima-aire.png"));
            eq::escribirTodo (se.victima.parametros, a);
            for (int k = 0; k < 4; ++k) Sesion::bombear (25);
        }
        // Las otras solapas
        if (auto* ve = dynamic_cast<VictimaEditor*> (ev.get()))
        {
            auto& escena = ve->escenaDelCrimen();
            se.tocar (s, 1.0, 3.0);
            const std::pair<int, const char*> solapas[] = { { cadena::modCompresor, "victima-compresor.png" },
                                                            { cadena::modSaturacion, "victima-saturacion.png" },
                                                            { cadena::modLimitador, "victima-limitador.png" } };
            for (auto [m, archivo] : solapas)
            {
                escena.elegirSolapa (m);
                for (int k = 0; k < 10; ++k) Sesion::bombear (25);
                capturar (*ev, carpeta.getChildFile (archivo));
            }
            // Los modelos nuevos de compresor y saturación
            {
                const auto antes = se.victima.ajustesCadena();
                auto otra = antes;
                otra.comp.encendido = true;
                otra.comp.modelo = cadena::diodo;
                otra.comp.umbralDb = -28;
                otra.comp.ratio = 4;
                otra.sat.encendido = true;
                otra.sat.caracter = cadena::excitador;
                otra.sat.drive = 5;
                cadena::escribirTodo (se.victima.parametros, otra);
                escena.elegirSolapa (cadena::modCompresor);
                for (int k = 0; k < 10; ++k) Sesion::bombear (25);
                capturar (*ev, carpeta.getChildFile ("victima-diodo.png"));
                escena.elegirSolapa (cadena::modSaturacion);
                for (int k = 0; k < 10; ++k) Sesion::bombear (25);
                capturar (*ev, carpeta.getChildFile ("victima-excitador.png"));
                cadena::escribirTodo (se.victima.parametros, antes);
            }
            escena.elegirSolapa (cadena::modEq);
        }
        capturar (*et, carpeta.getChildFile ("testigo.png"));
        capturar (*ed, carpeta.getChildFile ("detective.png"));
    }

    std::cout << "Deshacer la sentencia de EQ\n";
    {
        se.detective.deshacer();
        for (int k = 0; k < 20; ++k) Sesion::bombear (20);
        const auto a = se.victima.ajustesEq();
        CHEQUEAR (a.personalidad == eq::lampara && std::abs (a.con.maDb) < 0.01f && se.victima.sentenciaEqDetective().isEmpty(),
                  "Deshacer vuelve el EQ de la Víctima a como estaba");
    }

    sesion.reset();
    sesionDos (carpeta);
    carpetaLicencia.deleteRecursively();
    std::cout << (fallas == 0 ? "\nTODO OK\n" : "\nHAY FALLAS: " + std::to_string (fallas) + "\n");
    return fallas == 0 ? 0 : 1;
}
