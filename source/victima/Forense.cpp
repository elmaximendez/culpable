#include "Forense.h"

#include "../core/Cuadrador.h"

#include <set>

namespace culpable
{

namespace
{
constexpr int kOrden = 10;
constexpr int kN = 1 << kOrden; // 1024
constexpr int kHop = 256;

struct CuadroVoz
{
    int64_t centro = 0;
    float totalDb = -120, cuerpoDb = -120, sibDb = -120, asperoDb = -120;
    float sibHz = 0, asperoHz = 0;
    float sonoridad = 0;
};

/** Qué tan periódico es un cuadro: el pico de la autocorrelación normalizada en el rango
    de alturas de una voz (corregida por la autocorrelación de la ventana, como Boersma). */
class Sonoridad
{
public:
    Sonoridad (double sr, const std::vector<float>& ventana)
        : fft (kOrden + 1), trabajo ((size_t) kN * 4, 0.0f)
    {
        lagMin = std::max (2, (int) (sr / 600.0));
        lagMax = std::min ((int) (sr / 70.0), (int) (kN * 0.6));
        std::fill (trabajo.begin(), trabajo.end(), 0.0f);
        std::copy (ventana.begin(), ventana.end(), trabajo.begin());
        autocorrelar();
        deVentana.assign (trabajo.begin(), trabajo.begin() + lagMax + 1);
    }

    /** x: el cuadro ya multiplicado por la ventana (kN muestras). */
    float medir (const float* x)
    {
        std::fill (trabajo.begin(), trabajo.end(), 0.0f);
        std::copy (x, x + kN, trabajo.begin());
        autocorrelar();
        const float r0 = trabajo[0];
        if (r0 <= 1.0e-12f)
            return 0.0f;
        float mejor = 0.0f;
        for (int lag = lagMin; lag <= lagMax; ++lag)
        {
            const float w = deVentana[(size_t) lag] / deVentana[0];
            if (w < 0.1f)
                break;
            const float v = trabajo[(size_t) lag] / r0 / w;
            // pico local
            if (v > mejor && trabajo[(size_t) lag] >= trabajo[(size_t) lag - 1] && trabajo[(size_t) lag] >= trabajo[(size_t) lag + 1])
                mejor = v;
        }
        return juce::jlimit (0.0f, 1.0f, mejor);
    }

private:
    void autocorrelar()
    {
        fft.performRealOnlyForwardTransform (trabajo.data(), true);
        const int bins = kN + 1; // de una FFT de 2·kN
        for (int k = 0; k < bins; ++k)
        {
            const float re = trabajo[(size_t) (2 * k)], im = trabajo[(size_t) (2 * k + 1)];
            trabajo[(size_t) (2 * k)] = re * re + im * im;
            trabajo[(size_t) (2 * k + 1)] = 0.0f;
        }
        fft.performRealOnlyInverseTransform (trabajo.data());
    }

