// Pruebas de la lógica de Culpable (sin DAW): letra, forense, proyección y comisaría.
#include "core/Cuadrador.h"
#include "detective/Investigacion.h"
#include "victima/Forense.h"
#include "victima/Fonetica.h"

#include <iostream>
#include <set>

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
        ca.procesar (a.data(), bloque, pos, true, [&] (int64_t p, const float* x) { c->escribirCuadro (lugarA, p, x); });
        cb.procesar (b.data(), bloque, pos, true, [&] (int64_t p, const float* x) { c->escribirCuadro (lugarB, p, x); });
        cc.procesar (cc_.data(), bloque, pos, true, [&] (int64_t p, const float* x) { c->escribirCuadro (lugarC, p, x); });
        cd.procesar (m.data(), bloque, pos, true, [&] (int64_t p, const float* x) { c->escribirCuadro (lugarDet, p, x); });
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


static void pruebaFonetica()
{
    std::cout << "Fonetica\n";
    auto f = Fonetica::transcribir (T ("Quiero que la gente baile, chico\nYo me llevo el sol\nI miss you so much tonight\nThe nation feels the picture knife"));
    auto clases = [&] (const char* palabra)
    {
        for (int w = 0; w < f.palabras.size(); ++w)
            if (f.palabras[w] == T (palabra))
                return f.resumen (w);
        return juce::String ("?");
    };
    // V vocal, N nasal, L líquida, S sibilante, A africada, F fricativa, O oclusiva
    CHEQUEAR (clases ("Quiero") == "OVLV", "quiero: qu muda la u (" + clases ("Quiero") + ")");
    CHEQUEAR (clases ("gente") == "FVNOV", "gente: g suave (" + clases ("gente") + ")");
    CHEQUEAR (clases ("chico") == "AVOV", "chico: ch africada (" + clases ("chico") + ")");
    CHEQUEAR (clases ("Yo") == "SV", "yo rioplatense: sibilante (" + clases ("Yo") + ")");
    CHEQUEAR (clases ("llevo") == "SVLV", "llevo: ll sibilante y v suave (" + clases ("llevo") + ")");
    CHEQUEAR (! f.palabraEnIngles[0] && f.palabraEnIngles[(size_t) f.palabras.indexOf ("miss")], "idioma por línea");
    CHEQUEAR (clases ("miss") == "NVS", "miss: ss una sola (" + clases ("miss") + ")");
    CHEQUEAR (clases ("nation") == "NVSVN", "nation: tion con sh (" + clases ("nation") + ")");
    CHEQUEAR (clases ("tonight") == "OVNVO", "tonight: gh mudo (" + clases ("tonight") + ")");
    CHEQUEAR (clases ("knife") == "NVF", "knife: k muda y e final muda (" + clases ("knife") + ")");
    CHEQUEAR (clases ("picture") == "OVOAVL", "picture: ture con ch (" + clases ("picture") + ")");
    CHEQUEAR (clases ("The") == "FV", "the: th fricativa (" + clases ("The") + ")");
}

/** Canta sintéticamente la letra fono por fono y anota dónde quedó cada uno. */
struct TomaCantada
{
    Segmento seg;
    std::vector<std::pair<int64_t, int64_t>> verdad; // por fono de la Fonetica; (-1,-1) si no se cantó
};

