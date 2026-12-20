#include "Investigacion.h"

#include "../core/Cuadrador.h"

#include <complex>

namespace culpable
{

using Espectro = std::vector<std::complex<float>>;

InfoSintoma infoSintoma (Sintoma s)
{
    switch (s)
    {
        case Sintoma::barro:      return { T ("Barro"), T ("quién acumula en los medios graves"), 250.0f, 500.0f, bus::condSiempre };
        case Sintoma::chillido:   return { T ("Chillido"), T ("quién vuelve áspera la zona de 2 a 5 kHz"), 2000.0f, 5000.0f, bus::condMientrasCanta };
        case Sintoma::sibilancia: return { T ("Sibilancia"), T ("si las eses son de la voz, de los coros, de la reverb o de los platos"), 5000.0f, 10000.0f, bus::condEnEses };
        case Sintoma::retumbe:    return { T ("Retumbe"), T ("quién hace que los graves se amontonen"), 40.0f, 160.0f, bus::condSiempre };
        case Sintoma::tapaLaVoz:  return { T ("Tapa la voz"), T ("quién ocupa las bandas de la voz justo cuando canta"), 1000.0f, 4000.0f, bus::condMientrasCanta };
        case Sintoma::caeEnMono:  return { T ("Se cae en mono"), T ("qué se cancela al sumar los dos canales (polaridad, ensanchadores)"), 40.0f, 16000.0f, bus::condSiempre };
        case Sintoma::limitador:  return { T ("Pega en el limitador"), T ("quién manda los picos que hacen trabajar al limitador"), 20.0f, 20000.0f, bus::condSiempre };
        default: break;
    }
    return { T ("Automático"), T ("Culpable elige el síntoma"), 0, 0, bus::condSiempre };
}

juce::String nombrePapel (Papel p)
{
    switch (p)
    {
        case Papel::culpable: return T ("CULPABLE");
        case Papel::complice: return T ("Cómplice");
        case Papel::cancela:  return T ("Se cancela");
        case Papel::inocente: return T ("Inocente");
        case Papel::coartada: return T ("Coartada confirmada");
        case Papel::victima:  return T ("Víctima");
    }
    return {};
}

namespace
{
/*  Mínimos cuadrados no negativos: g ≥ 0 que minimiza Σ |M − Σ g_i X_i|².
    pista (i, f, k) y master (f, k) dan el bin k del cuadro f; hayPista (i, f) y
    hayMaster (f) dicen si el cuadro existe. */
template <typename FnPista, typename FnHayPista, typename FnMaster, typename FnHayMaster>
std::vector<double> mcnn (int n, size_t cuadros, FnPista pista, FnHayPista hayPista, FnMaster masterEn,
                          FnHayMaster hayMaster, int bin0, int bin1)
{
    std::vector<double> g ((size_t) n, 1.0);
    if (n == 0)
        return g;

    // A_ij = Re Σ X_i X_j*, b_i = Re Σ X_i M*
    std::vector<double> A ((size_t) (n * n), 0.0), b ((size_t) n, 0.0);
    std::vector<char> hay ((size_t) n);
    std::vector<std::complex<float>> xs ((size_t) n);
    for (size_t f = 0; f < cuadros; ++f)
    {
        if (! hayMaster (f))
            continue;
        for (int i = 0; i < n; ++i)
            hay[(size_t) i] = hayPista (i, f) ? 1 : 0;
        for (int k = bin0; k <= bin1; ++k)
        {
            const auto m = masterEn (f, k);
            for (int i = 0; i < n; ++i)
                if (hay[(size_t) i])
                    xs[(size_t) i] = pista (i, f, k);
            for (int i = 0; i < n; ++i)
            {
                if (! hay[(size_t) i])
                    continue;
                const auto xi = xs[(size_t) i];
                b[(size_t) i] += (double) (xi.real() * m.real() + xi.imag() * m.imag());
                for (int j = i; j < n; ++j)
                {
                    if (! hay[(size_t) j])
                        continue;
                    const auto xj = xs[(size_t) j];
                    A[(size_t) (i * n + j)] += (double) (xi.real() * xj.real() + xi.imag() * xj.imag());
                }
            }
        }
    }
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < i; ++j)
            A[(size_t) (i * n + j)] = A[(size_t) (j * n + i)];

    double traza = 0;
    for (int i = 0; i < n; ++i)
        traza += A[(size_t) (i * n + i)];
    const double ridge = std::max (1.0e-12, traza / n * 1.0e-6);

    // Mínimos cuadrados no negativos por conjunto activo (n es chico).
    std::vector<bool> activa ((size_t) n, true);
    for (int i = 0; i < n; ++i)
        if (A[(size_t) (i * n + i)] <= 1.0e-12)
            activa[(size_t) i] = false;

    for (int vuelta = 0; vuelta < n + 1; ++vuelta)
    {
        std::vector<int> idx;
        for (int i = 0; i < n; ++i)
            if (activa[(size_t) i])
                idx.push_back (i);
        const int m = (int) idx.size();
        std::fill (g.begin(), g.end(), 0.0);
        if (m == 0)
            break;

        std::vector<double> M ((size_t) (m * (m + 1)));
        for (int r = 0; r < m; ++r)
        {
            for (int c = 0; c < m; ++c)
                M[(size_t) (r * (m + 1) + c)] = A[(size_t) (idx[(size_t) r] * n + idx[(size_t) c])] + (r == c ? ridge : 0.0);
            M[(size_t) (r * (m + 1) + m)] = b[(size_t) idx[(size_t) r]];
        }
        // Gauss con pivoteo parcial
        for (int col = 0; col < m; ++col)
        {
            int piv = col;
            for (int r = col + 1; r < m; ++r)
                if (std::abs (M[(size_t) (r * (m + 1) + col)]) > std::abs (M[(size_t) (piv * (m + 1) + col)]))
                    piv = r;
            if (piv != col)
                for (int c = 0; c <= m; ++c)
                    std::swap (M[(size_t) (col * (m + 1) + c)], M[(size_t) (piv * (m + 1) + c)]);
            const double d = M[(size_t) (col * (m + 1) + col)];
            if (std::abs (d) < 1.0e-30)
                continue;
            for (int r = 0; r < m; ++r)
            {
                if (r == col)
                    continue;
                const double fct = M[(size_t) (r * (m + 1) + col)] / d;
                for (int c = col; c <= m; ++c)
                    M[(size_t) (r * (m + 1) + c)] -= fct * M[(size_t) (col * (m + 1) + c)];
            }
        }
        bool negativa = false;
        for (int r = 0; r < m; ++r)
        {
            const double d = M[(size_t) (r * (m + 1) + r)];
            const double v = std::abs (d) > 1.0e-30 ? M[(size_t) (r * (m + 1) + m)] / d : 0.0;
            g[(size_t) idx[(size_t) r]] = v;
            if (v < 0)
            {
                activa[(size_t) idx[(size_t) r]] = false;
                negativa = true;
            }
        }
        if (! negativa)
            break;
    }
    for (auto& x : g)
        x = std::max (0.0, x);
    return g;
}

} // namespace

