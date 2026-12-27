// Pruebas de la lógica de Culpable (sin DAW): letra, forense, proyección y comisaría.
#include "core/Cuadrador.h"
#include "core/Licencia.h"
#include "detective/Investigacion.h"
#include "victima/Dinamica.h"
#include "victima/Forense.h"

#include <functional>
#include <iostream>
#include <thread>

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
    for (int n = 0; n < 400; ++n, pos += bloque)
    {
        for (int i = 0; i < bloque; ++i)
        {
            a[(size_t) i] = fA.processSingleSampleRaw (r.nextFloat() - 0.5f);
            b[(size_t) i] = fB.processSingleSampleRaw (r.nextFloat() - 0.5f) * 0.6f;
            cc_[(size_t) i] = fC.processSingleSampleRaw (r.nextFloat() - 0.5f) * 1.5f;
            m[(size_t) i] = gA * a[(size_t) i] + gB * b[(size_t) i] + gC * cc_[(size_t) i];
        }
        ca.procesar (a.data(), nullptr, bloque, pos, true, [&] (int64_t p, const float* x, const float*, float) { c->escribirCuadro (lugarA, p, x); });
        cb.procesar (b.data(), nullptr, bloque, pos, true, [&] (int64_t p, const float* x, const float*, float) { c->escribirCuadro (lugarB, p, x); });
        cc.procesar (cc_.data(), nullptr, bloque, pos, true, [&] (int64_t p, const float* x, const float*, float) { c->escribirCuadro (lugarC, p, x); });
        cd.procesar (m.data(), nullptr, bloque, pos, true, [&] (int64_t p, const float* x, const float*, float) { c->escribirCuadro (lugarDet, p, x); });
    }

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

    for (int l : { lugarDet, lugarA, lugarB, lugarC }) c->liberar (l);
}

/** Alimenta la Comisaría con pistas estéreo y su suma (el master), como si sonaran en un DAW. */
struct Escena
{
    struct Pista { int lugar; std::vector<float> L, R; float g; Cuadrador cu; };
    std::shared_ptr<bus::Comisaria> c = bus::Comisaria::obtener();
    int lugarDet = -1;
    std::vector<std::unique_ptr<Pista>> pistas;
    Cuadrador cuDet;

    Escena()
    {
        lugarDet = c->reclamar (-1);
        c->escribirMeta (lugarDet, bus::rolDetective, 0, 0, "Master", 48000.0);
    }
    ~Escena()
    {
        for (auto& p : pistas) c->liberar (p->lugar);
        c->liberar (lugarDet);
    }
    Pista& agregar (const juce::String& nombre, int n, float g, int rol = bus::rolTestigo, int posicion = bus::posPista)
    {
        auto p = std::make_unique<Pista>();
        p->lugar = c->reclamar (-1);
        p->L.assign ((size_t) n, 0.0f);
        p->R.assign ((size_t) n, 0.0f);
        p->g = g;
        c->escribirMeta (p->lugar, rol, posicion, 0, nombre, 48000.0);
        pistas.push_back (std::move (p));
        return *pistas.back();
    }
    void tocar (int64_t pos0)
    {
        const int bloque = 512, n = (int) pistas.front()->L.size();
        std::vector<float> m ((size_t) bloque), s ((size_t) bloque), ml ((size_t) bloque), mr ((size_t) bloque);
        for (int i0 = 0; i0 + bloque <= n; i0 += bloque)
        {
            std::fill (ml.begin(), ml.end(), 0.0f);
            std::fill (mr.begin(), mr.end(), 0.0f);
            for (auto& p : pistas)
            {
                bool estereo = false;
                for (int i = 0; i < bloque; ++i)
                {
                    const float l = p->L[(size_t) (i0 + i)], r = p->R[(size_t) (i0 + i)];
                    m[(size_t) i] = 0.5f * (l + r);
                    s[(size_t) i] = 0.5f * (l - r);
                    estereo = estereo || l != r;
                    ml[(size_t) i] += p->g * l;
                    mr[(size_t) i] += p->g * r;
                }
                const int lugar = p->lugar;
                p->cu.procesar (m.data(), estereo ? s.data() : nullptr, bloque, pos0 + i0, true,
                                [&] (int64_t q, const float* x, const float* lx, float pk) { c->escribirCuadro (lugar, q, x, lx, pk); });
            }
            for (int i = 0; i < bloque; ++i)
            {
                m[(size_t) i] = 0.5f * (ml[(size_t) i] + mr[(size_t) i]);
                s[(size_t) i] = 0.5f * (ml[(size_t) i] - mr[(size_t) i]);
            }
            cuDet.procesar (m.data(), s.data(), bloque, pos0 + i0, true,
                            [&] (int64_t q, const float* x, const float* lx, float pk) { c->escribirCuadro (lugarDet, q, x, lx, pk); });
            for (auto& p : pistas) c->latido (p->lugar);
            c->latido (lugarDet);
        }
    }
};