static TomaCantada cantar (const Fonetica& f, double sr, int primeraLinea, const std::set<int>& fonosComidos)
{
    TomaCantada t;
    t.seg.inicio = (int64_t) (sr * 2.0);
    t.verdad.assign (f.fonos.size(), { -1, -1 });
    juce::Random r (5);
    juce::IIRFilter hp1, hp2, bp;
    hp1.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 5000.0));
    hp2.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 5000.0));
    bp.setCoefficients (juce::IIRCoefficients::makeBandPass (sr, 3000.0, 0.4));
    double fase = 0, f0 = 200.0;
    auto& x = t.seg.muestras;
    auto silencio = [&] (double seg) { for (int i = 0; i < (int) (seg * sr); ++i) x.push_back (0.0003f * (r.nextFloat() - 0.5f)); };
    auto sonora = [&] (double seg, int armonicos, float amp)
    {
        const int n = (int) (seg * sr);
        for (int i = 0; i < n; ++i)
        {
            fase += f0 / sr;
            float v = 0;
            for (int h = 1; h <= armonicos; ++h)
                v += (float) std::sin (juce::MathConstants<double>::twoPi * fase * h) / (float) h;
            const float env = std::min (1.0f, std::min ((float) i, (float) (n - i)) / (float) (0.004 * sr));
            x.push_back (amp * env * v);
        }
    };
    auto ruidoAgudo = [&] (double seg, float amp, bool ataqueSeco)
    {
        const int n = (int) (seg * sr);
        for (int i = 0; i < n; ++i)
        {
            const float env = ataqueSeco ? std::min (1.0f, (float) (n - i) / (float) (0.01 * sr))
                                         : std::sin (juce::MathConstants<float>::pi * (float) i / (float) n);
            x.push_back (amp * env * hp2.processSingleSampleRaw (hp1.processSingleSampleRaw (r.nextFloat() * 2.0f - 1.0f)));
        }
    };

    silencio (1.0);
    int palabraAnterior = -1, lineaAnterior = -1;
    for (size_t k = 0; k < f.fonos.size(); ++k)
    {
        const auto& fo = f.fonos[k];
        const int linea = f.lineaDePalabra[(size_t) fo.palabra];
        if (linea < primeraLinea)
            continue;
        if (lineaAnterior >= 0 && linea != lineaAnterior)
        {
            silencio (0.5);
            f0 = f0 > 210 ? 180.0 : 230.0;
        }
        else if (palabraAnterior >= 0 && fo.palabra != palabraAnterior && fo.palabra % 3 == 0)
            silencio (0.15);
        lineaAnterior = linea;
        palabraAnterior = fo.palabra;
        if (fonosComidos.count ((int) k))
            continue;

        const auto inicio = t.seg.inicio + (int64_t) x.size();
        switch (fo.clase)
        {
            case ClaseFono::vocal:     sonora (0.22 + 0.02 * (double) (k % 5), 20, 0.25f); break;
            case ClaseFono::nasal:     sonora (0.08, 4, 0.12f); break;
            case ClaseFono::liquida:   sonora (0.06, 8, 0.15f); break;
            case ClaseFono::sibilante: ruidoAgudo (0.13, 0.6f, false); break;
            case ClaseFono::africada:  silencio (0.035); ruidoAgudo (0.09, 0.6f, true); break;
            case ClaseFono::oclusiva:
                silencio (0.045);
                for (int i = 0; i < (int) (0.004 * sr); ++i) x.push_back (0.4f * (r.nextFloat() * 2.0f - 1.0f));
                break;
            case ClaseFono::fricativa:
                for (int i = 0; i < (int) (0.09 * sr); ++i) x.push_back (0.08f * bp.processSingleSampleRaw (r.nextFloat() * 2.0f - 1.0f));
                break;
            case ClaseFono::cantidad: break;
        }
        t.verdad[k] = { inicio, t.seg.inicio + (int64_t) x.size() };
    }
    silencio (1.0);
    return t;
}