std::vector<double> Investigacion::estimarGanancias (const std::vector<std::vector<Espectro>>& pistas,
                                                     const std::vector<Espectro>& master, int bin0, int bin1)
{
    return mcnn ((int) pistas.size(), master.size(),
                 [&] (int i, size_t f, int k) { return pistas[(size_t) i][f][(size_t) k]; },
                 [&] (int i, size_t f) { return ! pistas[(size_t) i][f].empty(); },
                 [&] (size_t f, int k) { return master[f][(size_t) k]; },
                 [&] (size_t f) { return ! master[f].empty(); }, bin0, bin1);
}

std::vector<double> Investigacion::estimarGanancias (const std::vector<std::vector<Espectro>>& medio,
                                                     const std::vector<std::vector<Espectro>>& lado,
                                                     const std::vector<Espectro>& masterMedio,
                                                     const std::vector<Espectro>& masterLado,
                                                     float signo, int bin0, int bin1)
{
    return mcnn ((int) medio.size(), masterMedio.size(),
                 [&] (int i, size_t f, int k)
                 {
                     const auto& l = lado[(size_t) i][f];
                     return medio[(size_t) i][f][(size_t) k] + (l.empty() ? std::complex<float>() : signo * l[(size_t) k]);
                 },
                 [&] (int i, size_t f) { return ! medio[(size_t) i][f].empty(); },
                 [&] (size_t f, int k)
                 {
                     const auto& l = masterLado[f];
                     return masterMedio[f][(size_t) k] + (l.empty() ? std::complex<float>() : signo * l[(size_t) k]);
                 },
                 [&] (size_t f) { return ! masterMedio[f].empty(); }, bin0, bin1);
}

std::vector<double> Investigacion::proyectar (const std::vector<std::vector<Espectro>>& pistas,
                                              const std::vector<Espectro>& master, const std::vector<double>& ganancias,
                                              const std::vector<bool>& validos, int bin0, int bin1)
{
    std::vector<double> aporte (pistas.size(), 0.0);
    double energia = 0;
    for (size_t f = 0; f < master.size(); ++f)
    {
        if (master[f].empty() || ! validos[f])
            continue;
        for (int k = bin0; k <= bin1; ++k)
        {
            const auto m = master[f][(size_t) k];
            energia += (double) std::norm (m);
            for (size_t i = 0; i < pistas.size(); ++i)
            {
                if (pistas[i][f].empty())
                    continue;
                const auto x = pistas[i][f][(size_t) k];
                aporte[i] += ganancias[i] * (double) (x.real() * m.real() + x.imag() * m.imag());
            }
        }
    }
    for (auto& a : aporte)
        a = energia > 0 ? 100.0 * a / energia : 0.0;
    return aporte;
}