static void pruebaRetraso()
{
    std::cout << "Retraso (GCC-PHAT)\n";
    const double sr = 48000;
    const int n = 48000, d = 576; // 12 ms
    juce::Random r (5);
    std::vector<float> x ((size_t) n), y ((size_t) n, 0.0f);
    for (auto& v : x) v = r.nextFloat() - 0.5f;
    for (int i = d; i < n; ++i) y[(size_t) i] = 0.8f * x[(size_t) (i - d)];
    Cuadrador ca, cb;
    std::vector<Espectro> A, B;
    auto guardar = [] (std::vector<Espectro>& dest)
    {
        return [&dest] (int64_t, const float* reim, const float*, float)
        {
            Espectro e ((size_t) bus::kBins);
            for (int k = 0; k < bus::kBins; ++k) e[(size_t) k] = { reim[2 * k], reim[2 * k + 1] };
            dest.push_back (std::move (e));
        };
    };
    ca.procesar (y.data(), nullptr, n, 0, true, guardar (A));
    cb.procesar (x.data(), nullptr, n, 0, true, guardar (B));
    std::vector<bool> usar (A.size(), true);
    for (size_t f = 0; f < 4 && f < usar.size(); ++f) usar[f] = false;
    float fuerza = 0;
    const int lag = Investigacion::retraso (A, B, usar, sr, 300.0f, 4000.0f, 1920, &fuerza);
    CHEQUEAR (std::abs (lag - d) <= 2 && fuerza > 0.5f, "encuentra 12 ms de retraso (" + juce::String (lag) + " muestras, fuerza " + juce::String (fuerza, 2) + ")");
}

static void pruebaMonoYLimitador()
{
    std::cout << "Se cae en mono + pega en el limitador\n";
    const int n = 48000 * 5;
    Escena e;
    if (! e.c->ok()) return;
    juce::Random r (9);
    juce::IIRFilter f1, f2, f3, f4;
    f1.setCoefficients (juce::IIRCoefficients::makeBandPass (48000, 400, 0.7));
    f2.setCoefficients (juce::IIRCoefficients::makeBandPass (48000, 2000, 0.7));
    f3.setCoefficients (juce::IIRCoefficients::makeBandPass (48000, 2000, 0.7));
    f4.setCoefficients (juce::IIRCoefficients::makeLowPass (48000, 120));

    auto& ancho = e.agregar ("Ensanchado", n, 0.8f);      // L y R casi en contrafase en los medios
    auto& guitarra = e.agregar ("Guitarra", n, 0.7f);     // estéreo descorrelacionado
    auto& bombo = e.agregar ("Bombo", n, 0.9f);           // mono, golpes fuertes
    for (int i = 0; i < n; ++i)
    {
        const float a = f1.processSingleSampleRaw (r.nextFloat() - 0.5f);
        ancho.L[(size_t) i] = a;
        ancho.R[(size_t) i] = -0.85f * a;
        guitarra.L[(size_t) i] = 0.5f * f2.processSingleSampleRaw (r.nextFloat() - 0.5f);
        guitarra.R[(size_t) i] = 0.5f * f3.processSingleSampleRaw (r.nextFloat() - 0.5f);
        const int fase = i % 24000; // un golpe cada medio segundo
        const float golpe = fase < 4800 ? 3.0f * std::exp (-(float) fase / 1200.0f) * std::sin (juce::MathConstants<float>::twoPi * 55.0f * (float) fase / 48000.0f) : 0.0f;
        bombo.L[(size_t) i] = bombo.R[(size_t) i] = golpe + 0.02f * f4.processSingleSampleRaw (r.nextFloat() - 0.5f);
    }
    e.tocar (48000LL * 600);

    auto w = Investigacion::leerVentana (*e.c, e.lugarDet);
    CHEQUEAR (w.ok, "lee la ventana " + w.error);
    if (! w.ok) return;

    auto mono = Investigacion::analizar (w, Sintoma::caeEnMono, codigosPenales()[0]);
    CHEQUEAR (mono.ok, "veredicto de mono " + mono.error);
    std::cout << "  " << mono.informe << "\n";
    for (auto& s : mono.sospechosos)
        std::cout << "  " << s.meta.nombre << ": " << s.porcentaje << "% corr=" << s.correlacion << " " << nombrePapel (s.papel) << " | " << s.sentencia << "\n";
    CHEQUEAR (! mono.sospechosos.empty() && mono.sospechosos.front().meta.nombre == "Ensanchado"
              && mono.sospechosos.front().papel == Papel::culpable, "el ensanchado es el culpable de que se caiga en mono");
    CHEQUEAR (! mono.sospechosos.empty() && mono.sospechosos.front().datos.tipo == bus::sentAngostar
              && mono.sospechosos.front().datos.activa, "la sentencia angosta el estéreo");
    CHEQUEAR (mono.info.loHz < 400.0f && mono.info.hiHz > 400.0f, "la banda incluye 400 Hz");

    auto aut = Investigacion::analizar (w, Sintoma::automatico, codigosPenales()[0]);
    CHEQUEAR (aut.ok && aut.sintoma == Sintoma::caeEnMono, "el síntoma automático lo detecta: " + aut.info.nombre);

    auto lim = Investigacion::analizar (w, Sintoma::limitador, codigosPenales()[0]);
    CHEQUEAR (lim.ok, "veredicto de limitador " + lim.error);
    std::cout << "  " << lim.informe << "\n";
    CHEQUEAR (! lim.sospechosos.empty() && lim.sospechosos.front().meta.nombre == "Bombo", "el bombo pega en el limitador");
    CHEQUEAR (! lim.sospechosos.empty() && lim.sospechosos.front().datos.activa && lim.sospechosos.front().datos.hiHz < 200.0f,
              "la sentencia recorta los graves del bombo");
}