    juce::dsp::FFT fft;
    std::vector<float> trabajo, deVentana;
    int lagMin = 2, lagMax = 600;
};

float percentil (std::vector<float> v, float p)
{
    if (v.empty())
        return -120.0f;
    const auto k = (size_t) juce::jlimit (0, (int) v.size() - 1, (int) std::lround (p * (float) (v.size() - 1)));
    std::nth_element (v.begin(), v.begin() + (long) k, v.end());
    return v[k];
}

std::vector<int16_t> recortar (const Segmento& s, int64_t desde, int64_t hasta)
{
    desde = std::max (desde, s.inicio);
    hasta = std::min (hasta, s.inicio + (int64_t) s.muestras.size());
    std::vector<int16_t> r;
    if (hasta <= desde)
        return r;
    r.reserve ((size_t) (hasta - desde));
    for (auto p = desde; p < hasta; ++p)
        r.push_back ((int16_t) juce::jlimit (-32767, 32767, (int) std::lround (s.muestras[(size_t) (p - s.inicio)] * 32767.0f)));
    return r;
}

/** Agrupa índices marcados en corridas, tolerando huecos cortos. */
std::vector<std::pair<int, int>> corridas (const std::vector<bool>& marca, int hueco)
{
    std::vector<std::pair<int, int>> r;
    int i = 0;
    const int n = (int) marca.size();
    while (i < n)
    {
        if (! marca[(size_t) i]) { ++i; continue; }
        int fin = i, j = i + 1, sinMarca = 0;
        while (j < n)
        {
            if (marca[(size_t) j]) { fin = j; sinMarca = 0; }
            else if (++sinMarca > hueco) break;
            ++j;
        }
        r.emplace_back (i, fin);
        i = fin + 1;
    }
    return r;
}
} // namespace

int8_t Forense::nivelBloque (const float* x, int n)
{
    double s = 0;
    for (int i = 0; i < n; ++i)
        s += (double) x[i] * x[i];
    const float db = aDb (s / std::max (1, n));
    return (int8_t) juce::jlimit (-100, 0, (int) std::lround (db));
}

void Forense::dictarSugerencia (Evidencia& e, const CodigoPenal& codigo)
{
    const float tol = e.tipo == TipoEvidencia::suave ? codigo.tolSuaveDb
                    : e.tipo == TipoEvidencia::dura ? codigo.tolDuraDb
                    : e.tipo == TipoEvidencia::aspereza ? codigo.tolAsperezaDb
                                                        : codigo.tolRespiracionDb;
    e.peligroDb = e.nivelRelDb - tol;
    float corte = -std::max (0.0f, e.peligroDb);
    corte = Constitucion::limitar (corte, e.nivelRelDb, (int) e.tipo);
    e.sugeridaDb = std::round (corte * 2.0f) / 2.0f;
}

ResultadoForense Forense::analizar (const std::vector<Segmento>& tramos, double sr, const CodigoPenal& codigo,
                                    const std::optional<PerfilVoz>& previo, const juce::String& textoLetra)
{
    ResultadoForense res;
    if (previo)
        res.perfil = *previo;

    const float essPrevio = previo ? previo->essHz : 6500.0f;
    const float sibLo = juce::jlimit (3500.0f, 7000.0f, essPrevio * 0.62f);
    const float sibHi = (float) std::min (sr * 0.45, (double) std::max (11000.0f, essPrevio * 1.9f));

    juce::dsp::FFT fft (kOrden);
    std::vector<float> ventana ((size_t) kN), trabajo ((size_t) kN * 2);
    for (int i = 0; i < kN; ++i)
        ventana[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) kN);

    auto bin = [&] (double hz) { return juce::jlimit (1, kN / 2, (int) std::lround (hz * kN / sr)); };
    const int bTot0 = bin (80), bTot1 = bin (16000);
    const int bCue0 = bin (200), bCue1 = bin (3000);
    const int bAsp0 = bin (2000), bAsp1 = bin (5000);
    const int bSib0 = bin (sibLo), bSib1 = bin (sibHi);
    const int bOct0 = bin (3000), bOct1 = bin (14000);

    std::vector<CuadroVoz> cuadros;
    std::vector<int> tramoDeCuadro;
    Sonoridad sonoridad (sr, ventana);
    std::vector<float> enVentana ((size_t) kN);

    for (size_t t = 0; t < tramos.size(); ++t)
    {
        const auto& s = tramos[t];
        const int n = (int) s.muestras.size();

        // Huella por bloque absoluto de 256 muestras
        TramoHuella h;
        const int64_t primerBloque = (s.inicio + TramoHuella::kBloque - 1) / TramoHuella::kBloque;
        h.primerBloque = primerBloque;
        for (int64_t b = primerBloque; (b + 1) * TramoHuella::kBloque <= s.inicio + n; ++b)
            h.db.push_back (nivelBloque (s.muestras.data() + (b * TramoHuella::kBloque - s.inicio), TramoHuella::kBloque));
        if (! h.db.empty())
            res.huella.push_back (std::move (h));

        for (int a = 0; a + kN <= n; a += kHop)
        {
            for (int i = 0; i < kN; ++i)
                enVentana[(size_t) i] = trabajo[(size_t) i] = s.muestras[(size_t) (a + i)] * ventana[(size_t) i];
            std::fill (trabajo.begin() + kN, trabajo.end(), 0.0f);
            fft.performFrequencyOnlyForwardTransform (trabajo.data(), true);

            CuadroVoz c;
            c.centro = s.inicio + a + kN / 2;
            c.sonoridad = sonoridad.medir (enVentana.data());
            double tot = 0, cue = 0, asp = 0, sib = 0, sibPeso = 0, aspMax = 0;
            int aspPico = bAsp0;
            for (int k = bTot0; k <= bTot1; ++k)
            {
                const double p = (double) trabajo[(size_t) k] * trabajo[(size_t) k];
                tot += p;
                if (k >= bCue0 && k <= bCue1) cue += p;
                if (k >= bAsp0 && k <= bAsp1)
                {
                    asp += p;
                    if (p > aspMax) { aspMax = p; aspPico = k; }
                }
                if (k >= bSib0 && k <= bSib1) sib += p;
                if (k >= bOct0 && k <= bOct1) sibPeso += p * k;
            }
            double energiaOct = 0;
            for (int k = bOct0; k <= bOct1; ++k)
                energiaOct += (double) trabajo[(size_t) k] * trabajo[(size_t) k];

            c.totalDb = aDb (tot);
            c.cuerpoDb = aDb (cue);
            c.asperoDb = aDb (asp);
            c.sibDb = aDb (sib);
            c.sibHz = energiaOct > 0 ? (float) (sibPeso / energiaOct * sr / kN) : 0.0f;
            c.asperoHz = (float) (aspPico * sr / kN);
            cuadros.push_back (c);
            tramoDeCuadro.push_back ((int) t);
        }
    }

