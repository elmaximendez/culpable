// Pruebas de la lógica de Culpable (sin DAW): letra, forense, proyección y comisaría.
#include "core/Cuadrador.h"
#include "detective/Investigacion.h"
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

int main()
{
    pruebaLetra();
    pruebaForense();
    pruebaComisariaYProyeccion();
    pruebaRetraso();
    pruebaMonoYLimitador();
    pruebaAbuso();
    pruebaBeat();
    std::cout << (fallas == 0 ? "\nTODO OK\n" : "\nHAY FALLAS: " + std::to_string (fallas) + "\n");
    return fallas == 0 ? 0 : 1;
}