static void pruebaAbuso()
{
    std::cout << "Abuso de autoridad\n";
    std::vector<Evidencia> ev;
    MedicionCadena toma, final;
    toma.paso = 1; toma.nombre = "Toma";
    final.paso = 1000; final.nombre = "Voz final";
    for (int i = 0; i < 10; ++i)
    {
        Evidencia e;
        e.inicio = (int64_t) i * 48000;
        e.fin = e.inicio + 4800;
        ev.push_back (e);
        const int64_t k = ((e.inicio + e.fin) / 2 + bus::kSalto) / bus::kSalto;
        toma.cuadros[k] = { 1.0f, 1.0f };   // eses al nivel del cuerpo
        final.cuadros[k] = { 0.08f, 1.0f }; // 11 dB abajo: el de-esser se pasó
    }
    const auto t = Forense::informeCadena ({ toma, final }, ev, codigosPenales()[0]);
    std::cout << "  " << t << "\n";
    CHEQUEAR (t.contains ("ABUSO DE AUTORIDAD"), "detecta que el de-esser se pasa");
}

static void pruebaBeat()
{
    std::cout << "Beat entero en una pista\n";
    const int n = 48000 * 5;
    Escena e;
    if (! e.c->ok()) return;
    juce::Random r (21);
    juce::IIRFilter fv, fb, fk, fp;
    fp.setCoefficients (juce::IIRCoefficients::makeBandPass (48000, 350, 1.0));
    fv.setCoefficients (juce::IIRCoefficients::makeBandPass (48000, 1800, 1.0));
    fb.setCoefficients (juce::IIRCoefficients::makeBandPass (48000, 2200, 0.8));
    fk.setCoefficients (juce::IIRCoefficients::makeLowPass (48000, 120));

    auto& voz = e.agregar ("Voz", n, 1.0f, bus::rolVictima);
    auto& beat = e.agregar ("Beat", n, 0.9f, bus::rolTestigo, bus::posBeat);
    for (int i = 0; i < n; ++i)
    {
        const bool canta = (i % 72000) < 48000; // frases de 1 s con medio segundo de aire
        const float t = (float) i / 48000.0f;
        const float v = canta ? 0.25f * std::sin (juce::MathConstants<float>::twoPi * 220.0f * t) + 0.6f * fv.processSingleSampleRaw (r.nextFloat() - 0.5f) : 0.0f;
        voz.L[(size_t) i] = voz.R[(size_t) i] = v;
        const float synth = 1.4f * fb.processSingleSampleRaw (r.nextFloat() - 0.5f);
        const int fase = i % 24000;
        const float golpe = fase < 4800 ? 0.8f * std::exp (-(float) fase / 1200.0f) * std::sin (juce::MathConstants<float>::twoPi * 55.0f * (float) fase / 48000.0f) : 0.0f;
        const float k = golpe + 0.05f * fk.processSingleSampleRaw (r.nextFloat() - 0.5f);
        const float pad = 1.2f * fp.processSingleSampleRaw (r.nextFloat() - 0.5f);
        beat.L[(size_t) i] = synth + k + pad;
        beat.R[(size_t) i] = 0.8f * synth + k + pad;
    }
    e.tocar (48000LL * 900);

    auto w = Investigacion::leerVentana (*e.c, e.lugarDet);
    CHEQUEAR (w.ok, "lee la ventana " + w.error);
    if (! w.ok) return;
    auto v = Investigacion::analizar (w, Sintoma::tapaLaVoz, codigosPenales()[0]);
    CHEQUEAR (v.ok, "veredicto de tapa la voz " + v.error);
    std::cout << "  " << v.informe << "\n";
    const Sospechoso* b = nullptr;
    for (auto& s : v.sospechosos)
    {
        std::cout << "  " << s.meta.nombre << ": " << s.porcentaje << "% " << nombrePapel (s.papel) << " (" << s.nota << ") | " << s.sentencia << "\n";
        if (s.meta.nombre == "Beat") b = &s;
    }
    CHEQUEAR (b != nullptr && b->papel == Papel::culpable, "el beat es el culpable");
    CHEQUEAR (b != nullptr && b->datos.activa && b->datos.condicion == bus::condMientrasCanta && b->datos.db >= -6.0f,
              "la sentencia al beat va sólo mientras canta y de a poco");
    CHEQUEAR (b != nullptr && b->nota.contains ("en el beat"), "dice qué suele haber en esa banda del beat");

    // Un síntoma de la mezcla que para una pista común se corrige siempre: en el beat, sólo mientras canta.
    auto ch = Investigacion::analizar (w, Sintoma::barro, codigosPenales()[0]);
    const Sospechoso* bc = nullptr;
    for (auto& s : ch.sospechosos)
        if (s.meta.nombre == "Beat") bc = &s;
    if (bc != nullptr) std::cout << "  " << bc->sentencia << "\n";
    CHEQUEAR (bc != nullptr && bc->datos.activa && bc->datos.condicion == bus::condMientrasCanta,
              "barro en el beat: el recorte va sólo mientras canta");
}