    if (cuadros.empty())
        return res;

    // ¿Dónde canta?
    std::vector<float> totales;
    for (auto& c : cuadros) totales.push_back (c.totalDb);
    const float techo = percentil (totales, 0.98f);
    const float umbralVoz = std::max (techo - 40.0f, -75.0f);

    std::vector<bool> canta (cuadros.size());
    std::vector<float> cuerposVocal;
    for (size_t i = 0; i < cuadros.size(); ++i)
    {
        canta[i] = cuadros[i].totalDb > umbralVoz;
        if (canta[i] && cuadros[i].sibDb < cuadros[i].cuerpoDb - 6.0f)
            cuerposVocal.push_back (cuadros[i].cuerpoDb);
    }
    const float cuerpo = cuerposVocal.empty() ? techo - 6.0f : percentil (cuerposVocal, 0.5f);

    // Eses: la banda de las eses le gana (o casi) al cuerpo y tiene peso propio.
    std::vector<bool> marcaSib (cuadros.size());
    for (size_t i = 0; i < cuadros.size(); ++i)
    {
        const auto& c = cuadros[i];
        marcaSib[i] = canta[i] && (c.sibDb - c.cuerpoDb) > -2.0f && c.sibDb > cuerpo - 30.0f;
    }

    const double muestrasPorCuadro = kHop;
    std::vector<float> frecuenciasEse;

    for (auto [a, b] : corridas (marcaSib, 1))
    {
        if (tramoDeCuadro[(size_t) a] != tramoDeCuadro[(size_t) b])
            continue;
        const int64_t inicio = cuadros[(size_t) a].centro - (int64_t) (muestrasPorCuadro * 0.75);
        const int64_t fin = cuadros[(size_t) b].centro + (int64_t) (muestrasPorCuadro * 0.75);
        const double durMs = (double) (fin - inicio) * 1000.0 / sr;
        if (durMs < 20.0 || durMs > 500.0)
            continue;

        float picoSib = -120, sumaHz = 0;
        for (int i = a; i <= b; ++i)
        {
            picoSib = std::max (picoSib, cuadros[(size_t) i].sibDb);
            sumaHz += cuadros[(size_t) i].sibHz;
        }

        // Ataque: cuánto sube la banda de eses respecto de dos cuadros antes.
        const int previo2 = std::max (0, a - 2);
        const float ataque = cuadros[(size_t) a].sibDb - cuadros[(size_t) previo2].sibDb;

        Evidencia e;
        e.inicio = inicio;
        e.fin = fin;
        e.tipo = (durMs < 45.0 || (durMs < 80.0 && ataque > 12.0f)) ? TipoEvidencia::dura : TipoEvidencia::suave;
        e.nivelRelDb = picoSib - cuerpo;
        e.frecuenciaHz = sumaHz / (float) (b - a + 1);
        if (e.tipo == TipoEvidencia::suave)
            frecuenciasEse.push_back (e.frecuenciaHz);

        const auto& s = tramos[(size_t) tramoDeCuadro[(size_t) a]];
        const auto contexto = (int64_t) (0.35 * sr);
        e.clipInicio = std::max (s.inicio, inicio - contexto);
        e.clip = recortar (s, e.clipInicio, fin + contexto);
        res.evidencias.push_back (std::move (e));
    }