namespace
{
juce::String rangoHz (float lo, float hi)
{
    auto sinUnidad = [] (float hz)
    {
        if (hz >= 1000.0f)
            return juce::String (hz / 1000.0f, std::abs (hz / 1000.0f - std::round (hz / 1000.0f)) < 0.05f ? 0 : 1).replaceCharacter ('.', ',');
        return juce::String (juce::roundToInt (hz));
    };
    const juce::String unidad = hi >= 1000.0f ? " kHz" : " Hz";
    if ((lo >= 1000.0f) == (hi >= 1000.0f))
        return T ("entre ") + sinUnidad (lo) + " y " + sinUnidad (hi) + unidad;
    return T ("entre ") + textoHz (lo) + " y " + textoHz (hi);
}

juce::String porcentajeTexto (float p)
{
    const int r = juce::roundToInt (p);
    return (r < 0 ? T ("−") : juce::String()) + juce::String (std::abs (r)) + "%";
}

// ============================================================================
// Síntomas estéreo: "Se cae en mono" y "Pega en el limitador"

struct Caso
{
    double sr;
    const std::vector<Espectro>& master;
    const std::vector<Espectro>& masterLado;
    const std::vector<std::vector<Espectro>>& pistas;
    const std::vector<std::vector<Espectro>>& pistasLado;
    const std::vector<bus::Meta>& metas;
    const std::vector<int>& lugares;
    const std::vector<bool>& validos;
    int bAncho0, bAncho1;
};

std::complex<float> binDeEn (const Espectro& e, int k)
{
    return e.empty() ? std::complex<float>() : e[(size_t) k];
}

juce::String nombreDe (const bus::Meta& m)
{
    return m.nombre.isNotEmpty() ? m.nombre : T ("Pista");
}

float redondearMedio (float db)
{
    return std::round (db * 2.0f) / 2.0f;
}

/** Espectro promedio del master en la ventana (para el análisis forense). */
void espectroForense (const Caso& c, Veredicto& v, bool tambienMono)
{
    std::vector<double> estereo ((size_t) bus::kBins, 0.0), mono ((size_t) bus::kBins, 0.0);
    int nv = 0;
    for (size_t f = 0; f < c.master.size(); ++f)
    {
        if (! c.validos[f])
            continue;
        ++nv;
        for (int k = 0; k < bus::kBins; ++k)
        {
            const double m = std::norm (c.master[f][(size_t) k]);
            mono[(size_t) k] += m;
            estereo[(size_t) k] += m + std::norm (binDeEn (c.masterLado[f], k));
        }
    }
    v.espectroDb.resize ((size_t) bus::kBins);
    for (int k = 0; k < bus::kBins; ++k)
        v.espectroDb[(size_t) k] = aDb (estereo[(size_t) k] / std::max (1, nv));
    if (tambienMono)
    {
        v.espectroMonoDb.resize ((size_t) bus::kBins);
        for (int k = 0; k < bus::kBins; ++k)
            v.espectroMonoDb[(size_t) k] = aDb (mono[(size_t) k] / std::max (1, nv));
    }
}

/** Faders de cada lado (fader + paneo, que mueve L y R por separado). */
void gananciasEstereo (const Caso& c, std::vector<double>& gL, std::vector<double>& gR)
{
    gL = Investigacion::estimarGanancias (c.pistas, c.pistasLado, c.master, c.masterLado, 1.0f, c.bAncho0, c.bAncho1);
    gR = Investigacion::estimarGanancias (c.pistas, c.pistasLado, c.master, c.masterLado, -1.0f, c.bAncho0, c.bAncho1);
}

void ordenar (Veredicto& v)
{
    std::sort (v.sospechosos.begin(), v.sospechosos.end(),
               [] (const Sospechoso& a, const Sospechoso& b) { return a.porcentaje > b.porcentaje; });
}

juce::String listaPorcentajes (const Veredicto& v, const juce::String& sufijo)
{
    juce::StringArray partes;
    for (auto& s : v.sospechosos)
        if (s.papel != Papel::coartada && std::abs (s.porcentaje) >= 1.0f)
            partes.add (nombreDe (s.meta) + " " + T ("—") + " " + porcentajeTexto (s.porcentaje) + sufijo);
    return partes.isEmpty() ? T ("nadie aporta") : partes.joinIntoString (T (" · "));
}

/*  SE CAE EN MONO. Al sumar a mono, cada bin queda en |M|² (M = (L+R)/2). Lo que no
    se cancela queda en max(|M|², |S|²): un instrumento al centro tiene S = 0 y uno
    paneado a un costado tiene |S| = |M|, así que ninguno de los dos "pierde" nada.
    Lo que se pierde por cancelación es max(0, |S|² − |M|²): polaridad dada vuelta,
    ensanchadores con retardo (filtro peine), reverbs muy decorrelacionadas.
    Eso se reparte entre las pistas proyectando, como siempre: Re(S_i S*) − Re(M_i M*),
    con el medio y el lateral de cada pista después de su fader y su paneo. */
constexpr float kPerdidaGrave = 2.0f;    // una mezcla abierta pero sana pierde menos que esto en mono
constexpr float kPerdidaMonoSolo = 3.0f; // en modo automático, desde acá se cae en mono
constexpr float kVozSola = 40.0f;        // en modo automático, % de su banda que la voz tiene que tener mientras canta
constexpr float kPicoSolo = 3.0f;        // en modo automático, picos desde acá (dBFS): el limitador ya se come los golpes

/** La banda (de una octava) del master que más pierde por cancelación al sumar a mono. */
struct BandaMono
{
    float lo = 0, hi = 0;
    float perdidaDb = 0; // cuánto baja la banda en mono
    float fraccion = 0;  // energía de la banda / la de la banda más fuerte
};

BandaMono peorBandaMono (const std::vector<Espectro>& master, const std::vector<Espectro>& masterLado,
                         const std::vector<bool>& validos, double sr)
{
    const float bordes[] = { 40, 80, 160, 320, 640, 1280, 2560, 5120, 10240, 16000 };
    const double techo = sr * 0.45;
    struct Banda { float lo, hi; double queda, mono, energia; };
    std::vector<Banda> bandas;
    double energiaMax = 0;
    for (size_t b = 0; b + 1 < std::size (bordes); ++b)
    {
        if (bordes[b] >= techo)
            break;
        Banda banda { bordes[b], (float) std::min ((double) bordes[b + 1], techo), 0, 0, 0 };
        const int k0 = binDe (banda.lo, sr), k1 = binDe (banda.hi, sr);
        for (size_t f = 0; f < master.size(); ++f)
        {
            if (! validos[f])
                continue;
            for (int k = k0; k <= k1; ++k)
            {
                const double m = std::norm (master[f][(size_t) k]);
                const double s = std::norm (binDeEn (masterLado[f], k));
                banda.mono += m;
                banda.queda += std::max (m, s);
                banda.energia += m + s;
            }
        }
        energiaMax = std::max (energiaMax, banda.energia);
        bandas.push_back (banda);
    }

    auto perdida = [] (const Banda& b) { return b.queda > 0 ? std::min (40.0f, aDb (b.queda) - aDb (b.mono)) : 0.0f; };
    int peor = -1;
    for (int b = 0; b < (int) bandas.size(); ++b)
        if (bandas[(size_t) b].energia >= energiaMax * 1.0e-3 && (peor < 0 || perdida (bandas[(size_t) b]) > perdida (bandas[(size_t) peor])))
            peor = b;
    if (peor < 0)
        peor = 0;

    BandaMono r;
    if (bandas.empty())
        return r;
    const auto& banda = bandas[(size_t) peor];
    r.lo = banda.lo;
    r.hi = banda.hi;
    r.perdidaDb = perdida (banda);
    r.fraccion = energiaMax > 0 ? (float) (banda.energia / energiaMax) : 0.0f;
    return r;
}

void investigarMono (const Caso& c, Veredicto& v)
{
    std::vector<double> gL, gR;
    gananciasEstereo (c, gL, gR);
    espectroForense (c, v, true);

    const auto banda = peorBandaMono (c.master, c.masterLado, c.validos, c.sr);
    v.info.loHz = banda.lo;
    v.info.hiHz = banda.hi;
    v.perdidaMonoDb = banda.perdidaDb;
    v.fraccionBanda = banda.fraccion;
    const bool hayProblema = v.perdidaMonoDb >= kPerdidaGrave;

    const int k0 = binDe (banda.lo, c.sr), k1 = binDe (banda.hi, c.sr);
    const size_t n = c.pistas.size();
    std::vector<double> aporte (n, 0.0), energia (n, 0.0), cruce (n, 0.0), medioPropio (n, 0.0), ladoPropio (n, 0.0);
    double perdidaTotal = 0, energiaMaster = 0, energiaLadoMaster = 0;
    for (size_t f = 0; f < c.master.size(); ++f)
    {
        if (! c.validos[f])
            continue;
        for (int k = k0; k <= k1; ++k)
        {
            const auto mm = c.master[f][(size_t) k];
            const auto sm = binDeEn (c.masterLado[f], k);
            const double q = (double) std::norm (sm) - (double) std::norm (mm);
            energiaMaster += std::norm (mm) + std::norm (sm);
            energiaLadoMaster += std::norm (sm);
            if (q > 0)
                perdidaTotal += q;
            for (size_t i = 0; i < n; ++i)
            {
                if (c.pistas[i][f].empty())
                    continue;
                const auto mi = c.pistas[i][f][(size_t) k];
                const auto si = binDeEn (c.pistasLado[i][f], k);
                medioPropio[i] += std::norm (mi);
                ladoPropio[i] += std::norm (si);
                const float a = (float) (0.5 * (gL[i] + gR[i])), d = (float) (0.5 * (gL[i] - gR[i]));
                const auto m2 = a * mi + d * si, s2 = d * mi + a * si; // después del fader y el paneo
                energia[i] += std::norm (m2) + std::norm (s2);
                cruce[i] += std::abs (s2) * std::abs (sm);
                if (q > 0)
                    aporte[i] += (double) (s2.real() * sm.real() + s2.imag() * sm.imag())
                               - (double) (m2.real() * mm.real() + m2.imag() * mm.imag());
            }
        }
    }

    float suma = 0;
    for (size_t i = 0; i < n; ++i)
    {
        Sospechoso s;
        s.lugar = c.lugares[i];
        s.meta = c.metas[i];
        s.ganancia = (float) (0.5 * (gL[i] + gR[i]));
        s.porcentaje = perdidaTotal > 0 ? (float) (100.0 * aporte[i] / perdidaTotal) : 0.0f;
        s.energiaRelDb = aDb (energia[i]) - aDb (energiaMaster);
        s.coincidencia = (energia[i] > 0 && energiaLadoMaster > 0) ? (float) juce::jlimit (0.0, 1.0, cruce[i] / std::sqrt (energia[i] * energiaLadoMaster)) : 0.0f;
        suma += s.porcentaje;
        v.sospechosos.push_back (s);
    }
    v.sinTestigo = perdidaTotal > 0 ? 100.0f - suma : 0.0f;
    ordenar (v);

    bool hayCulpable = false;
    for (auto& s : v.sospechosos)
    {
        const auto i = (size_t) std::distance (c.lugares.begin(), std::find (c.lugares.begin(), c.lugares.end(), s.lugar));
        if (s.energiaRelDb < -30.0f || s.ganancia <= 0.0f)
            s.papel = Papel::coartada;
        else if (hayProblema && s.porcentaje >= 20.0f && ! hayCulpable)
        {
            s.papel = Papel::culpable;
            hayCulpable = true;
        }
        else if (hayProblema && s.porcentaje >= 5.0f)
            s.papel = Papel::complice;
        else
            s.papel = Papel::inocente; // en negativo: lo que sostiene el mono (el centro)

        const bool merece = (s.papel == Papel::culpable || s.papel == Papel::complice) && s.porcentaje >= 12.0f;
        if (! merece)
            continue;

        const auto nombre = nombreDe (s.meta);
        const double propio = medioPropio[i] + ladoPropio[i];
        const float correlacion = propio > 0 ? (float) ((medioPropio[i] - ladoPropio[i]) / propio) : 1.0f;
        if (s.meta.rol == bus::rolVictima)
        {
            s.sentencia = T ("La voz: el doblador o ensanchador de su cadena se cancela en mono. Sacalo o achicale el ancho ")
                        + rangoHz (banda.lo, banda.hi) + ".";
        }
        else if (ladoPropio[i] < medioPropio[i] * 1.0e-4)
        {
            s.sentencia = nombre + T (": suena en mono, pero se cancela con otra pista paneada. Revisá la polaridad de una de las dos.");
        }
        else if (correlacion < -0.5f)
        {
            s.datos.activa = true;
            s.datos.tipo = bus::tipoPolaridad;
            s.datos.condicion = bus::condSiempre;
            s.sentencia = nombre + T (": un canal tiene la polaridad dada vuelta. Le doy vuelta el derecho.");
        }
        else
        {
            const float db = redondearMedio (-juce::jlimit (3.0f, 12.0f, s.porcentaje / 100.0f * 12.0f));
            s.datos.activa = true;
            s.datos.tipo = bus::tipoLados;
            s.datos.condicion = bus::condSiempre;
            s.datos.loHz = banda.lo;
            s.datos.hiHz = banda.hi;
            s.datos.db = db;
            s.sentencia = nombre + T (": le achico el estéreo ") + textoDb (db) + " " + rangoHz (banda.lo, banda.hi)
                        + T (" (el centro queda igual).");
        }
    }

    juce::String t;
    t << v.info.nombre.toUpperCase() << " (" << rangoHz (banda.lo, banda.hi) << "):\n";
    if (hayProblema)
    {
        t << T ("al sumar los canales se pierden ") << textoDb (v.perdidaMonoDb).trimCharactersAtStart (T ("−"))
          << T (" por cancelación.\n") << listaPorcentajes (v, {});
        if (std::abs (v.sinTestigo) >= 5.0f)
            t << T ("\nSin testigo: ") << porcentajeTexto (v.sinTestigo) << T (" (pistas sin Testigo, o procesos del master antes del Detective).");
    }
    else
    {
        t << T ("la mezcla aguanta en mono. Lo peor está ahí y pierde ") << textoDb (v.perdidaMonoDb).trimCharactersAtStart (T ("−"))
          << T (" (hasta ") << textoDb (kPerdidaGrave) << T (" es normal en una mezcla abierta).");
    }
    v.informe = t;
}

/** Cuadro a tiempo: las 1024 muestras centrales (donde la ventana de Hann pesa más
    de la mitad), sin la ventana. Los cuadros se solapan a la mitad, así que las
    partes centrales de cuadros seguidos cubren la línea de tiempo sin huecos. */
class ATiempo
{
public:
    ATiempo() : fft (bus::kOrdenFft), trabajo ((size_t) bus::kTamFft * 2)
    {
        for (int k = 0; k < bus::kSalto; ++k)
        {
            const int j = k + bus::kSalto / 2;
            inversa[(size_t) k] = 1.0f / (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) j / (float) bus::kTamFft));
        }
    }

    /** Devuelve kSalto muestras (ceros si el espectro está vacío). */
    const float* operator() (const Espectro& e)
    {
        if (e.empty())
        {
            std::fill (salida.begin(), salida.end(), 0.0f);
            return salida.data();
        }
        std::fill (trabajo.begin(), trabajo.end(), 0.0f);
        for (int k = 0; k < bus::kBins; ++k)
        {
            trabajo[(size_t) (2 * k)] = e[(size_t) k].real();
            trabajo[(size_t) (2 * k + 1)] = e[(size_t) k].imag();
        }
        fft.performRealOnlyInverseTransform (trabajo.data());
        for (int k = 0; k < bus::kSalto; ++k)
            salida[(size_t) k] = trabajo[(size_t) (k + bus::kSalto / 2)] * inversa[(size_t) k];
        return salida.data();
    }