/** Nivel (dB) de un seno de hz después del motor de EQ, relativo a la entrada. */
static float medirSeno (const eq::Ajustes& a, float hz, float amplitud = 0.1f)
{
    constexpr double sr = 48000.0;
    eq::Motor m;
    m.preparar (sr, 1);
    juce::AudioBuffer<float> b (1, 512);
    double eIn = 0, eOut = 0;
    double fase = 0;
    for (int bloque = 0; bloque < 200; ++bloque)
    {
        auto* d = b.getWritePointer (0);
        for (int i = 0; i < 512; ++i)
        {
            d[i] = amplitud * (float) std::sin (fase);
            fase += juce::MathConstants<double>::twoPi * hz / sr;
        }
        double ei = 0;
        for (int i = 0; i < 512; ++i) ei += (double) d[i] * d[i];
        m.procesar (b, a);
        if (bloque >= 100) // después de que se asiente el suavizado
        {
            eIn += ei;
            for (int i = 0; i < 512; ++i) eOut += (double) d[i] * d[i];
        }
    }
    return aDb (eOut) - aDb (eIn);
}

static void pruebaEcualizador()
{
    std::cout << "EQ con personalidades\n";
    eq::Ajustes plano;
    CHEQUEAR (std::abs (medirSeno (plano, 1000.0f)) < 0.01f, "con todo en cero no toca nada");

    eq::Ajustes c;
    c.personalidad = eq::consola;
    c.con.maHz = 4200.0f;
    c.con.maDb = -3.0f;
    c.con.maQ = 2.0f;
    const float en = medirSeno (c, 4200.0f), lejos = medirSeno (c, 500.0f);
    CHEQUEAR (std::abs (en + 3.0f) < 0.3f, "Consola: −3 dB en 4,2 kHz (" + textoDb (en, 2) + ")");
    CHEQUEAR (std::abs (lejos) < 0.2f, "Consola: 500 Hz no se toca (" + textoDb (lejos, 2) + ")");
    CHEQUEAR (eq::qProporcional (1.0f, 12.0f) > eq::qProporcional (1.0f, 2.0f), "Q proporcional: se angosta cuanto más se mueve");

    c = {};
    c.personalidad = eq::consola;
    c.con.pasaAltosHz = 100.0f;
    CHEQUEAR (medirSeno (c, 30.0f) < -15.0f && std::abs (medirSeno (c, 1000.0f)) < 0.1f, "Consola: pasa altos");

    eq::Ajustes l;
    l.lam.gravesPaso = 2; // 60 Hz
    l.lam.realce = 10.0f;
    l.lam.atenuar = 10.0f;
    const auto fl = eq::armarFiltros (l, 48000.0);
    const float abajo = eq::respuestaDb (fl, 48000.0, 30.0f), pozo = eq::respuestaDb (fl, 48000.0, 250.0f);
    std::cout << "  Lámpara realce+atenuar: 30 Hz " << textoDb (abajo) << ", 250 Hz " << textoDb (pozo) << "\n";
    CHEQUEAR (abajo > 2.0f && pozo < -1.0f, "Lámpara: realce y atenuar a la vez dejan un pozo arriba");

    l = {};
    l.lam.airePaso = 4; // 10 kHz
    l.lam.aire = 5.0f;
    CHEQUEAR (std::abs (medirSeno (l, 10000.0f) - 5.0f) < 0.3f, "Lámpara: aire +5 en 10 kHz");

    // Saturación: las señales bajas pasan igual, las altas se comprimen, sin continua.
    l = {};
    l.lam.calor = 10.0f;
    CHEQUEAR (std::abs (medirSeno (l, 1000.0f, 0.003f)) < 0.1f, "Lámpara: con calor, lo bajo pasa igual");
    CHEQUEAR (medirSeno (l, 1000.0f, 0.9f) < -1.0f, "Lámpara: con calor, lo fuerte se redondea");
    c = {};
    c.personalidad = eq::consola;
    c.con.mordida = 10.0f;
    CHEQUEAR (medirSeno (c, 1000.0f, 0.9f) < -1.0f, "Consola: la mordida comprime lo fuerte");

    // La sentencia del Detective se aplica sobre los ajustes.
    eq::Propuesta p;
    p.activa = true;
    p.personalidad = eq::consola;
    p.movimientos.push_back ({ eq::conMediosAgudos, 4200.0f, -3.0f, 2.0f });
    const auto aplicado = eq::aplicar (eq::Ajustes {}, p);
    CHEQUEAR (aplicado.personalidad == eq::consola && aplicado.con.maDb == -3.0f && aplicado.con.maHz == 4200.0f,
              "la sentencia carga el EQ: " + p.describir());
    eq::Propuesta pl;
    pl.activa = true;
    pl.personalidad = eq::lampara;
    pl.movimientos.push_back ({ eq::lamMedios, 2900.0f, 2.0f, 0.7f });
    const auto al = eq::aplicar (eq::Ajustes {}, pl);
    CHEQUEAR (eq::pasosMediosLampara()[(size_t) al.lam.mediosPaso] == 3000.0f, "Lámpara: la frecuencia cae en el paso más cercano");

    // Comisaría: el Detective dicta, la Víctima lee.
    auto com = bus::Comisaria::obtener();
    uint32_t seq = 0;
    bool cambio = false;
    com->leerEq (seq, cambio);
    com->escribirEq (p);
    const auto leida = com->leerEq (seq, cambio);
    CHEQUEAR (cambio && leida.activa && leida.movimientos.size() == 1 && leida.movimientos[0].hz == 4200.0f, "la sentencia de EQ viaja por la comisaría");
    com->escribirEq ({});

    // Propuestas del Detective para la voz
    const auto chillido = Investigacion::propuestaParaLaVoz (Sintoma::chillido, 40.0f, 4200.0f, -3.0f);
    CHEQUEAR (chillido.activa && chillido.personalidad == eq::consola, "chillido de la voz: " + chillido.describir());
    const auto tapa = Investigacion::propuestaParaLaVoz (Sintoma::tapaLaVoz, 35.0f, 3000.0f, 0.0f);
    CHEQUEAR (tapa.activa && tapa.personalidad == eq::lampara && tapa.movimientos.size() == 2, "tapa la voz: " + tapa.describir());
    std::vector<float> esp ((size_t) bus::kBins, -60.0f);
    esp[(size_t) binDe (4200.0, 48000.0)] = -20.0f;
    const float pico = Investigacion::picoEnBanda (esp, 48000.0, 2000.0f, 5000.0f, -4.0f);
    CHEQUEAR (std::abs (pico / 4200.0f - 1.0f) < 0.07f, T ("encuentra dónde sobresale (") + textoHz (pico) + ")");
}