    // Aspereza: vocales largas que raspan entre 2 y 5 kHz.
    std::vector<bool> marcaAsp (cuadros.size());
    for (size_t i = 0; i < cuadros.size(); ++i)
    {
        const auto& c = cuadros[i];
        marcaAsp[i] = canta[i] && ! marcaSib[i] && (c.asperoDb - c.cuerpoDb) > codigo.tolAsperezaDb
                      && c.cuerpoDb > cuerpo - 12.0f;
    }
    const int minimoCuadros = (int) std::ceil (0.15 * sr / kHop);
    for (auto [a, b] : corridas (marcaAsp, 2))
    {
        if (b - a + 1 < minimoCuadros || tramoDeCuadro[(size_t) a] != tramoDeCuadro[(size_t) b])
            continue;
        float suma = 0, sumaHz = 0;
        for (int i = a; i <= b; ++i)
        {
            suma += cuadros[(size_t) i].asperoDb - cuadros[(size_t) i].cuerpoDb;
            sumaHz += cuadros[(size_t) i].asperoHz;
        }
        Evidencia e;
        e.tipo = TipoEvidencia::aspereza;
        e.inicio = cuadros[(size_t) a].centro - kHop / 2;
        e.fin = cuadros[(size_t) b].centro + kHop / 2;
        e.nivelRelDb = suma / (float) (b - a + 1);
        e.frecuenciaHz = sumaHz / (float) (b - a + 1);
        const auto& s = tramos[(size_t) tramoDeCuadro[(size_t) a]];
        const auto contexto = (int64_t) (0.25 * sr);
        e.clipInicio = std::max (s.inicio, e.inicio - contexto);
        e.clip = recortar (s, e.clipInicio, e.fin + contexto);
        res.evidencias.push_back (std::move (e));
    }

    // Frases: dónde canta (para "solo mientras canta").
    {
        const int hueco = (int) std::ceil (0.3 * sr / kHop);
        for (auto [a, b] : corridas (canta, hueco))
        {
            if (tramoDeCuadro[(size_t) a] != tramoDeCuadro[(size_t) b])
                continue;
            const auto ini = cuadros[(size_t) a].centro - kN / 2;
            const auto fin = cuadros[(size_t) b].centro + kN / 2;
            if ((double) (fin - ini) / sr >= 0.2)
                res.frases.push_back ({ ini, fin });
        }
    }

    // Respiraciones: un tramo sin voz (no periódico), de 120 a 900 ms, que termina justo
    // donde arranca a cantar. Las fricativas dentro de una palabra (f, j) duran menos y
    // tienen voz de los dos lados; con la letra alineada, además, se descartan las que
    // caen dentro de una palabra.
    {
        std::vector<bool> marcaResp (cuadros.size());
        for (size_t i = 0; i < cuadros.size(); ++i)
            marcaResp[i] = cuadros[i].totalDb > umbralVoz && cuadros[i].sonoridad < 0.4f;
        auto conVoz = [&] (size_t i) { return canta[i] && cuadros[i].sonoridad >= 0.5f; };
        const int arranque = (int) std::ceil (0.2 * sr / kHop);   // la frase arranca a lo sumo 200 ms después
        const int antes = (int) std::ceil (0.06 * sr / kHop);     // y no venía cantando justo antes
        for (auto [a, b] : corridas (marcaResp, 1))
        {
            if (tramoDeCuadro[(size_t) a] != tramoDeCuadro[(size_t) b])
                continue;
            const double durMs = (double) (cuadros[(size_t) b].centro - cuadros[(size_t) a].centro + kHop) * 1000.0 / sr;
            if (durMs < 120.0 || durMs > 900.0)
                continue;
            bool frase = false;
            for (int i = b + 1; i <= b + arranque && i < (int) cuadros.size() && ! frase; ++i)
                frase = tramoDeCuadro[(size_t) i] == tramoDeCuadro[(size_t) a] && conVoz ((size_t) i);
            bool veniaCantando = false;
            for (int i = std::max (0, a - antes); i < a && ! veniaCantando; ++i)
                veniaCantando = tramoDeCuadro[(size_t) i] == tramoDeCuadro[(size_t) a] && conVoz ((size_t) i);
            if (! frase || veniaCantando)
                continue;
            // Si la frase arranca con una ese, la respiración termina donde empieza la ese.
            const auto guarda = (int64_t) (0.004 * sr); // deja intacto el ataque de la frase
            const int64_t ini = cuadros[(size_t) a].centro - kHop;
            int64_t fin = cuadros[(size_t) b].centro - guarda;
            for (auto& e : res.evidencias)
                if (esEse (e.tipo) && e.inicio < fin && e.fin > ini)
                    fin = std::min (fin, e.inicio - guarda);
            if ((double) (fin - ini) < 0.1 * sr)
                continue;
            while (b > a && cuadros[(size_t) b].centro > fin)
                --b;

            // Nivel: el promedio de los tres cuadros más fuertes.
            std::vector<float> niveles;
            for (int i = a; i <= b; ++i)
                niveles.push_back (cuadros[(size_t) i].totalDb);
            std::sort (niveles.begin(), niveles.end(), std::greater<float>());
            double pot = 0;
            const size_t top = std::min<size_t> (3, niveles.size());
            for (size_t k = 0; k < top; ++k)
                pot += std::pow (10.0, niveles[k] / 10.0);

            Evidencia e;
            e.tipo = TipoEvidencia::respiracion;
            e.inicio = ini;
            e.fin = fin;
            e.nivelRelDb = aDb (pot / (double) top) - cuerpo;
            const auto& s = tramos[(size_t) tramoDeCuadro[(size_t) a]];
            const auto contexto = (int64_t) (0.4 * sr);
            e.clipInicio = std::max (s.inicio, ini - contexto);
            e.clip = recortar (s, e.clipInicio, fin + contexto);
            res.evidencias.push_back (std::move (e));
        }
    }