private:
    juce::dsp::FFT fft;
    std::vector<float> trabajo;
    std::array<float, bus::kSalto> inversa {}, salida {};
};

/*  PEGA EN EL LIMITADOR. El limitador reacciona a las muestras más altas de cada
    canal. Se reconstruye la forma de onda del master y de cada pista (después de
    su fader y paneo) y, en las muestras que quedan a menos de 2 dB del pico, se
    reparte el pico entre las pistas: Σ x_i · m / Σ m². Es exacto y suma 100. */
/** El master a tiempo (izquierda y derecha) con su pico y su promedio. */
struct PicosMaster
{
    std::vector<std::vector<float>> izquierda, derecha;
    float pico = 0;
    double rms = 0;

    float picoDb() const { return juce::Decibels::gainToDecibels (pico, -100.0f); }
    float crestaDb() const { return rms > 0 ? (float) (20.0 * std::log10 (pico / rms)) : 0.0f; }
};

PicosMaster medirPicos (const std::vector<Espectro>& master, const std::vector<Espectro>& masterLado,
                        const std::vector<bool>& validos, ATiempo& aTiempo)
{
    PicosMaster r;
    const size_t F = master.size();
    r.izquierda.resize (F);
    r.derecha.resize (F);
    double sumaCuadrados = 0;
    int muestras = 0;
    for (size_t f = 0; f < F; ++f)
    {
        if (! validos[f])
            continue;
        auto& mL = r.izquierda[f];
        auto& mR = r.derecha[f];
        mL.assign ((size_t) bus::kSalto, 0.0f);
        mR.assign ((size_t) bus::kSalto, 0.0f);
        std::copy_n (aTiempo (master[f]), bus::kSalto, mL.begin());
        const float* lado = aTiempo (masterLado[f]);
        for (int k = 0; k < bus::kSalto; ++k)
        {
            const float m = mL[(size_t) k];
            mL[(size_t) k] = m + lado[k];
            mR[(size_t) k] = m - lado[k];
            r.pico = std::max ({ r.pico, std::abs (mL[(size_t) k]), std::abs (mR[(size_t) k]) });
            sumaCuadrados += (double) mL[(size_t) k] * mL[(size_t) k] + (double) mR[(size_t) k] * mR[(size_t) k];
            muestras += 2;
        }
    }
    r.rms = std::sqrt (sumaCuadrados / std::max (1, muestras));
    return r;
}