static void pruebaCodigoPenal()
{
    std::cout << "Codigo penal dictado por el Detective\n";
    auto com = bus::Comisaria::obtener();
    uint32_t seq = 0;
    bool cambio = false;
    com->leerCodigo (seq, cambio);
    com->dictarCodigo (3);
    const int g = com->leerCodigo (seq, cambio);
    CHEQUEAR (cambio && g == 3, "el género del master viaja por la comisaría");
    CHEQUEAR (com->hayCodigoDictado(), "con el Detective latiendo, el código está dictado");
    com->leerCodigo (seq, cambio);
    CHEQUEAR (! cambio, "sin cambios no se vuelve a avisar");
    com->dictarCodigo (0);
}

/** Nivel de salida (dB) de un seno de 1 kHz con amplitud dada, después de un proceso. */
template <typename Fn>
static float salidaDb (float amplitud, Fn&& procesar, int bloques = 200, double hz = 1000.0)
{
    juce::AudioBuffer<float> b (2, 512);
    double fase = 0, e = 0;
    float pico = 0;
    for (int k = 0; k < bloques; ++k)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float x = amplitud * (float) std::sin (fase);
            fase += juce::MathConstants<double>::twoPi * hz / 48000.0;
            b.setSample (0, i, x);
            b.setSample (1, i, x);
        }
        procesar (b);
        if (k >= bloques / 2)
            for (int i = 0; i < 512; ++i)
            {
                e += (double) b.getSample (0, i) * b.getSample (0, i);
                pico = std::max (pico, std::abs (b.getSample (0, i)));
            }
    }
    (void) pico;
    return aDb (e / (512.0 * bloques / 2)) + 3.0103f; // dB de pico equivalente de un seno
}