    // Dinámica: ventanas de 250 ms dentro de las frases, con al menos la mitad de cuadros con voz.
    {
        std::vector<float> ventanas;
        const int largo = (int) std::lround (0.25 * sr / kHop);
        for (auto& f : res.frases)
        {
            size_t i = 0;
            while (i < cuadros.size() && cuadros[i].centro < f.inicio)
                ++i;
            while (i < cuadros.size() && cuadros[i].centro < f.fin)
            {
                double pot = 0;
                int conVoz = 0, total = 0;
                for (size_t k = i; k < cuadros.size() && (int) (k - i) < largo && cuadros[k].centro < f.fin; ++k, ++total)
                    if (canta[k] && cuadros[k].sonoridad >= 0.5f)
                    {
                        pot += std::pow (10.0, cuadros[k].totalDb / 10.0);
                        ++conVoz;
                    }
                if (total == largo && conVoz * 2 >= total)
                    ventanas.push_back (aDb (pot / conVoz));
                i += (size_t) largo;
            }
        }
        if (ventanas.size() >= 6)
            res.asfixia.rangoDb = percentil (ventanas, 0.9f) - percentil (ventanas, 0.1f);
    }

    // Orden temporal, numeración y letra.
    std::sort (res.evidencias.begin(), res.evidencias.end(),
               [] (const Evidencia& x, const Evidencia& y) { return x.inicio < y.inicio; });
    for (size_t i = 0; i < res.evidencias.size(); ++i)
    {
        res.evidencias[i].numero = (int) i + 1;
        dictarSugerencia (res.evidencias[i], codigo);
    }

    // Letra: primero la alineación fono por fono; si no cierra, la de v1 (por secuencia de eses).
    const auto fonetica = Fonetica::transcribir (textoLetra);
    if (! fonetica.fonos.empty())
    {
        std::vector<RasgosCuadro> rasgos;
        rasgos.reserve (cuadros.size());
        for (size_t i = 0; i < cuadros.size(); ++i)
        {
            const auto& c = cuadros[i];
            RasgosCuadro x;
            x.centro = c.centro;
            x.totalDb = c.totalDb;
            x.cuerpoDb = c.cuerpoDb;
            x.sibDb = c.sibDb;
            x.sonoridad = c.sonoridad;
            const bool mismoTramo = i >= 2 && tramoDeCuadro[i - 2] == tramoDeCuadro[i];
            x.flujoDb = mismoTramo ? c.totalDb - cuadros[i - 2].totalDb : 0.0f;
            rasgos.push_back (x);
        }
        const auto al = Alineador::alinear (fonetica, rasgos, sr, kHop, techo, umbralVoz);
        if (al.ok)
        {
            const auto tolerancia = (int64_t) (0.015 * sr);
            std::vector<int> elegido (res.evidencias.size(), -1);
            int candidatas = 0, encontradas = 0;
            for (size_t i = 0; i < res.evidencias.size(); ++i)
            {
                const auto& e = res.evidencias[i];
                if (! esEse (e.tipo))
                    continue;
                ++candidatas;
                int64_t mejor = 0;
                for (size_t k = 0; k < al.fonos.size(); ++k)
                {
                    const auto& fa = al.fonos[k];
                    if (! fonetica.fonos[(size_t) fa.fono].puedeSerEse())
                        continue;
                    const auto solape = std::min (e.fin, fa.fin + tolerancia) - std::max (e.inicio, fa.inicio - tolerancia);
                    if (solape > mejor)
                    {
                        mejor = solape;
                        elegido[i] = (int) k;
                    }
                }
                encontradas += elegido[i] >= 0 ? 1 : 0;
            }

            // Si la mayoría de las eses cae sobre una consonante que puede sonar como ese,
            // la alineación es creíble.
            if (candidatas < 3 || encontradas * 2 >= candidatas)
            {
                res.alineacionFonetica = true;
                res.lineasSinCantar = al.lineasSaltadas;
                res.palabras = al.palabras;
                for (size_t i = 0; i < res.evidencias.size(); ++i)
                {
                    auto& e = res.evidencias[i];
                    if (elegido[i] >= 0)
                    {
                        const auto& f = fonetica.fonos[(size_t) al.fonos[(size_t) elegido[i]].fono];
                        e.palabra = fonetica.palabras[f.palabra];
                        e.letraConsonante = f.texto;
                        // La letra dice si es una ese suave (s, z, ce) o dura (t, ch, k).
                        e.tipo = f.esDura() ? TipoEvidencia::dura : TipoEvidencia::suave;
                        dictarSugerencia (e, codigo);
                        ++res.eventosAlineados;
                    }
                    else if (esEse (e.tipo) || e.tipo == TipoEvidencia::aspereza)
                    {
                        // Sin consonante: al menos la palabra donde cae.
                        const auto centro = (e.inicio + e.fin) / 2;
                        for (auto& fa : al.fonos)
                            if (centro >= fa.inicio && centro < fa.fin)
                            {
                                e.palabra = fonetica.palabras[fonetica.fonos[(size_t) fa.fono].palabra];
                                break;
                            }
                    }
                }
            }
        }
    }