void investigarPicos (const Caso& c, Veredicto& v)
{
    std::vector<double> gL, gR;
    gananciasEstereo (c, gL, gR);
    espectroForense (c, v, false);
    v.info.hiHz = (float) std::min (20000.0, c.sr * 0.45);

    ATiempo aTiempo;
    const size_t F = c.master.size();
    const auto picos = medirPicos (c.master, c.masterLado, c.validos, aTiempo);
    const auto& mL = picos.izquierda;
    const auto& mR = picos.derecha;
    const float pico = picos.pico;
    v.picoDb = picos.picoDb();
    v.crestaDb = picos.crestaDb();
    const float umbral = pico * desdeDbAGanancia (-2.0f);

    const size_t n = c.pistas.size();
    std::vector<double> aporte (n, 0.0), energia (n, 0.0);
    double denominador = 0, energiaMaster = 0;
    std::vector<float> xL ((size_t) bus::kSalto);
    for (size_t f = 0; f < F; ++f)
    {
        if (! c.validos[f])
            continue;
        for (int k = 0; k < bus::kSalto; ++k)
            energiaMaster += (double) mL[f][(size_t) k] * mL[f][(size_t) k] + (double) mR[f][(size_t) k] * mR[f][(size_t) k];

        bool hayPico = false;
        for (int k = 0; k < bus::kSalto && ! hayPico; ++k)
            hayPico = std::abs (mL[f][(size_t) k]) >= umbral || std::abs (mR[f][(size_t) k]) >= umbral;

        for (size_t i = 0; i < n; ++i)
        {
            if (c.pistas[i][f].empty())
                continue;
            std::copy_n (aTiempo (c.pistas[i][f]), bus::kSalto, xL.begin());
            const float* lado = aTiempo (c.pistasLado[i][f]);
            for (int k = 0; k < bus::kSalto; ++k)
            {
                const double l = gL[i] * (xL[(size_t) k] + lado[k]);
                const double r = gR[i] * (xL[(size_t) k] - lado[k]);
                energia[i] += l * l + r * r;
                if (! hayPico)
                    continue;
                if (std::abs (mL[f][(size_t) k]) >= umbral)
                    aporte[i] += l * mL[f][(size_t) k];
                if (std::abs (mR[f][(size_t) k]) >= umbral)
                    aporte[i] += r * mR[f][(size_t) k];
            }
        }
        if (hayPico)
            for (int k = 0; k < bus::kSalto; ++k)
            {
                if (std::abs (mL[f][(size_t) k]) >= umbral) denominador += (double) mL[f][(size_t) k] * mL[f][(size_t) k];
                if (std::abs (mR[f][(size_t) k]) >= umbral) denominador += (double) mR[f][(size_t) k] * mR[f][(size_t) k];
            }
    }

    float suma = 0;
    for (size_t i = 0; i < n; ++i)
    {
        Sospechoso s;
        s.lugar = c.lugares[i];
        s.meta = c.metas[i];
        s.ganancia = (float) (0.5 * (gL[i] + gR[i]));
        s.porcentaje = denominador > 0 ? (float) (100.0 * aporte[i] / denominador) : 0.0f;
        s.energiaRelDb = aDb (energia[i]) - aDb (energiaMaster);
        // Huella: cuánto pesa en los picos comparado con lo que pesa en el promedio.
        const double pesoPromedio = energiaMaster > 0 ? energia[i] / energiaMaster : 0.0;
        s.coincidencia = (float) juce::jlimit (0.0, 1.0, (s.porcentaje / 100.0) / std::max (0.01, pesoPromedio + s.porcentaje / 100.0));
        suma += s.porcentaje;
        v.sospechosos.push_back (s);
    }
    v.sinTestigo = denominador > 0 ? 100.0f - suma : 0.0f;
    ordenar (v);

    bool hayCulpable = false;
    for (auto& s : v.sospechosos)
    {
        if (s.energiaRelDb < -30.0f || s.ganancia <= 0.0f)
            s.papel = Papel::coartada;
        else if (s.porcentaje >= 20.0f && ! hayCulpable)
        {
            s.papel = Papel::culpable;
            hayCulpable = true;
        }
        else if (s.porcentaje >= 5.0f)
            s.papel = Papel::complice;
        else if (s.porcentaje <= -5.0f)
            s.papel = Papel::cancela;
        else
            s.papel = Papel::inocente;

        const bool merece = (s.papel == Papel::culpable || s.papel == Papel::complice) && s.porcentaje >= 12.0f;
        if (! merece)
            continue;
        if (s.meta.rol == bus::rolVictima)
        {
            s.sentencia = T ("La voz: le falta un compresor rápido o un limitador suave en su cadena.");
            continue;
        }
        const float db = redondearMedio (-juce::jlimit (2.0f, 6.0f, s.porcentaje / 100.0f * 6.0f));
        s.datos.activa = true;
        s.datos.tipo = bus::tipoTransitorios;
        s.datos.condicion = bus::condSiempre;
        s.datos.db = db;
        s.sentencia = nombreDe (s.meta) + T (": le bajo el ataque a los golpes ") + textoDb (db) + T (" (el cuerpo queda igual).");
    }

    juce::String t;
    t << v.info.nombre.toUpperCase() << T (":\nlos picos llegan a ") << juce::String (v.picoDb, 1).replaceCharacter ('.', ',').replace ("-", T ("−"))
      << T (" dBFS, ") << textoDb (v.crestaDb).trimCharactersAtStart (T ("−")) << T (" sobre el promedio.\n")
      << listaPorcentajes (v, T (" de los picos"));
    if (std::abs (v.sinTestigo) >= 5.0f)
        t << T ("\nSin testigo: ") << porcentajeTexto (v.sinTestigo) << T (" (pistas sin Testigo, o procesos del master antes del Detective).");
    v.informe = t;
}
} // namespace