static void pruebaCadena()
{
    std::cout << "Cadena: compresor, saturación, limitador y EQ nuevos\n";
    for (int modelo = 0; modelo < cadena::cantidadModelos; ++modelo)
    {
        cadena::Compresor c;
        c.preparar (48000.0, 2);
        cadena::Ajustes::Compresor a;
        a.encendido = true;
        a.modelo = modelo;
        a.umbralDb = -20;
        a.ratio = 4;
        const float bajo = salidaDb (0.01f, [&] (auto& b) { c.procesar (b, a); });
        const float alto = salidaDb (0.5f, [&] (auto& b) { c.procesar (b, a); });
        std::cout << "  " << cadena::nombreModelo (modelo) << ": −40 dB → " << textoDb (bajo) << ", −6 dB → " << textoDb (alto) << "\n";
        CHEQUEAR (std::abs (bajo + 40.0f) < 0.5f && alto < -9.0f, "compresor " + cadena::nombreModelo (modelo) + ": abajo del umbral no toca, arriba aprieta");
    }
    {
        // Foco en presencia: un seno de 1 kHz (cuerpo/medios) no se toca aunque sea fuerte.
        cadena::Compresor c;
        c.preparar (48000.0, 2);
        cadena::Ajustes::Compresor a;
        a.encendido = true;
        a.foco = cadena::focoPresencia;
        a.umbralDb = -30;
        a.ratio = 8;
        const float fuera = salidaDb (0.5f, [&] (auto& b) { c.procesar (b, a); });
        CHEQUEAR (std::abs (fuera + 6.02f) < 1.5f, "compresor con foco en presencia no toca 1 kHz (" + textoDb (fuera) + ")");
    }
    for (int car = 0; car < cadena::cantidadCaracteres; ++car)
    {
        if (car == cadena::excitador)
            continue; // se prueba aparte: sólo toca los agudos
        cadena::Saturador s;
        s.preparar (48000.0, 2);
        cadena::Ajustes::Saturacion a;
        a.encendido = true;
        a.caracter = car;
        a.drive = 8;
        const float bajo = salidaDb (0.003f, [&] (auto& b) { s.procesar (b, a); });
        const float alto = salidaDb (0.9f, [&] (auto& b) { s.procesar (b, a); });
        CHEQUEAR (std::abs (bajo - aDb (0.003 * 0.003)) / 2.0f < 0.6f && alto < -2.0f,
                  "saturación " + cadena::nombreCaracter (car) + ": lo bajo pasa, lo fuerte se redondea");
    }
    for (int tipo = 0; tipo < cadena::cantidadTiposLim; ++tipo)
    {
        cadena::Limitador l;
        l.preparar (48000.0, 2);
        cadena::Ajustes::Limitador a;
        a.encendido = true;
        a.tipo = tipo;
        a.techoDb = -3;
        a.entradaDb = 6;
        float pico = 0;
        salidaDb (0.9f, [&] (auto& b) { l.procesar (b, a); pico = std::max (pico, b.getMagnitude (0, b.getNumSamples())); });
        CHEQUEAR (pico <= desdeDbAGanancia (-3.0f) + 1.0e-4f, "limitador " + cadena::nombreTipoLimitador (tipo) + ": nunca pasa el techo (" + textoDb (aDb (pico * pico)) + ")");
    }

    {
        // Excitador: los graves pasan igual, los agudos ganan brillo.
        cadena::Saturador s;
        s.preparar (48000.0, 2);
        cadena::Ajustes::Saturacion a;
        a.encendido = true;
        a.caracter = cadena::excitador;
        a.drive = 6;
        const float graves = salidaDb (0.1f, [&] (auto& b) { s.procesar (b, a); }, 200, 200.0);
        s.reiniciar();
        const float agudos = salidaDb (0.1f, [&] (auto& b) { s.procesar (b, a); }, 200, 8000.0);
        std::cout << "  Excitador: 200 Hz " << textoDb (graves + 20.0f) << ", 8 kHz " << textoDb (agudos + 20.0f) << "\n";
        CHEQUEAR (std::abs (graves + 20.0f) < 0.3f && agudos + 20.0f > 1.5f, "Excitador: no toca los graves y suma brillo arriba");
    }

    // EQ Clase A: medios anchos en pasos, hierro que satura lo fuerte, pasa altos.
    {
        eq::Ajustes ca;
        ca.personalidad = eq::claseA;
        ca.ca.mediosPaso = 2; // 1,6 kHz
        ca.ca.mediosDb = 6.0f;
        const float en = medirSeno (ca, 1600.0f), media = medirSeno (ca, 800.0f);
        std::cout << "  Clase A: +6 en 1,6k → " << textoDb (en) << " (una octava abajo: " << textoDb (media) << ")\n";
        CHEQUEAR (std::abs (en - 6.0f) < 0.4f && media > 1.5f && media < 5.0f, "Clase A: medios anchos en el paso elegido");
        ca.ca.mediosDb = 0;
        ca.ca.pasaAltosPaso = 2; // 80 Hz
        CHEQUEAR (medirSeno (ca, 30.0f) < -12.0f && std::abs (medirSeno (ca, 1000.0f)) < 0.2f, "Clase A: pasa altos");
        ca.ca.pasaAltosPaso = 0;
        ca.ca.hierro = 8.0f;
        CHEQUEAR (std::abs (medirSeno (ca, 1000.0f, 0.003f)) < 0.1f && medirSeno (ca, 1000.0f, 0.9f) < -1.0f, "Clase A: el hierro sólo redondea lo fuerte");
    }
    // EQ Aire: estante muy ancho; a 20 kHz el aire ya se siente en 10 kHz.
    {
        eq::Ajustes ai;
        ai.personalidad = eq::aire;
        ai.ai.airePaso = 3; // 20 kHz
        ai.ai.aireDb = 10.0f;
        const float a10 = medirSeno (ai, 10000.0f), a1 = medirSeno (ai, 1000.0f);
        std::cout << "  Aire +10 (20k): 1 kHz " << textoDb (a1) << ", 10 kHz " << textoDb (a10) << "\n";
        CHEQUEAR (a10 > 2.0f && a1 < 1.0f, "Aire: el estante ancho sube arriba sin tocar los medios");
        ai.ai.aireDb = 0;
        ai.ai.db[2] = 4.0f; // 160 Hz
        CHEQUEAR (std::abs (medirSeno (ai, 160.0f) - 4.0f) < 0.4f && medirSeno (ai, 80.0f) > 1.5f, "Aire: bandas anchas");
    }

    // EQ gráfico y digital
    eq::Ajustes g;
    g.personalidad = eq::grafico;
    g.gra.db[5] = 6.0f; // 1 kHz
    CHEQUEAR (std::abs (medirSeno (g, 1000.0f) - 6.0f) < 0.3f && std::abs (medirSeno (g, 100.0f)) < 0.5f, "Gráfico: +6 en la banda de 1 kHz");
    eq::Ajustes d;
    d.personalidad = eq::digital;
    d.dig.c[1] = { 3000.0f, -8.0f, 8.0f };
    CHEQUEAR (std::abs (medirSeno (d, 3000.0f) + 8.0f) < 0.3f && std::abs (medirSeno (d, 2000.0f)) < 0.6f, "Digital: campana angosta de −8 en 3 kHz");

    // EQ dinámico: sólo actúa cuando la banda se pasa del umbral.
    eq::Ajustes din;
    din.personalidad = eq::dinamico;
    din.din.b[1] = { 1000.0f, 2.0f, -30.0f, -10.0f };
    const float suave = medirSeno (din, 1000.0f, 0.005f), fuerte = medirSeno (din, 1000.0f, 0.5f);
    CHEQUEAR (std::abs (suave) < 0.3f && fuerte < -6.0f, "Dinámico: baja sólo cuando se pasa (" + textoDb (suave) + " / " + textoDb (fuerte) + ")");

    // Orden
    const auto o = cadena::ordenDesdeTexto ("3102");
    CHEQUEAR (o[0] == 3 && o[3] == 2 && cadena::desempacar (cadena::empacar (o)) == o && cadena::ordenDesdeTexto ("11") == cadena::ordenPorDefecto(),
              "el orden de la cadena se guarda y se lee");
}