    const auto letra = Letra::analizar (textoLetra);
    if (! res.alineacionFonetica && ! letra.consonantes.empty())
    {
        std::vector<int> indices;
        std::vector<bool> duros;
        for (size_t i = 0; i < res.evidencias.size(); ++i)
            if (esEse (res.evidencias[i].tipo))
            {
                indices.push_back ((int) i);
                duros.push_back (res.evidencias[i].tipo == TipoEvidencia::dura);
            }
        const auto alineado = alinearConLetra (duros, letra);
        for (size_t k = 0; k < indices.size(); ++k)
        {
            auto& e = res.evidencias[(size_t) indices[k]];
            if (alineado[k] >= 0)
            {
                const auto& c = letra.consonantes[(size_t) alineado[k]];
                e.palabra = letra.palabras[c.palabra];
                e.letraConsonante = c.texto;
                ++res.eventosAlineados;
            }
        }
    }

    // Con la letra alineada, una "respiración" que cae dentro de una palabra es una consonante.
    if (res.alineacionFonetica)
    {
        const auto margen = (int64_t) (0.02 * sr);
        auto dentroDePalabra = [&] (const Evidencia& e)
        {
            const auto centro = (e.inicio + e.fin) / 2;
            for (auto [ini, fin] : res.palabras)
                if (ini >= 0 && centro > ini + margen && centro < fin - margen)
                    return true;
            return false;
        };
        const auto antes = res.evidencias.size();
        res.evidencias.erase (std::remove_if (res.evidencias.begin(), res.evidencias.end(),
                                              [&] (const Evidencia& e) { return e.tipo == TipoEvidencia::respiracion && dentroDePalabra (e); }),
                              res.evidencias.end());
        if (res.evidencias.size() != antes)
            for (size_t i = 0; i < res.evidencias.size(); ++i)
                res.evidencias[i].numero = (int) i + 1;
    }

    // Asfixia
    {
        std::vector<float> resp;
        for (auto& e : res.evidencias)
            if (e.tipo == TipoEvidencia::respiracion)
                resp.push_back (e.nivelRelDb);
        res.asfixia.respiraciones = (int) resp.size();
        if (! resp.empty())
            res.asfixia.respiracionDb = percentil (resp, 0.5f);
        res.asfixia.respiracionesInfladas = resp.size() >= 2 && res.asfixia.respiracionDb > codigo.tolRespiracionDb;
        res.asfixia.sinDinamica = res.asfixia.rangoDb >= 0.0f && res.asfixia.rangoDb < Asfixia::kRangoMinimoDb;
    }

