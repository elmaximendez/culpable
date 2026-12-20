#include "Alineador.h"

namespace culpable
{

namespace
{
/** Clases acústicas: lo que se puede distinguir en un cuadro. */
enum Acustica : int
{
    aSilencio = 0,
    aVocal,
    aSonoraDebil, // nasales y líquidas
    aSibilante,
    aCierre,      // cierre y golpe de una oclusiva
    aFricativa,
    aCantidad
};

float logSigmoide (float x)
{
    return x > 0.0f ? -std::log1p (std::exp (-x)) : x - std::log1p (std::exp (x));
}

struct Segmento
{
    int clase;
    int minimo;            // cuadros
    float costoRepetir = 0; // por cada cuadro de más (el cierre de una oclusiva dura poco)
};

enum class TipoUnidad { fono, pausaPalabra, pausaLinea, final };

struct Unidad
{
    TipoUnidad tipo = TipoUnidad::fono;
    int fono = -1;
    int linea = 0;
    std::vector<Segmento> segmentos;
    float costoEntrar = 0;
    float costoSaltar = -1; // < 0: no se puede saltar
};
} // namespace

Alineacion Alineador::alinear (const Fonetica& letra, const std::vector<RasgosCuadro>& todos, double sr, int salto,
                               float techoDb, float umbralVozDb)
{
    Alineacion r;
    r.palabras.assign ((size_t) letra.palabras.size(), { -1, -1 });
    if (letra.fonos.empty() || todos.empty())
    {
        r.error = "sin letra o sin audio";
        return r;
    }

    // --- Cuadros: los silencios largos se acortan (no aportan nada y cuestan memoria).
    const float umbralRel = umbralVozDb - techoDb;
    std::vector<int> usados;
    {
        int silencio = 0;
        for (int i = 0; i < (int) todos.size(); ++i)
        {
            const bool calla = todos[(size_t) i].totalDb < umbralVozDb;
            silencio = calla ? silencio + 1 : 0;
            if (silencio <= 12)
                usados.push_back (i);
        }
    }
    const int T = (int) usados.size();

    // --- Puntaje de cada cuadro contra cada clase acústica (log, ≤ 0).
    std::vector<std::array<float, aCantidad>> puntaje ((size_t) T);
    for (int t = 0; t < T; ++t)
    {
        const auto& c = todos[(size_t) usados[(size_t) t]];
        const float q = (c.totalDb - techoDb) - umbralRel; // altura sobre el umbral de voz
        const float s = c.sibDb - c.cuerpoDb;
        const float v = c.sonoridad;
        auto& p = puntaje[(size_t) t];
        p[aSilencio] = logSigmoide ((6.0f - q) / 2.5f);
        p[aVocal] = logSigmoide ((v - 0.45f) / 0.08f) + logSigmoide ((q - 12.0f) / 3.0f) + logSigmoide ((-s - 3.0f) / 3.0f);
        p[aSonoraDebil] = logSigmoide ((v - 0.4f) / 0.1f) + logSigmoide ((q - 5.0f) / 3.0f) + logSigmoide ((-s - 3.0f) / 3.0f);
        p[aSibilante] = logSigmoide ((s + 4.0f) / 2.5f) + logSigmoide ((q - 5.0f) / 3.0f);
        p[aCierre] = std::max (logSigmoide ((14.0f - q) / 3.0f), logSigmoide ((c.flujoDb - 9.0f) / 3.0f));
        p[aFricativa] = logSigmoide ((0.5f - v) / 0.1f) + logSigmoide ((q - 2.0f) / 3.0f) + logSigmoide ((s + 15.0f) / 4.0f)
                      + logSigmoide ((-s - 1.0f) / 3.0f);
        for (auto& x : p)
            x = std::max (x, -10.0f);
    }

    // --- Unidades: pausas y fonos, en el orden de la letra.
    const double cuadrosPorMs = sr / salto / 1000.0;
    auto cuadros = [&] (double ms) { return std::max (1, (int) std::lround (ms * cuadrosPorMs)); };

    // Un cierre de más de ~100 ms es una pausa, no una oclusiva.
    const float kRepetirCierre = 0.15f * (float) (256.0 / salto * sr / 48000.0);

    std::vector<Unidad> unidades;
    std::vector<int> pausaDeLinea ((size_t) letra.lineas + 1, -1);
    auto pausaLinea = [&] (int linea)
    {
        Unidad u;
        u.tipo = linea < letra.lineas ? TipoUnidad::pausaLinea : TipoUnidad::final;
        u.linea = linea;
        u.segmentos = { { aSilencio, 1 } };
        u.costoSaltar = linea == 0 || linea >= letra.lineas ? -1.0f : 0.3f;
        pausaDeLinea[(size_t) linea] = (int) unidades.size();
        unidades.push_back (u);
    };

    int lineaActual = -1, palabraAnterior = -1;
    for (int k = 0; k < (int) letra.fonos.size(); ++k)
    {
        const auto& f = letra.fonos[(size_t) k];
        const int linea = letra.lineaDePalabra[(size_t) f.palabra];
        while (lineaActual < linea)
            pausaLinea (++lineaActual);
        if (palabraAnterior >= 0 && f.palabra != palabraAnterior && unidades.back().tipo == TipoUnidad::fono)
        {
            Unidad u;
            u.tipo = TipoUnidad::pausaPalabra;
            u.linea = linea;
            u.segmentos = { { aSilencio, 1 } };
            u.costoEntrar = 1.5f;
            u.costoSaltar = 0.0f;
            unidades.push_back (u);
        }
        palabraAnterior = f.palabra;

        Unidad u;
        u.tipo = TipoUnidad::fono;
        u.fono = k;
        u.linea = linea;
        switch (f.clase)
        {
            case ClaseFono::vocal:     u.segmentos = { { aVocal, cuadros (40) } }; u.costoSaltar = 8.0f; break;
            case ClaseFono::nasal:     u.segmentos = { { aSonoraDebil, cuadros (20) } }; u.costoSaltar = 1.0f; break;
            case ClaseFono::liquida:   u.segmentos = { { aSonoraDebil, cuadros (15) } }; u.costoSaltar = 1.0f; break;
            case ClaseFono::sibilante:
            {
                // La ese que se aspira o se come es la del final de sílaba ("vas", "los"),
                // no la del comienzo ("sé"): saltear una final cuesta menos.
                const bool ultimaDePalabra = k + 1 >= (int) letra.fonos.size() || letra.fonos[(size_t) k + 1].palabra != f.palabra;
                const bool coda = ultimaDePalabra || letra.fonos[(size_t) k + 1].clase != ClaseFono::vocal;
                u.segmentos = { { aSibilante, cuadros (30) } };
                u.costoSaltar = coda ? 2.0f : 5.0f;
                break;
            }
            case ClaseFono::africada:  u.segmentos = { { aCierre, cuadros (10), kRepetirCierre }, { aSibilante, cuadros (20) } }; u.costoSaltar = 3.0f; break;
            case ClaseFono::fricativa: u.segmentos = { { aFricativa, cuadros (20) } }; u.costoSaltar = 2.0f; break;
            case ClaseFono::oclusiva:  u.segmentos = { { aCierre, cuadros (15), kRepetirCierre } }; u.costoSaltar = 2.0f; break;
            case ClaseFono::cantidad:  break;
        }
        unidades.push_back (u);
    }
    while (lineaActual < letra.lineas)
        pausaLinea (++lineaActual); // la última es la pausa final

    // --- Estados: cada segmento es una cadena de "minimo" estados; sólo el último se repite.
    struct Estado
    {
        int clase, unidad;
        bool repite;
        float costoRepetir = 0;
        int saltoUnidad = -1; float costoSaltoUnidad = 0; // entrar salteando la unidad anterior
        int saltoLinea = -1;  // entrar salteando la línea anterior entera
        float costoEntrar = 0;
    };
    std::vector<Estado> estados;
    std::vector<int> primero (unidades.size()), ultimo (unidades.size());
    for (int u = 0; u < (int) unidades.size(); ++u)
    {
        primero[(size_t) u] = (int) estados.size();
        for (auto& seg : unidades[(size_t) u].segmentos)
            for (int m = 0; m < seg.minimo; ++m)
                estados.push_back ({ seg.clase, u, m == seg.minimo - 1, m == seg.minimo - 1 ? seg.costoRepetir : 0.0f });
        ultimo[(size_t) u] = (int) estados.size() - 1;

        auto& e = estados[(size_t) primero[(size_t) u]];
        e.costoEntrar = unidades[(size_t) u].costoEntrar;
        if (u >= 2 && unidades[(size_t) u - 1].costoSaltar >= 0.0f)
        {
            e.saltoUnidad = ultimo[(size_t) u - 2];
            e.costoSaltoUnidad = unidades[(size_t) u - 1].costoSaltar + unidades[(size_t) u].costoEntrar;
        }
        const auto tipo = unidades[(size_t) u].tipo;
        if ((tipo == TipoUnidad::pausaLinea || tipo == TipoUnidad::final) && unidades[(size_t) u].linea >= 1)
            e.saltoLinea = ultimo[(size_t) pausaDeLinea[(size_t) unidades[(size_t) u].linea - 1]];
    }
    const int S = (int) estados.size();
    constexpr float kCostoSaltarLinea = 6.0f;

    if ((int64_t) T * S > 600'000'000LL)
    {
        r.error = "toma o letra demasiado larga para alinear";
        return r;
    }
    if (T < S / 4)
    {
        r.error = "la toma es muy corta para esta letra";
        return r;
    }

    // --- Viterbi. Camino de vuelta: 2 bits por estado y cuadro.
    constexpr float menosInf = -1.0e30f;
    std::vector<float> antes ((size_t) S, menosInf), ahora ((size_t) S, menosInf);
    const size_t bytesPorCuadro = ((size_t) S + 3) / 4;
    std::vector<uint8_t> vuelta ((size_t) T * bytesPorCuadro, 0);
    auto guardar = [&] (int t, int s, int de)
    {
        auto& b = vuelta[(size_t) t * bytesPorCuadro + (size_t) s / 4];
        b = (uint8_t) (b | (de << (2 * (s % 4))));
    };
    auto leer = [&] (int t, int s) { return (vuelta[(size_t) t * bytesPorCuadro + (size_t) s / 4] >> (2 * (s % 4))) & 3; };

    antes[0] = puntaje[0][(size_t) estados[0].clase];
    for (int t = 1; t < T; ++t)
    {
        const auto& p = puntaje[(size_t) t];
        for (int s = 0; s < S; ++s)
        {
            const auto& e = estados[(size_t) s];
            float mejor = e.repite ? antes[(size_t) s] - e.costoRepetir : menosInf;
            int de = 0;
            if (s > 0)
            {
                const float v = antes[(size_t) s - 1] - e.costoEntrar;
                if (v > mejor) { mejor = v; de = 1; }
            }
            if (e.saltoUnidad >= 0)
            {
                const float v = antes[(size_t) e.saltoUnidad] - e.costoSaltoUnidad;
                if (v > mejor) { mejor = v; de = 2; }
            }
            if (e.saltoLinea >= 0)
            {
                const float v = antes[(size_t) e.saltoLinea] - kCostoSaltarLinea;
                if (v > mejor) { mejor = v; de = 3; }
            }
            ahora[(size_t) s] = mejor <= menosInf * 0.5f ? menosInf : mejor + p[(size_t) e.clase];
            if (de != 0)
                guardar (t, s, de);
        }
        std::swap (antes, ahora);
    }

    if (antes[(size_t) S - 1] <= menosInf * 0.5f)
    {
        r.error = "no encontré un camino";
        return r;
    }

    // --- De vuelta: qué unidad ocupa cada cuadro.
    std::vector<int> unidadDe ((size_t) T);
    int s = S - 1;
    for (int t = T - 1; t >= 0; --t)
    {
        unidadDe[(size_t) t] = estados[(size_t) s].unidad;
        if (t == 0)
            break;
        const int de = leer (t, s);
        const auto& e = estados[(size_t) s];
        if (de == 1) s = s - 1;
        else if (de == 2) s = e.saltoUnidad;
        else if (de == 3) { s = e.saltoLinea; ++r.lineasSaltadas; }
    }

    // Tramos de cada fono, en muestras (cada cuadro cubre su centro ± salto/2).
    for (int t = 0; t < T;)
    {
        const int u = unidadDe[(size_t) t];
        int fin = t;
        while (fin + 1 < T && unidadDe[(size_t) fin + 1] == u)
            ++fin;
        if (unidades[(size_t) u].tipo == TipoUnidad::fono)
        {
            const auto ini = todos[(size_t) usados[(size_t) t]].centro - salto / 2;
            const auto finM = todos[(size_t) usados[(size_t) fin]].centro + salto / 2;
            r.fonos.push_back ({ unidades[(size_t) u].fono, ini, finM });
        }
        t = fin + 1;
    }
    // Vocales y sonoras seguidas (la "e" de "te" pegada a la de "extraño") no tienen un
    // límite que se pueda oír: el camino les deja el mínimo a unas y el resto a otras.
    // Se reparten en proporción a lo que dura cada una normalmente.
    auto peso = [&] (const FonoAlineado& fa)
    {
        const auto c = letra.fonos[(size_t) fa.fono].clase;
        return c == ClaseFono::vocal ? 1.0 : c == ClaseFono::nasal ? 0.35 : c == ClaseFono::liquida ? 0.25 : 0.0;
    };
    for (size_t a = 0; a < r.fonos.size();)
    {
        size_t b = a;
        while (b + 1 < r.fonos.size() && peso (r.fonos[b]) > 0.0 && peso (r.fonos[b + 1]) > 0.0
               && r.fonos[b + 1].inicio - r.fonos[b].fin <= salto)
            ++b;
        int vocales = 0;
        for (size_t k = a; k <= b; ++k)
            vocales += letra.fonos[(size_t) r.fonos[k].fono].clase == ClaseFono::vocal ? 1 : 0;
        if (b > a && vocales >= 2)
        {
            double total = 0;
            for (size_t k = a; k <= b; ++k)
                total += peso (r.fonos[k]);
            const auto ini = r.fonos[a].inicio, fin = r.fonos[b].fin;
            double acumulado = 0;
            for (size_t k = a; k <= b; ++k)
            {
                r.fonos[k].inicio = ini + (int64_t) std::llround ((double) (fin - ini) * acumulado / total);
                acumulado += peso (r.fonos[k]);
                r.fonos[k].fin = ini + (int64_t) std::llround ((double) (fin - ini) * acumulado / total);
            }
        }
        a = b + 1;
    }
    for (auto& fa : r.fonos)
    {
        auto& pal = r.palabras[(size_t) letra.fonos[(size_t) fa.fono].palabra];
        pal.first = pal.first < 0 ? fa.inicio : std::min (pal.first, fa.inicio);
        pal.second = std::max (pal.second, fa.fin);
    }

    r.ok = true;
    return r;
}

} // namespace culpable