Veredicto Investigacion::investigar (bus::Comisaria& c, int lugarDet, Sintoma pedido, const CodigoPenal& codigo, double segundos)
{
    Veredicto v;
    if (! c.ok() || lugarDet < 0)
    {
        v.error = T ("No pude abrir la comisaría (memoria compartida).");
        return v;
    }

    const auto metaDet = c.leerMeta (lugarDet);
    const double sr = metaDet.sampleRate > 0 ? metaDet.sampleRate : 48000.0;
    v.sampleRate = sr;

    const int64_t K = c.ultimoCuadro (lugarDet);
    if (K == std::numeric_limits<int64_t>::min())
    {
        v.error = T ("Todavía no escuché nada en el master. Dale play y volvé a marcar.");
        return v;
    }
    v.posFin = K * bus::kSalto;

    const int totalCuadros = bus::kFrames - 8;               // para estimar faders
    const int cuadrosVentana = juce::jlimit (2, totalCuadros, (int) std::lround (segundos * sr / bus::kSalto));

    // El lateral sólo hace falta para los síntomas estéreo (y ocupa memoria). El del
    // master se lee también en modo automático, para medir mono y picos.
    auto esEstereo = [] (Sintoma x) { return x == Sintoma::caeEnMono || x == Sintoma::limitador; };
    const bool conLadoMaster = esEstereo (pedido) || pedido == Sintoma::automatico;
    auto leerLado = [&] (int lugar, int64_t idx) -> Espectro
    {
        std::vector<float> re ((size_t) bus::kBins), im ((size_t) bus::kBins), lre ((size_t) bus::kBins), lim ((size_t) bus::kBins);
        if (! c.leerCuadro (lugar, idx, re.data(), im.data(), lre.data(), lim.data()))
            return {};
        Espectro e ((size_t) bus::kBins);
        for (int k = 0; k < bus::kBins; ++k)
            e[(size_t) k] = { lre[(size_t) k], lim[(size_t) k] };
        return e;
    };

    auto leer = [&] (int lugar, int64_t idx) -> Espectro
    {
        std::vector<float> re ((size_t) bus::kBins), im ((size_t) bus::kBins);
        if (! c.leerCuadro (lugar, idx, re.data(), im.data()))
            return {};
        Espectro e ((size_t) bus::kBins);
        for (int k = 0; k < bus::kBins; ++k)
            e[(size_t) k] = { re[(size_t) k], im[(size_t) k] };
        return e;
    };

    std::vector<Espectro> master ((size_t) totalCuadros), masterLado ((size_t) totalCuadros);
    for (int f = 0; f < totalCuadros; ++f)
    {
        master[(size_t) f] = leer (lugarDet, K - totalCuadros + 1 + f);
        if (conLadoMaster && ! master[(size_t) f].empty())
            masterLado[(size_t) f] = leerLado (lugarDet, K - totalCuadros + 1 + f);
    }

    int cuadrosMaster = 0;
    for (int f = totalCuadros - cuadrosVentana; f < totalCuadros; ++f)
        if (! master[(size_t) f].empty())
            ++cuadrosMaster;
    if (cuadrosMaster < cuadrosVentana / 2)
    {
        v.error = T ("El master no sonó lo suficiente en los últimos segundos.");
        return v;
    }

    // Ventana de análisis: los últimos "segundos".
    std::vector<bool> validos ((size_t) totalCuadros, false);
    for (int f = totalCuadros - cuadrosVentana; f < totalCuadros; ++f)
        validos[(size_t) f] = ! master[(size_t) f].empty();

    // Síntoma automático. Primero lo que está mal en cualquier género: la mezcla que
    // se cae en mono, o picos que pasan 0 dBFS por 3 dB o más (el Detective va primero
    // en el master, así que ahí todavía no actuó el limitador: tendría que bajarlos
    // eso, y se nota en los golpes). Esto se decide sólo con el master, antes de leer
    // las pistas, porque los síntomas estéreo necesitan también su lateral.
    Sintoma sintoma = pedido;
    if (sintoma == Sintoma::automatico)
    {
        const auto mono = peorBandaMono (master, masterLado, validos, sr);
        ATiempo aTiempo;
        const auto picos = medirPicos (master, masterLado, validos, aTiempo);
        v.perdidaMonoDb = mono.perdidaDb;
        v.picoDb = picos.picoDb();
        v.crestaDb = picos.crestaDb();
        const float gravedadMono = mono.fraccion >= 0.05f ? mono.perdidaDb - kPerdidaMonoSolo : -1.0f;
        const float gravedadPicos = v.picoDb - kPicoSolo;
        if (gravedadMono >= 0.0f || gravedadPicos >= 0.0f)
        {
            sintoma = gravedadMono >= gravedadPicos ? Sintoma::caeEnMono : Sintoma::limitador;
            v.excesoDb = sintoma == Sintoma::caeEnMono ? mono.perdidaDb : v.picoDb;
        }
        v.sintomaAutomatico = true;
    }

    const bool conLado = esEstereo (sintoma);

    // Testigos y Víctima que estaban sonando (los testigos de la cadena de la voz no
    // cuentan: su audio ya llega al master a través de la Víctima).
    std::vector<int> lugares;
    std::vector<bus::Meta> metas;
    std::vector<std::vector<Espectro>> pistas, pistasLado;
    int lugarVictima = -1;
    for (int i = 0; i < bus::kSlots; ++i)
    {
        if (i == lugarDet)
            continue;
        auto m = c.leerMeta (i);
        if (! m.vivo || (m.rol != bus::rolTestigo && m.rol != bus::rolVictima))
            continue;
        if (m.rol == bus::rolTestigo && m.posicion == bus::posCadenaVoz)
            continue;

        std::vector<Espectro> p ((size_t) totalCuadros), pl ((size_t) totalCuadros);
        int presentes = 0;
        for (int f = 0; f < totalCuadros; ++f)
        {
            if (master[(size_t) f].empty())
                continue;
            p[(size_t) f] = leer (i, K - totalCuadros + 1 + f);
            if (conLado && ! p[(size_t) f].empty())
                pl[(size_t) f] = leerLado (i, K - totalCuadros + 1 + f);
            if (! p[(size_t) f].empty())
                ++presentes;
        }
        if (presentes < totalCuadros / 4)
            continue;

        if (m.rol == bus::rolVictima)
            lugarVictima = (int) lugares.size();
        lugares.push_back (i);
        metas.push_back (m);
        pistas.push_back (std::move (p));
        pistasLado.push_back (std::move (pl));
    }

    if (pistas.empty())
    {
        v.error = T ("No hay testigos. Poné un Testigo último en cada pista (y en los retornos de reverb y delay).");
        return v;
    }

    // Faders estimados con todo el anillo (≈4 s), banda ancha.
    const int bAncho0 = binDe (40, sr), bAncho1 = binDe (std::min (16000.0, sr * 0.45), sr);
    const auto ganancias = estimarGanancias (pistas, master, bAncho0, bAncho1);

    // Cuadros donde la voz canta: tiene energía en la banda (a 20 dB de su máximo).
    auto cuadrosConVoz = [&] (int k0, int k1)
    {
        std::vector<bool> canta ((size_t) totalCuadros, false);
        if (lugarVictima < 0)
            return canta;
        std::vector<double> energiaVoz ((size_t) totalCuadros, 0.0);
        double maxVoz = 0;
        for (int f = 0; f < totalCuadros; ++f)
        {
            if (! validos[(size_t) f] || pistas[(size_t) lugarVictima][(size_t) f].empty())
                continue;
            for (int k = k0; k <= k1; ++k)
                energiaVoz[(size_t) f] += std::norm (pistas[(size_t) lugarVictima][(size_t) f][(size_t) k]);
            maxVoz = std::max (maxVoz, energiaVoz[(size_t) f]);
        }
        for (int f = 0; f < totalCuadros; ++f)
            canta[(size_t) f] = validos[(size_t) f] && energiaVoz[(size_t) f] > maxVoz * 0.01;
        return canta;
    };

    // Segunda etapa del automático, ya con las pistas: si la voz no es dueña de su
    // propia banda mientras canta, la tapan. Si no, la banda que más se pasa de la
    // pendiente esperada para el código penal.
    if (sintoma == Sintoma::automatico)
    {
        bool tapada = false;
        if (lugarVictima < 0)
            v.vozEnSuBanda = -1.0f;
        else
        {
            const auto info = infoSintoma (Sintoma::tapaLaVoz);
            const int k0 = binDe (info.loHz, sr), k1 = binDe (info.hiHz, sr);
            const auto canta = cuadrosConVoz (k0, k1);
            if (std::find (canta.begin(), canta.end(), true) != canta.end())
            {
                const auto partes = proyectar (pistas, master, ganancias, canta, k0, k1);
                v.vozEnSuBanda = (float) partes[(size_t) lugarVictima];
                tapada = v.vozEnSuBanda < kVozSola;
            }
        }
        if (tapada)
        {
            sintoma = Sintoma::tapaLaVoz;
            const float voz = juce::jmax (1.0f, v.vozEnSuBanda);
            v.excesoDb = 10.0f * std::log10 ((100.0f - voz) / voz); // cuánto más fuerte suena el resto
        }
        else
        {
            auto densidad = [&] (float lo, float hi)
            {
                double e = 0;
                const int b0 = binDe (lo, sr), b1 = binDe (hi, sr);
                for (size_t f = 0; f < master.size(); ++f)
                    if (validos[f])
                        for (int k = b0; k <= b1; ++k)
                            e += std::norm (master[f][(size_t) k]);
                return aDb (e) - 10.0f * std::log10 (std::max (0.1f, std::log2 (hi / lo)));
            };
            // Línea de referencia: pendiente del género, ajustada al nivel de la mezcla.
            double suma = 0;
            int n = 0;
            for (float oct = 62.5f; oct <= 8000.0f; oct *= 2.0f)
            {
                suma += densidad (oct / 1.414f, oct * 1.414f) - codigo.pendienteDbOct * std::log2 (oct / 1000.0f);
                ++n;
            }
            const double base = suma / n;
            float peor = -1000.0f;
            for (auto s : { Sintoma::barro, Sintoma::chillido, Sintoma::sibilancia, Sintoma::retumbe })
            {
                const auto info = infoSintoma (s);
                const float centro = std::sqrt (info.loHz * info.hiHz);
                const float exceso = densidad (info.loHz, info.hiHz) - (float) (base + codigo.pendienteDbOct * std::log2 (centro / 1000.0f));
                if (exceso > peor)
                {
                    peor = exceso;
                    sintoma = s;
                }
            }
            v.excesoDb = peor;
        }
    }

    v.sintoma = sintoma;
    v.info = infoSintoma (sintoma);

    if (sintoma == Sintoma::caeEnMono || sintoma == Sintoma::limitador)
    {
        const Caso caso { sr, master, masterLado, pistas, pistasLado, metas, lugares, validos, bAncho0, bAncho1 };
        if (sintoma == Sintoma::caeEnMono)
            investigarMono (caso, v);
        else
            investigarPicos (caso, v);
        if (v.sintomaAutomatico)
        {
            const int fin = v.informe.indexOf (":\n");
            const auto porque = sintoma == Sintoma::caeEnMono
                                  ? T (" · detectado solo, se pierden ") + textoDb (v.perdidaMonoDb).trimCharactersAtStart (T ("−")) + T (" en mono")
                                  : T (" · detectado solo, los picos pasan 0 dBFS por ") + textoDb (v.picoDb).trimCharactersAtStart (T ("−"));
            if (fin >= 0)
                v.informe = v.informe.substring (0, fin) + porque + v.informe.substring (fin);
        }
        int usados = 0;
        for (auto x : validos)
            usados += x ? 1 : 0;
        v.cuadrosUsados = usados;
        v.ok = true;
        return v;
    }

    const int b0 = binDe (v.info.loHz, sr), b1 = binDe (std::min ((double) v.info.hiHz, sr * 0.45), sr);

    // "Tapa la voz": sólo los cuadros donde la voz canta.
    if (sintoma == Sintoma::tapaLaVoz)
    {
        if (lugarVictima < 0)
        {
            v.error = T ("Para \"Tapa la voz\" necesito la Víctima en la voz principal.");
            return v;
        }
        const auto canta = cuadrosConVoz (b0, b1);
        int quedan = 0;
        for (int f = 0; f < totalCuadros; ++f)
        {
            validos[(size_t) f] = canta[(size_t) f];
            quedan += validos[(size_t) f] ? 1 : 0;
        }
        if (quedan == 0)
        {
            v.error = T ("La voz no cantó en los últimos segundos.");
            return v;
        }
    }

    const auto aportes = proyectar (pistas, master, ganancias, validos, b0, b1);

    double energiaMaster = 0;
    for (size_t f = 0; f < master.size(); ++f)
        if (validos[f])
            for (int k = b0; k <= b1; ++k)
                energiaMaster += std::norm (master[f][(size_t) k]);

    {
        std::vector<double> prom ((size_t) bus::kBins, 0.0);
        double total = 0;
        int nv = 0;
        for (size_t f = 0; f < master.size(); ++f)
        {
            if (! validos[f])
                continue;
            ++nv;
            for (int k = 0; k < bus::kBins; ++k)
            {
                const double pw = std::norm (master[f][(size_t) k]);
                prom[(size_t) k] += pw;
                if (k >= bAncho0 && k <= bAncho1)
                    total += pw;
            }
        }
        v.espectroDb.resize ((size_t) bus::kBins);
        for (int k = 0; k < bus::kBins; ++k)
            v.espectroDb[(size_t) k] = aDb (prom[(size_t) k] / std::max (1, nv));
        v.fraccionBanda = total > 0 ? (float) (energiaMaster / total) : 0.0f;
    }

    for (size_t i = 0; i < pistas.size(); ++i)
    {
        Sospechoso s;
        s.lugar = lugares[i];
        s.meta = metas[i];
        s.ganancia = (float) ganancias[i];
        s.porcentaje = (float) aportes[i];

        double e = 0, cruce = 0, em = 0;
        for (size_t f = 0; f < master.size(); ++f)
        {
            if (! validos[f] || pistas[i][f].empty())
                continue;
            for (int k = b0; k <= b1; ++k)
            {
                const double a = std::abs (pistas[i][f][(size_t) k]) * ganancias[i];
                const double m = std::abs (master[f][(size_t) k]);
                e += a * a;
                cruce += a * m;
                em += m * m;
            }
        }
        s.energiaRelDb = aDb (e) - aDb (energiaMaster);
        s.coincidencia = (e > 0 && em > 0) ? (float) (cruce / std::sqrt (e * em)) : 0.0f;
        v.sospechosos.push_back (s);
    }

    std::sort (v.sospechosos.begin(), v.sospechosos.end(),
               [] (const Sospechoso& a, const Sospechoso& b) { return a.porcentaje > b.porcentaje; });

    float suma = 0;
    bool hayCulpable = false;
    for (auto& s : v.sospechosos)
    {
        suma += s.porcentaje;
        const bool esVoz = s.meta.rol == bus::rolVictima;
        if (sintoma == Sintoma::tapaLaVoz && esVoz)
            s.papel = Papel::victima;
        else if (s.energiaRelDb < -30.0f || s.ganancia <= 0.0f)
            s.papel = Papel::coartada;
        else if (s.porcentaje >= 20.0f && ! hayCulpable)
        {
            s.papel = Papel::culpable;
            hayCulpable = true;
        }
        else if (s.porcentaje >= 5.0f)
            s.papel = Papel::complice;
        else if (s.porcentaje <= -5.0f)
            s.papel = Papel::cancela;
        else
            s.papel = Papel::inocente;

        // Sentencia
        const bool merece = (s.papel == Papel::culpable || s.papel == Papel::complice) && s.porcentaje >= 12.0f;
        if (! merece)
            continue;

        const auto nombre = s.meta.nombre.isNotEmpty() ? s.meta.nombre : T ("Pista");
        if (esVoz)
        {
            s.sentencia = sintoma == Sintoma::sibilancia || sintoma == Sintoma::chillido
                            ? T ("La voz misma: abrí la Sala de evidencias de la Víctima y dictá la sentencia ahí.")
                            : T ("La voz: revisá su EQ en ") + rangoHz (v.info.loHz, v.info.hiHz) + ".";
            continue;
        }

        float db = -juce::jlimit (1.5f, 6.0f, s.porcentaje / 100.0f * 8.0f);
        db = std::round (db * 2.0f) / 2.0f;
        s.datos.activa = true;
        s.datos.db = db;
        s.datos.loHz = v.info.loHz;
        s.datos.hiHz = v.info.hiHz;
        s.datos.condicion = v.info.condicion;

        if (sintoma == Sintoma::sibilancia)
        {
            s.datos.hiHz = (float) std::min (16000.0, sr * 0.45);
            if (s.meta.posicion == bus::posRetorno)
                s.sentencia = nombre + T (": le saco las eses a la reverb, ") + textoDb (db) + T (" arriba de 5 kHz en cada ese.");
            else
                s.sentencia = nombre + T (": recorte cortito de ") + textoDb (db) + T (" arriba de 5 kHz, sólo cuando cae sobre una ese.");
        }
        else
        {
            s.sentencia = nombre + ": " + textoDb (db) + " " + rangoHz (v.info.loHz, v.info.hiHz);
            if (v.info.condicion == bus::condMientrasCanta)
                s.sentencia << T (", sólo mientras canta");
            s.sentencia << ".";
        }
    }
    v.sinTestigo = 100.0f - suma;

    int usados = 0;
    for (auto x : validos)
        usados += x ? 1 : 0;
    v.cuadrosUsados = usados;

    // Informe a máquina
    juce::String t;
    t << v.info.nombre.toUpperCase() << " (" << rangoHz (v.info.loHz, v.info.hiHz) << ")";
    if (v.sintomaAutomatico && sintoma == Sintoma::tapaLaVoz)
        t << T (" · detectado solo, la voz es sólo el ") << juce::roundToInt (v.vozEnSuBanda) << T ("% de su banda mientras canta");
    else if (v.sintomaAutomatico)
        t << T (" · detectado solo, ") << textoDb (v.excesoDb, 1, true) << T (" sobre lo esperado para ") << codigo.nombre;
    t << ":\n";
    juce::StringArray partes;
    for (auto& s : v.sospechosos)
        if (s.papel != Papel::coartada && s.papel != Papel::victima && std::abs (s.porcentaje) >= 1.0f)
            partes.add ((s.meta.nombre.isNotEmpty() ? s.meta.nombre : T ("Pista")) + " " + T ("—") + " " + porcentajeTexto (s.porcentaje));
    t << (partes.isEmpty() ? T ("nadie aporta en esa banda") : partes.joinIntoString (T (" · ")));
    if (std::abs (v.sinTestigo) >= 5.0f)
        t << T ("\nSin testigo: ") << porcentajeTexto (v.sinTestigo)
          << T (" (pistas sin Testigo, o procesos del master antes del Detective).");
    v.informe = t;
    v.ok = true;
    return v;
}

} // namespace culpable