static void pruebaDinamica()
{
    std::cout << "Dinámica por banda\n";
    constexpr double sr = 48000.0;
    auto medir = [&] (bool aplastada)
    {
        Dinamica d;
        d.preparar (sr);
        juce::Random r (3);
        std::vector<float> x ((size_t) sr * 12);
        double fase = 0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            // Frases de 0,5 s con un nivel distinto cada una (voz que salta) o siempre igual (aplastada).
            const int frase = (int) (i / (size_t) (sr * 0.5));
            const float nivel = aplastada ? 0.25f : 0.25f * std::pow (10.0f, -(float) ((frase * 7) % 5) * 7.0f / 20.0f);
            fase += juce::MathConstants<double>::twoPi * 180.0 / sr;
            float v = 0;
            for (int h = 1; h <= 30; ++h)
                v += (float) std::sin (fase * h) / (float) h;
            x[i] = nivel * (0.6f * v + 0.05f * (r.nextFloat() - 0.5f));
        }
        for (size_t i = 0; i < x.size(); i += 512)
        {
            d.procesar (x.data() + i, (int) std::min<size_t> (512, x.size() - i));
            d.recoger();
        }
        return d.informe (codigosPenales()[0]);
    };
    const auto plana = medir (true), salta = medir (false);
    std::cout << "  " << plana.texto << "\n  " << salta.texto << "\n";
    CHEQUEAR (plana.segundosVoz > 8.0, "mide sólo mientras canta (" + juce::String (plana.segundosVoz, 1) + " s)");
    CHEQUEAR (plana.banda[1].estado == Dinamica::Estado::aplastada, "una voz sin movimiento sale aplastada");
    CHEQUEAR (salta.banda[1].estado == Dinamica::Estado::salta, "una voz que salta 28 dB pide compresión");

    const auto pSalta = Dinamica::proponer (salta, {});
    CHEQUEAR (pSalta.lista && pSalta.ajustes.comp.encendido && pSalta.ajustes.comp.ratio >= 2.0f && pSalta.ajustes.lim.encendido,
              T ("propuesta para la que salta: ") + pSalta.texto);
    const auto pPlana = Dinamica::proponer (plana, {});
    CHEQUEAR (pPlana.lista && ! pPlana.ajustes.comp.encendido && ! pPlana.ajustes.sat.encendido, T ("propuesta para la aplastada: ") + pPlana.texto);
}

/** Un Gumroad de mentira, para no depender de internet ni de una clave real. */
struct GumroadFalso
{
    int usos = 0, consultas = 0;
    bool existe = true, sinRed = false;
    juce::String compra = R"("refunded":false,"chargebacked":false,"disputed":false,"dispute_won":false)";

    Licencia::Respuesta operator() (const juce::String&, bool contar)
    {
        ++consultas;
        if (sinRed)
            return {};
        if (! existe)
            return { 404, R"({"success":false,"message":"That license does not exist for the provided product."})" };
        if (contar)
            ++usos;
        return { 200, "{\"success\":true,\"uses\":" + juce::String (usos) + ",\"purchase\":{" + compra + "}}" };
    }
};