    // Perfil de la víctima
    if (! frecuenciasEse.empty())
    {
        const float medida = percentil (frecuenciasEse, 0.5f);
        res.perfil.essHz = res.perfil.tomasAnalizadas > 0 ? 0.7f * res.perfil.essHz + 0.3f * medida : medida;
    }
    res.perfil.cuerpoDb = cuerpo;
    {
        std::vector<float> asp;
        for (auto& e : res.evidencias)
            if (e.tipo == TipoEvidencia::aspereza)
                asp.push_back (e.frecuenciaHz);
        if (! asp.empty())
            res.perfil.asperezaHz = percentil (asp, 0.5f);
    }
    // Huella por octava de los cuadros donde canta
    {
        std::array<double, 10> oct {};
        int contados = 0;
        for (size_t t = 0; t < tramos.size() && contados < 400; ++t)
        {
            const auto& s = tramos[t];
            for (int a = 0; a + kN <= (int) s.muestras.size() && contados < 400; a += kN * 4)
            {
                for (int i = 0; i < kN; ++i)
                    trabajo[(size_t) i] = s.muestras[(size_t) (a + i)] * ventana[(size_t) i];
                std::fill (trabajo.begin() + kN, trabajo.end(), 0.0f);
                fft.performFrequencyOnlyForwardTransform (trabajo.data(), true);
                double tot = 0;
                for (int k = 1; k <= kN / 2; ++k)
                    tot += (double) trabajo[(size_t) k] * trabajo[(size_t) k];
                if (aDb (tot) < umbralVoz)
                    continue;
                for (int k = 1; k <= kN / 2; ++k)
                {
                    const double hz = k * sr / kN;
                    const int o = juce::jlimit (0, 9, (int) std::floor (std::log2 (hz / 31.25) + 0.5));
                    oct[(size_t) o] += (double) trabajo[(size_t) k] * trabajo[(size_t) k] / tot;
                }
                ++contados;
            }
        }
        if (contados > 0)
            for (size_t o = 0; o < 10; ++o)
                res.perfil.huella[o] = aDb (oct[o] / contados);
    }
    res.perfil.tomasAnalizadas++;
    return res;
}

juce::String Forense::informeAsfixia (const Asfixia& a, const CodigoPenal& codigo)
{
    juce::StringArray partes;
    if (a.sinDinamica)
        partes.add (T ("se mueve sólo ") + textoDb (a.rangoDb).trimCharactersAtStart (T ("−")) + T (" entre frases"));
    if (a.respiracionesInfladas)
        partes.add (T ("respira a ") + textoDb (a.respiracionDb) + T (" del canto (") + codigo.nombre + T (" tolera ")
                    + textoDb (codigo.tolRespiracionDb) + ")");
    if (! partes.isEmpty())
        return T ("ASFIXIA: ") + partes.joinIntoString (T (" y ")) + T (". Menos ratio, o compresión en paralelo.");
    if (a.respiraciones > 0)
        return T ("Respira a ") + textoDb (a.respiracionDb) + T (" del canto: está bien.");
    return {};
}

std::pair<float, float> Forense::medirCuadro (const float* re, const float* im, double sr)
{
    const int s0 = binDe (4500, sr), s1 = binDe (std::min (12000.0, sr * 0.45), sr);
    const int c0 = binDe (200, sr), c1 = binDe (3000, sr);
    float sib = 0, cue = 0;
    for (int k = s0; k <= s1; ++k) sib += re[k] * re[k] + im[k] * im[k];
    for (int k = c0; k <= c1; ++k) cue += re[k] * re[k] + im[k] * im[k];
    return { sib, cue };
}