static void pruebaAlineacion()
{
    std::cout << "Alineacion fono por fono\n";
    const double sr = 48000.0;
    // La primera línea está en la letra pero no se canta (la toma empieza en la estrofa).
    const auto texto = T ("Esta línea no la canto\nSiempre te extraño cuando sale el sol\nY si te vas no sé qué hacer\nI miss you so much tonight");
    const auto f = Fonetica::transcribir (texto);

    // El cantante se come la s final de "vas".
    std::set<int> comidos;
    for (size_t k = 0; k < f.fonos.size(); ++k)
        if (f.palabras[f.fonos[k].palabra] == "vas" && f.fonos[k].clase == ClaseFono::sibilante)
            comidos.insert ((int) k);
    const auto toma = cantar (f, sr, 1, comidos);

    std::vector<Segmento> tramos { toma.seg };
    const auto res = Forense::analizar (tramos, sr, codigosPenales()[0], std::nullopt, texto);
    CHEQUEAR (res.alineacionFonetica, "usa la alineación fono por fono");
    CHEQUEAR (res.lineasSinCantar == 1, "se da cuenta de que la primera línea no se cantó (" + juce::String (res.lineasSinCantar) + ")");

    // Palabras: dónde empieza cada una.
    std::vector<double> errores;
    int noCantadasBien = 0;
    for (int w = 0; w < f.palabras.size(); ++w)
    {
        int64_t verdad = -1;
        for (size_t k = 0; k < f.fonos.size(); ++k)
            if (f.fonos[k].palabra == w && toma.verdad[k].first >= 0)
            {
                verdad = toma.verdad[k].first;
                break;
            }
        const auto medido = w < (int) res.palabras.size() ? res.palabras[(size_t) w].first : -1;
        if (verdad < 0)
            noCantadasBien += medido < 0 ? 1 : 0;
        else if (medido >= 0)
        {
            errores.push_back (std::abs ((double) (medido - verdad)) * 1000.0 / sr);
            if (errores.back() > 40.0)
                std::cout << "  (" << f.palabras[w] << ": " << juce::String ((double) (medido - verdad) * 1000.0 / sr, 0) << " ms)\n";
        }
        else
            errores.push_back (1000.0);
    }
    std::sort (errores.begin(), errores.end());
    const double mediana = errores.empty() ? 1000.0 : errores[errores.size() / 2];
    const double p90 = errores.empty() ? 1000.0 : errores[(size_t) (0.9 * (double) (errores.size() - 1))];
    CHEQUEAR (noCantadasBien == 5, "las 5 palabras de la línea que no se cantó quedan sin tiempo");
    CHEQUEAR (mediana < 25.0 && p90 < 80.0, "comienzo de cada palabra: mediana " + juce::String (mediana, 1) + " ms, 90% " + juce::String (p90, 1) + " ms");

    // Cada ese encontrada, con su palabra.
    int eses = 0, bien = 0;
    juce::StringArray detalle;
    for (auto& e : res.evidencias)
    {
        if (e.tipo == TipoEvidencia::aspereza)
            continue;
        ++eses;
        const auto centro = (e.inicio + e.fin) / 2;
        juce::String esperada;
        for (size_t k = 0; k < f.fonos.size(); ++k)
            if (toma.verdad[k].first >= 0 && centro >= toma.verdad[k].first - 400 && centro < toma.verdad[k].second + 400)
                esperada = f.palabras[f.fonos[k].palabra];
        bien += e.palabra == esperada ? 1 : 0;
        detalle.add (e.palabra + "/" + e.letraConsonante + (e.tipo == TipoEvidencia::dura ? "!" : ""));
    }
    std::cout << "  eses: " << detalle.joinIntoString (" ") << "\n";
    CHEQUEAR (eses >= 8 && bien >= eses * 9 / 10, juce::String (bien) + " de " + juce::String (eses) + " eses con la palabra correcta");

    bool vasSinEse = true, chEsDura = false;
    for (auto& e : res.evidencias)
    {
        if (e.palabra == "vas") vasSinEse = false;
        if (e.letraConsonante == "x" || e.letraConsonante == "t") chEsDura = chEsDura || e.tipo == TipoEvidencia::dura;
    }
    CHEQUEAR (vasSinEse, "la s que se comió en \"vas\" no aparece");

    // Con una letra que no tiene nada que ver, vuelve a la alineación de v1 sin inventar.
    const auto otra = Forense::analizar (tramos, sr, codigosPenales()[0], std::nullopt, T ("la la la la la la la la"));
    CHEQUEAR (! otra.alineacionFonetica, "con una letra que no corresponde no usa la alineación fono por fono");
}

int main()
{
    pruebaLetra();
    pruebaFonetica();
    pruebaAlineacion();
    pruebaForense();
    pruebaComisariaYProyeccion();
    std::cout << (fallas == 0 ? "\nTODO OK\n" : "\nHAY FALLAS: " + std::to_string (fallas) + "\n");
    return fallas == 0 ? 0 : 1;
}