static void pruebaLicencia()
{
    using R = Licencia::Resultado;
    std::cout << "Licencia\n";
    const auto carpeta = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("culpable-licencia", {});
    Licencia::usarCarpeta (carpeta);
    {
        Licencia a, b; // dos plugins distintos
        GumroadFalso g;
        auto consulta = [&g] (const juce::String& c, bool contar) { return g (c, contar); };
        CHEQUEAR (! a.activa(), "sin archivo no está activa");
        CHEQUEAR (a.activar ("  ", consulta) == R::claveVacia && g.consultas == 0, "clave vacía: ni pregunta");

        g.existe = false;
        CHEQUEAR (a.activar ("MALA", consulta) == R::claveInvalida && ! a.activa(), "clave que no existe");
        g.existe = true;
        g.sinRed = true;
        CHEQUEAR (a.activar ("AAAA-BBBB", consulta) == R::sinConexion && ! a.activa(), "sin internet avisa y no activa");
        g.sinRed = false;
        CHEQUEAR (a.activar ("AAAA-BBBB", [] (const juce::String&, bool) { return Licencia::Respuesta { 502, "<html>" }; }) == R::errorServidor,
                  "respuesta rota del servidor");
        const auto limpia = g.compra;
        g.compra = R"("refunded":true)";
        CHEQUEAR (a.activar ("AAAA-BBBB", consulta) == R::reembolsada, "compra devuelta");
        g.compra = R"("disputed":true,"dispute_won":false)";
        CHEQUEAR (a.activar ("AAAA-BBBB", consulta) == R::reembolsada, "compra en disputa");
        g.compra = limpia;
        g.usos = 3;
        CHEQUEAR (a.activar ("AAAA-BBBB", consulta) == R::sinLugar && g.usos == 3, "cuarto equipo: no entra ni suma usos");
        g.usos = 2;
        CHEQUEAR (a.activar (" aaaa-bbbb\n", consulta) == R::activada && a.activa() && g.usos == 3, "tercer equipo: entra");

        const int antes = g.consultas;
        CHEQUEAR (a.activar ("AAAA-BBBB", consulta) == R::activada && g.consultas == antes, "reactivar en el mismo equipo no gasta otro lugar");
        juce::Thread::sleep (1100);
        b.revisar();
        CHEQUEAR (b.activa(), "el otro plugin se activa solo");
        Licencia c;
        CHEQUEAR (c.activa() && g.consultas == antes, "al volver a abrir sigue activa, sin internet");

        // El archivo copiado de otro equipo (la firma no coincide)
        const auto original = Licencia::archivo().loadFileAsString();
        auto v = juce::JSON::parse (original);
        v.getDynamicObject()->setProperty ("firma", juce::String::repeatedString ("0", 64));
        Licencia::archivo().replaceWithText (juce::JSON::toString (v));
        a.leerAhora();
        CHEQUEAR (! a.activa(), "un archivo copiado de otro equipo no sirve");
    }
    {
        // La consulta HTTP de verdad, contra un servidor local.
        juce::StreamingSocket escucha;
        CHEQUEAR (escucha.createListener (0, "127.0.0.1"), "servidor local");
        juce::String pedido;
        std::thread servidor ([&]
        {
            std::unique_ptr<juce::StreamingSocket> s (escucha.waitForNextConnection());
            if (s == nullptr) return;
            char buf[2048];
            while (! pedido.contains ("increment_uses_count=") && s->waitUntilReady (true, 3000) == 1)
            {
                const int n = s->read (buf, sizeof (buf), false);
                if (n <= 0) break;
                pedido << juce::String::fromUTF8 (buf, n);
            }
            const juce::String cuerpo = R"({"success":false,"message":"no"})";
            const auto r = "HTTP/1.1 404 Not Found\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
                         + juce::String (cuerpo.length()) + "\r\n\r\n" + cuerpo;
            s->write (r.toRawUTF8(), (int) r.getNumBytesAsUTF8());
        });
        Licencia l;
        const auto r = l.consultar ("http://127.0.0.1:" + juce::String (escucha.getBoundPort()) + "/v2/licenses/verify", "AAAA-BBBB", false);
        servidor.join();
        std::cout << "  pedido: " << pedido.fromLastOccurrenceOf ("\r\n", false, false) << "\n";
        CHEQUEAR (r.codigo == 404 && r.cuerpo.contains ("success"), "lee el cuerpo también cuando la clave no existe (404)");
        CHEQUEAR (pedido.startsWith ("POST ") && pedido.containsIgnoreCase ("application/x-www-form-urlencoded")
                      && pedido.contains ("license_key=AAAA-BBBB") && pedido.contains ("increment_uses_count=false")
                      && pedido.contains ("product_id=" + juce::String (Licencia::kProducto).replace ("=", "%3D")),
                  "manda producto, clave y contador como los espera Gumroad");
    }
    carpeta.deleteRecursively();
    Licencia::usarCarpeta ({});
}

int main()
{
    pruebaLicencia();
    pruebaEcualizador();
    pruebaCadena();
    pruebaDinamica();
    pruebaLetra();
    pruebaForense();
    pruebaComisariaYProyeccion();
    pruebaRetraso();
    pruebaMonoYLimitador();
    pruebaAbuso();
    pruebaBeat();
    pruebaCodigoPenal();
    std::cout << (fallas == 0 ? "\nTODO OK\n" : "\nHAY FALLAS: " + std::to_string (fallas) + "\n");
    return fallas == 0 ? 0 : 1;
}