juce::String Forense::informeCadena (const std::vector<MedicionCadena>& mediciones,
                                     const std::vector<Evidencia>& evidencias, const CodigoPenal& codigo)
{
    std::vector<const MedicionCadena*> pasos;
    for (auto& m : mediciones)
        if (! m.cuadros.empty())
            pasos.push_back (&m);
    std::sort (pasos.begin(), pasos.end(), [] (auto* a, auto* b) { return a->paso < b->paso; });

    const bool hayTestigos = std::any_of (pasos.begin(), pasos.end(), [] (auto* m) { return m->paso < 1000; });
    if (! hayTestigos)
        return T ("CADENA DE CUSTODIA: sin testigos en la cadena de la voz. Poné un Testigo primero en la "
                  "cadena (posición \"Cadena de voz, paso 1\") para saber si las eses vienen de la toma o de los plugins.");

    // Cuadros de la Comisaría que caen sobre eses
    std::set<int64_t> cuadrosEse;
    for (auto& e : evidencias)
    {
        if (! esEse (e.tipo))
            continue;
        const int64_t centro = (e.inicio + e.fin) / 2;
        // el cuadro k cubre [k*salto - tamFft, k*salto); su centro está en k*salto - salto
        const int64_t k = (centro + bus::kSalto) / bus::kSalto;
        cuadrosEse.insert (k);
    }

    struct Fila { const MedicionCadena* m; float relDb; };
    std::vector<Fila> filas;
    for (auto* m : pasos)
    {
        double sib = 0, cue = 0;
        int n = 0;
        for (auto k : cuadrosEse)
        {
            auto it = m->cuadros.find (k);
            if (it == m->cuadros.end())
                continue;
            sib += it->second.first;
            cue += it->second.second;
            ++n;
        }
        if (n >= 3 && cue > 0)
            filas.push_back ({ m, aDb (sib) - aDb (cue) });
    }

    if (filas.size() < 2)
        return T ("CADENA DE CUSTODIA: los testigos de la cadena no vieron suficientes eses. "
                  "Revisá que estén en la misma pista y que la toma haya sonado entera durante la investigación.");

    juce::String t = T ("CADENA DE CUSTODIA\n");
    for (auto& f : filas)
        t << "  " << f.m->nombre << ": " << T ("eses a ") << textoDb (f.relDb, 1, true) << T (" del cuerpo\n");

    float peorSalto = 0;
    size_t dondeSalto = 0;
    for (size_t i = 1; i < filas.size(); ++i)
    {
        const float salto = filas[i].relDb - filas[i - 1].relDb;
        if (salto > peorSalto)
        {
            peorSalto = salto;
            dondeSalto = i;
        }
    }

    const float entrada = filas.front().relDb;
    if (peorSalto >= 2.0f)
    {
        t << T ("\nLas eses suben ") << textoDb (peorSalto).replace (" dB", "") << T (" dB entre ")
          << filas[dondeSalto - 1].m->nombre << " y " << filas[dondeSalto].m->nombre << ".";
        if (entrada <= codigo.tolSuaveDb)
            t << T (" La toma original estaba bien.");
    }
    else if (entrada > codigo.tolSuaveDb + 2.0f)
    {
        t << T ("\nLas eses ya venían así: la culpable es la toma (micrófono, distancia o forma de cantar). "
                "La cadena no las empeora.");
    }
    else
    {
        t << T ("\nLa cadena no empeora las eses.");
    }
    return t;
}

// ---------------------------------------------------------------------------

juce::ValueTree PerfilVoz::aArbol() const
{
    juce::ValueTree v ("PERFIL");
    v.setProperty ("artista", artista, nullptr);
    v.setProperty ("essHz", essHz, nullptr);
    v.setProperty ("cuerpoDb", cuerpoDb, nullptr);
    v.setProperty ("asperezaHz", asperezaHz, nullptr);
    v.setProperty ("tomas", tomasAnalizadas, nullptr);
    juce::StringArray h;
    for (auto x : huella) h.add (juce::String (x, 2));
    v.setProperty ("huella", h.joinIntoString (","), nullptr);
    return v;
}

PerfilVoz PerfilVoz::desdeArbol (const juce::ValueTree& v)
{
    PerfilVoz p;
    p.artista = v.getProperty ("artista").toString();
    p.essHz = (float) v.getProperty ("essHz", 6500.0f);
    p.cuerpoDb = (float) v.getProperty ("cuerpoDb", -30.0f);
    p.asperezaHz = (float) v.getProperty ("asperezaHz", 3200.0f);
    p.tomasAnalizadas = (int) v.getProperty ("tomas", 0);
    auto h = juce::StringArray::fromTokens (v.getProperty ("huella").toString(), ",", "");
    for (int i = 0; i < juce::jmin (10, h.size()); ++i)
        p.huella[(size_t) i] = h[i].getFloatValue();
    return p;
}

juce::File PerfilVoz::carpeta()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Culpable").getChildFile ("Perfiles");
}

bool PerfilVoz::guardar() const
{
    if (artista.trim().isEmpty())
        return false;
    carpeta().createDirectory();
    if (auto xml = aArbol().createXml())
        return xml->writeTo (carpeta().getChildFile (juce::File::createLegalFileName (artista.trim()) + ".xml"));
    return false;
}

std::optional<PerfilVoz> PerfilVoz::cargar (const juce::String& artista)
{
    if (artista.trim().isEmpty())
        return std::nullopt;
    auto f = carpeta().getChildFile (juce::File::createLegalFileName (artista.trim()) + ".xml");
    if (auto xml = juce::XmlDocument::parse (f))
        return desdeArbol (juce::ValueTree::fromXml (*xml));
    return std::nullopt;
}

} // namespace culpable
