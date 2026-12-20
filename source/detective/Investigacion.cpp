#include "Investigacion.h"

#include "../core/Cuadrador.h"

namespace culpable
{

InfoSintoma infoSintoma (Sintoma s)
{
    switch (s)
    {
        case Sintoma::barro:        return { T ("Barro"), T ("quién acumula en los medios graves"), 250.0f, 500.0f, bus::condSiempre };
        case Sintoma::chillido:     return { T ("Chillido"), T ("quién vuelve áspera la zona de 2 a 5 kHz"), 2000.0f, 5000.0f, bus::condMientrasCanta };
        case Sintoma::sibilancia:   return { T ("Sibilancia"), T ("si las eses son de la voz, de los coros, de la reverb o de los platos"), 5000.0f, 10000.0f, bus::condEnEses };
        case Sintoma::retumbe:      return { T ("Retumbe"), T ("quién hace que los graves se amontonen"), 40.0f, 160.0f, bus::condSiempre };
        case Sintoma::tapaLaVoz:    return { T ("Tapa la voz"), T ("quién ocupa las bandas de la voz justo cuando canta"), 1000.0f, 4000.0f, bus::condMientrasCanta, true };
        case Sintoma::caeEnMono:    return { T ("Se cae en mono"), T ("qué pista se cancela al sumar a mono"), 100.0f, 8000.0f, bus::condSiempre };
        case Sintoma::limitador:    return { T ("Pega en el limitador"), T ("qué pista provoca los golpes que aplasta el limitador"), 30.0f, 16000.0f, bus::condSiempre };
        case Sintoma::asfixia:      return { T ("Asfixia"), T ("cuánto espacio le deja el instrumental a la voz entre 1 y 4 kHz"), 1000.0f, 4000.0f, bus::condMientrasCanta, true };
        case Sintoma::fuegoAmigo:   return { T ("Fuego amigo"), T ("reverbs que se comen la frase siguiente y coros que le ganan a la voz"), 300.0f, 4000.0f, bus::condMientrasCanta, true };
        case Sintoma::suplantacion: return { T ("Suplantación de identidad"), T ("un instrumento que toca en el registro de la voz mientras canta"), 120.0f, 2500.0f, bus::condMientrasCanta, true };
        case Sintoma::celular:      return { T ("Prueba en el celular"), T ("cómo queda la mezcla por el parlante de un celu"), 500.0f, 11000.0f, bus::condSiempre };
        default: break;
    }
    return { T ("Automático"), T ("Culpable elige el síntoma"), 0, 0, bus::condSiempre };
}

juce::String nombrePapel (Papel p)
{
    switch (p)
    {
        case Papel::culpable:   return T ("CULPABLE");
        case Papel::complice:   return T ("Cómplice");
        case Papel::cancela:    return T ("Se cancela");
        case Papel::inocente:   return T ("Inocente");
        case Papel::coartada:   return T ("Coartada confirmada");
        case Papel::victima:    return T ("Víctima");
        case Papel::desaparece: return T ("Desaparece");
    }
    return {};
}

float Investigacion::picoEnBanda (const std::vector<float>& espectroDb, double sr, float lo, float hi, float pendienteDbOct)
{
    const float centro = std::sqrt (lo * hi);
    if (espectroDb.empty())
        return centro;
    const int k0 = std::max (1, binDe (lo, sr)), k1 = std::min ((int) espectroDb.size() - 1, binDe (hi, sr));
    // Se suaviza un sexto de octava para no caer en un armónico suelto.
    float mejor = -1.0e9f, hz = centro;
    int kMejor = -1;
    for (int k = k0; k <= k1; ++k)
    {
        const double f = (double) k * sr / bus::kTamFft;
        const int a = std::max (1, (int) (k / 1.06)), b = std::min ((int) espectroDb.size() - 1, (int) (k * 1.06) + 1);
        double e = 0;
        for (int j = a; j <= b; ++j)
            e += std::pow (10.0, espectroDb[(size_t) j] / 10.0);
        const float nivel = aDb (e / (b - a + 1)) - pendienteDbOct * (float) std::log2 (f / 1000.0);
        if (nivel > mejor)
        {
            mejor = nivel;
            kMejor = k;
        }
    }
    // Afinado: el bin más alto alrededor de lo elegido.
    if (kMejor > 0)
    {
        int kPico = kMejor;
        for (int j = std::max (k0, (int) (kMejor / 1.06)); j <= std::min (k1, (int) (kMejor * 1.06) + 1); ++j)
            if (espectroDb[(size_t) j] > espectroDb[(size_t) kPico])
                kPico = j;
        hz = (float) ((double) kPico * sr / bus::kTamFft);
    }
    // Redondeo como en una perilla: 10 Hz abajo de 1 kHz, 100 Hz arriba.
    return hz < 1000.0f ? std::round (hz / 10.0f) * 10.0f : std::round (hz / 100.0f) * 100.0f;
}

eq::Propuesta Investigacion::propuestaParaLaVoz (Sintoma s, float porcentajeVoz, float picoHz, float db)
{
    eq::Propuesta p;
    switch (s)
    {
        case Sintoma::barro:
            p.personalidad = eq::consola;
            p.movimientos.push_back ({ eq::conMediosGraves, picoHz, db, 1.4f });
            break;
        case Sintoma::chillido:
            // Corte angosto donde raspa: la Consola, con Q proporcional.
            p.personalidad = eq::consola;
            p.movimientos.push_back ({ eq::conMediosAgudos, picoHz, db, 2.0f });
            break;
        case Sintoma::retumbe:
            p.personalidad = eq::consola;
            p.movimientos.push_back ({ eq::conPasaAltos, 90.0f, 0.0f, 0.7f });
            break;
        case Sintoma::tapaLaVoz:
        {
            // Que pase por encima: presencia y aire con la Lámpara, que suben sin raspar.
            const float sube = std::round (juce::jlimit (1.0f, 3.0f, (60.0f - porcentajeVoz) / 10.0f) * 2.0f) / 2.0f;
            p.personalidad = eq::lampara;
            p.movimientos.push_back ({ eq::lamMedios, juce::jlimit (1500.0f, 4000.0f, picoHz), sube, 0.7f });
            p.movimientos.push_back ({ eq::lamAire, 10000.0f, sube, 0.6f });
            break;
        }
        case Sintoma::sibilancia: // las eses se tratan en la línea de la Víctima
        case Sintoma::caeEnMono:
        case Sintoma::limitador:
        case Sintoma::asfixia:
        case Sintoma::fuegoAmigo:
        case Sintoma::suplantacion:
        case Sintoma::celular:
        case Sintoma::automatico:
        case Sintoma::cantidad:
            return p;
    }
    p.activa = true;
    return p;
}


std::vector<double> Investigacion::estimarGanancias (const std::vector<std::vector<Espectro>>& pistas,
                                                     const std::vector<Espectro>& master, int bin0, int bin1)
{
    const int n = (int) pistas.size();
    std::vector<double> g ((size_t) n, 1.0);
    if (n == 0)
        return g;

    // A_ij = Re Σ X_i X_j*, b_i = Re Σ X_i M*
    std::vector<double> A ((size_t) (n * n), 0.0), b ((size_t) n, 0.0);
    for (size_t f = 0; f < master.size(); ++f)
    {
        if (master[f].empty())
            continue;
        for (int k = bin0; k <= bin1; ++k)
        {
            const auto m = master[f][(size_t) k];
            for (int i = 0; i < n; ++i)
            {
                if (pistas[(size_t) i][f].empty())
                    continue;
                const auto xi = pistas[(size_t) i][f][(size_t) k];
                b[(size_t) i] += (double) (xi.real() * m.real() + xi.imag() * m.imag());
                for (int j = i; j < n; ++j)
                {
                    if (pistas[(size_t) j][f].empty())
                        continue;
                    const auto xj = pistas[(size_t) j][f][(size_t) k];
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


std::vector<double> Investigacion::proyectar (const std::vector<std::vector<Espectro>>& pistas,
                                              const std::vector<Espectro>& master, const std::vector<double>& ganancias,
                                              const std::vector<bool>& validos, int bin0, int bin1,
                                              const std::vector<float>* peso)
{
    std::vector<double> aporte (pistas.size(), 0.0);
    double energia = 0;
    for (size_t f = 0; f < master.size(); ++f)
    {
        if (master[f].empty() || f >= validos.size() || ! validos[f])
            continue;
        for (int k = bin0; k <= bin1; ++k)
        {
            const double w = peso != nullptr ? (double) (*peso)[(size_t) k] : 1.0;
            const auto m = master[f][(size_t) k];
            energia += w * (double) std::norm (m);
            for (size_t i = 0; i < pistas.size(); ++i)
            {
                if (pistas[i][f].empty())
                    continue;
                const auto x = pistas[i][f][(size_t) k];
                aporte[i] += w * ganancias[i] * (double) (x.real() * m.real() + x.imag() * m.imag());
            }
        }
    }
    for (auto& a : aporte)
        a = energia > 0 ? 100.0 * a / energia : 0.0;
    return aporte;
}

int Investigacion::retraso (const std::vector<Espectro>& a, const std::vector<Espectro>& b, const std::vector<bool>& usar,
                            double sr, float loHz, float hiHz, int maxMuestras, float* fuerza)
{
    const int b0 = std::max (1, binDe (loHz, sr)), b1 = binDe (hiHz, sr);
    std::vector<std::complex<double>> R ((size_t) bus::kBins);
    for (size_t f = 0; f < a.size() && f < b.size() && f < usar.size(); ++f)
    {
        if (! usar[f] || a[f].empty() || b[f].empty())
            continue;
        for (int k = b0; k <= b1; ++k)
            R[(size_t) k] += std::complex<double> (a[f][(size_t) k]) * std::conj (std::complex<double> (b[f][(size_t) k]));
    }

    // GCC-PHAT: sólo la fase de cada bin cuenta.
    std::vector<double> fase ((size_t) bus::kBins, 0.0);
    std::vector<bool> hay ((size_t) bus::kBins, false);
    int nb = 0;
    for (int k = b0; k <= b1; ++k)
    {
        if (std::abs (R[(size_t) k]) > 0)
        {
            fase[(size_t) k] = std::arg (R[(size_t) k]);
            hay[(size_t) k] = true;
            ++nb;
        }
    }
    if (fuerza != nullptr)
        *fuerza = 0.0f;
    if (nb == 0)
        return 0;

    maxMuestras = juce::jlimit (1, bus::kTamFft / 2 - 1, maxMuestras);
    double mejor = -1.0e9;
    int lag = 0;
    const double w0 = juce::MathConstants<double>::twoPi / bus::kTamFft;
    for (int l = -maxMuestras; l <= maxMuestras; ++l)
    {
        double s = 0;
        for (int k = b0; k <= b1; ++k)
            if (hay[(size_t) k])
                s += std::cos (fase[(size_t) k] + w0 * k * l);
        if (s > mejor)
        {
            mejor = s;
            lag = l;
        }
    }
    if (fuerza != nullptr)
        *fuerza = (float) (mejor / nb);
    return lag;
}

std::vector<float> Investigacion::pesoCelular (double sr)
{
    // Parlante chico: casi nada debajo de 500 Hz (24 dB/oct), se cae arriba de 11 kHz, y en mono.
    std::vector<float> p ((size_t) bus::kBins, 0.0f);
    for (int k = 1; k < bus::kBins; ++k)
    {
        const double f = k * sr / bus::kTamFft;
        const double hp = 1.0 / (1.0 + std::pow (500.0 / f, 8.0));
        const double lp = 1.0 / (1.0 + std::pow (f / 11000.0, 4.0));
        p[(size_t) k] = (float) (hp * lp);
    }
    return p;
}

namespace
{
juce::String sinUnidad (float hz)
{
    if (hz >= 1000.0f)
        return juce::String (hz / 1000.0f, std::abs (hz / 1000.0f - std::round (hz / 1000.0f)) < 0.05f ? 0 : 1).replaceCharacter ('.', ',');
    return juce::String (juce::roundToInt (hz));
}

juce::String rangoHz (float lo, float hi)
{
    const juce::String unidad = hi >= 1000.0f ? " kHz" : " Hz";
    if ((lo >= 1000.0f) == (hi >= 1000.0f))
        return T ("entre ") + sinUnidad (lo) + " y " + sinUnidad (hi) + unidad;
    return T ("entre ") + textoHz (lo) + " y " + textoHz (hi);
}

juce::String porcentajeTexto (float p)
{
    return juce::String (juce::roundToInt (p)) + "%";
}

juce::String nombreDe (const Sospechoso& s)
{
    return s.meta.nombre.isNotEmpty() ? s.meta.nombre : T ("Pista");
}

float medioDb (float db)
{
    return std::round (db * 2.0f) / 2.0f;
}

int contar (const std::vector<bool>& v)
{
    return (int) std::count (v.begin(), v.end(), true);
}

double energiaBanda (const Espectro& e, int b0, int b1)
{
    double x = 0;
    if (! e.empty())
        for (int k = b0; k <= b1; ++k)
            x += std::norm (e[(size_t) k]);
    return x;
}

/** Arma la lista de sospechosos con sus aportes y su huella en la banda. */
void medirSospechosos (const Ventana& w, Veredicto& v, const std::vector<double>& aportes,
                       const std::vector<bool>& validos, int b0, int b1)
{
    double energiaMaster = 0;
    for (size_t f = 0; f < w.master.size(); ++f)
        if (validos[f])
            energiaMaster += energiaBanda (w.master[f], b0, b1);

    for (size_t i = 0; i < w.pistas.size(); ++i)
    {
        Sospechoso s;
        s.lugar = w.lugares[i];
        s.pista = (int) i;
        s.meta = w.metas[i];
        s.ganancia = (float) w.ganancias[i];
        s.porcentaje = (float) aportes[i];

        double e = 0, cruce = 0, em = 0;
        for (size_t f = 0; f < w.master.size(); ++f)
        {
            if (! validos[f] || w.pistas[i][f].empty())
                continue;
            for (int k = b0; k <= b1; ++k)
            {
                const double a = std::abs (w.pistas[i][f][(size_t) k]) * w.ganancias[i];
                const double m = std::abs (w.master[f][(size_t) k]);
                e += a * a;
                cruce += a * m;
                em += m * m;
            }
        }
        s.energiaRelDb = aDb (e) - aDb (energiaMaster);
        s.coincidencia = (e > 0 && em > 0) ? (float) (cruce / std::sqrt (e * em)) : 0.0f;
        v.sospechosos.push_back (s);
    }
}

/** Espectro promedio del master (para dibujar) y qué parte de la energía cae en la banda. */
void espectroParaDibujar (const Ventana& w, Veredicto& v, const std::vector<bool>& validos, int b0, int b1,
                          const std::vector<float>* peso = nullptr)
{
    const int bAncho0 = binDe (40, w.sr), bAncho1 = binDe (std::min (16000.0, w.sr * 0.45), w.sr);
    std::vector<double> prom ((size_t) bus::kBins, 0.0);
    double total = 0, banda = 0;
    int nv = 0;
    for (size_t f = 0; f < w.master.size(); ++f)
    {
        if (! validos[f])
            continue;
        ++nv;
        for (int k = 0; k < bus::kBins; ++k)
        {
            const double pw = std::norm (w.master[f][(size_t) k]) * (peso != nullptr ? (*peso)[(size_t) k] : 1.0f);
            prom[(size_t) k] += pw;
            if (k >= bAncho0 && k <= bAncho1)
                total += pw;
            if (k >= b0 && k <= b1)
                banda += pw;
        }
    }
    v.espectroDb.resize ((size_t) bus::kBins);
    for (int k = 0; k < bus::kBins; ++k)
        v.espectroDb[(size_t) k] = aDb (prom[(size_t) k] / std::max (1, nv));
    v.fraccionBanda = total > 0 ? (float) (banda / total) : 0.0f;
    v.cuadrosUsados = nv;
}

int rango (Papel p)
{
    switch (p)
    {
        case Papel::culpable:   return 0;
        case Papel::complice:   return 1;
        case Papel::cancela:    return 2;
        case Papel::desaparece: return 2;
        case Papel::victima:    return 3;
        case Papel::inocente:   return 4;
        case Papel::coartada:   return 5;
    }
    return 6;
}

void ordenarPorPapel (Veredicto& v)
{
    std::stable_sort (v.sospechosos.begin(), v.sospechosos.end(), [] (const Sospechoso& a, const Sospechoso& b)
    {
        if (rango (a.papel) != rango (b.papel))
            return rango (a.papel) < rango (b.papel);
        return a.porcentaje > b.porcentaje;
    });
}

void cerrarSuma (Veredicto& v)
{
    float suma = 0;
    for (auto& s : v.sospechosos)
        suma += s.porcentaje;
    v.sinTestigo = 100.0f - suma;
}

juce::String listaAportes (const Veredicto& v, bool conNota = false)
{
    juce::StringArray partes;
    for (auto& s : v.sospechosos)
        if (s.papel != Papel::coartada && s.papel != Papel::victima && std::abs (s.porcentaje) >= 1.0f)
            partes.add (nombreDe (s) + " " + T ("—") + " " + porcentajeTexto (s.porcentaje)
                        + (conNota && s.nota.isNotEmpty() ? " (" + s.nota + ")" : juce::String()));
    return partes.isEmpty() ? T ("nadie aporta en esa banda") : partes.joinIntoString (T (" · "));
}

void papelClasico (Sospechoso& s, bool& hayCulpable, float umbralCulpable = 20.0f)
{
    if (s.energiaRelDb < -30.0f || s.ganancia <= 0.0f)
        s.papel = Papel::coartada;
    else if (s.porcentaje >= umbralCulpable && ! hayCulpable)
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
}

float espacioDe (float porcentajeVoz)
{
    const float resto = 100.0f - porcentajeVoz;
    return juce::jlimit (-30.0f, 30.0f, 10.0f * std::log10 (std::max (0.1f, porcentajeVoz) / std::max (0.1f, resto)));
}
} // namespace

// ---------------------------------------------------------------------------

Ventana Investigacion::leerVentana (bus::Comisaria& c, int lugarDet, double segundos)
{
    Ventana w;
    if (! c.ok() || lugarDet < 0)
    {
        w.error = T ("No pude abrir la comisaría (memoria compartida).");
        return w;
    }

    const auto metaDet = c.leerMeta (lugarDet);
    w.sr = metaDet.sampleRate > 0 ? metaDet.sampleRate : 48000.0;
    const double sr = w.sr;

    const int64_t K = c.ultimoCuadro (lugarDet);
    if (K == std::numeric_limits<int64_t>::min())
    {
        w.error = T ("Todavía no escuché nada en el master. Dale play y volvé a marcar.");
        return w;
    }
    w.K = K;
    w.total = bus::kFrames - 8; // para estimar faders
    w.cuadrosVentana = juce::jlimit (2, w.total, (int) std::lround (segundos * sr / bus::kSalto));

    std::vector<float> re ((size_t) bus::kBins), im ((size_t) bus::kBins), lre ((size_t) bus::kBinsLado), lim ((size_t) bus::kBinsLado);
    auto leer = [&] (int lugar, int64_t idx, Espectro& centro, Espectro& lado, float& pico)
    {
        bus::Comisaria::Extra ex;
        ex.ladoRe = lre.data();
        ex.ladoIm = lim.data();
        if (! c.leerCuadro (lugar, idx, re.data(), im.data(), ex))
            return false;
        centro.resize ((size_t) bus::kBins);
        for (int k = 0; k < bus::kBins; ++k)
            centro[(size_t) k] = { re[(size_t) k], im[(size_t) k] };
        if (ex.tieneLado)
        {
            lado.resize ((size_t) bus::kBinsLado);
            for (int k = 0; k < bus::kBinsLado; ++k)
                lado[(size_t) k] = { lre[(size_t) k], lim[(size_t) k] };
        }
        pico = ex.pico;
        return true;
    };

    w.master.resize ((size_t) w.total);
    w.masterLado.resize ((size_t) w.total);
    w.masterPico.assign ((size_t) w.total, 0.0f);
    for (int f = 0; f < w.total; ++f)
        leer (lugarDet, w.indice (f), w.master[(size_t) f], w.masterLado[(size_t) f], w.masterPico[(size_t) f]);

    int cuadrosMaster = 0;
    for (int f = w.total - w.cuadrosVentana; f < w.total; ++f)
        if (! w.master[(size_t) f].empty())
            ++cuadrosMaster;
    if (cuadrosMaster < w.cuadrosVentana / 2)
    {
        w.error = T ("El master no sonó lo suficiente en los últimos segundos.");
        return w;
    }

    // Testigos y Víctima que estaban sonando. Los testigos de la cadena de la voz no
    // cuentan (su audio ya llega al master a través de la Víctima); tampoco las pistas
    // que ya entran por un bus de su tipo (el bus las cuenta a todas juntas).
    std::array<bool, bus::cantidadTipos> hayBus {};
    for (int i = 0; i < bus::kSlots; ++i)
    {
        if (i == lugarDet)
            continue;
        const auto m = c.leerMeta (i);
        if (m.vivo && m.rol == bus::rolTestigo && m.posicion == bus::posBus && m.tipo > bus::tipoOtro && m.tipo < bus::cantidadTipos)
            hayBus[(size_t) m.tipo] = true;
    }
    for (int i = 0; i < bus::kSlots; ++i)
    {
        if (i == lugarDet)
            continue;
        auto m = c.leerMeta (i);
        if (! m.vivo || (m.rol != bus::rolTestigo && m.rol != bus::rolVictima))
            continue;
        if (m.rol == bus::rolTestigo && m.posicion == bus::posCadenaVoz)
            continue;
        if (m.rol == bus::rolTestigo && m.posicion == bus::posPista && m.tipo > bus::tipoOtro && m.tipo < bus::cantidadTipos
            && hayBus[(size_t) m.tipo])
        {
            w.dentroDeBus.add (m.nombre);
            continue;
        }

        std::vector<Espectro> p ((size_t) w.total), l ((size_t) w.total);
        std::vector<float> pk ((size_t) w.total, 0.0f);
        int presentes = 0;
        for (int f = 0; f < w.total; ++f)
        {
            if (w.master[(size_t) f].empty())
                continue;
            if (leer (i, w.indice (f), p[(size_t) f], l[(size_t) f], pk[(size_t) f]))
                ++presentes;
        }
        if (presentes < w.total / 4)
            continue;

        if (m.rol == bus::rolVictima)
            w.victima = (int) w.lugares.size();
        w.lugares.push_back (i);
        w.metas.push_back (m);
        w.pistas.push_back (std::move (p));
        w.lados.push_back (std::move (l));
        w.picos.push_back (std::move (pk));
    }

    if (w.pistas.empty())
    {
        w.error = T ("No hay testigos. Poné un Testigo último en cada pista (y en los retornos de reverb y delay).");
        return w;
    }

    // Faders estimados con todo el anillo (≈4 s), banda ancha.
    const int bAncho0 = binDe (40, sr), bAncho1 = binDe (std::min (16000.0, sr * 0.45), sr);
    w.ganancias = estimarGanancias (w.pistas, w.master, bAncho0, bAncho1);

    w.enVentana.assign ((size_t) w.total, false);
    for (int f = w.total - w.cuadrosVentana; f < w.total; ++f)
        w.enVentana[(size_t) f] = ! w.master[(size_t) f].empty();
    w.ok = true;
    return w;
}

std::vector<bool> Investigacion::cantando (const Ventana& w, float loHz, float hiHz)
{
    std::vector<bool> r ((size_t) w.total, false);
    if (! w.ok || w.victima < 0)
        return r;
    const int b0 = binDe (loHz, w.sr), b1 = binDe (hiHz, w.sr);
    std::vector<double> e ((size_t) w.total, 0.0);
    double maximo = 0;
    for (int f = 0; f < w.total; ++f)
    {
        if (! w.enVentana[(size_t) f])
            continue;
        e[(size_t) f] = energiaBanda (w.pistas[(size_t) w.victima][(size_t) f], b0, b1);
        maximo = std::max (maximo, e[(size_t) f]);
    }
    for (int f = 0; f < w.total; ++f)
        r[(size_t) f] = w.enVentana[(size_t) f] && maximo > 0 && e[(size_t) f] > maximo * 0.01;
    return r;
}

float Investigacion::exceso (const Ventana& w, Sintoma s, const CodigoPenal& codigo, float* loHz, float* hiHz)
{
    if (! w.ok)
        return -100.0f;
    const double sr = w.sr;
    const auto& validos = w.enVentana;

    switch (s)
    {
        case Sintoma::barro:
        case Sintoma::chillido:
        case Sintoma::sibilancia:
        case Sintoma::retumbe:
        {
            auto densidad = [&] (float lo, float hi)
            {
                double e = 0;
                const int b0 = binDe (lo, sr), b1 = binDe (hi, sr);
                for (size_t f = 0; f < w.master.size(); ++f)
                    if (validos[f])
                        e += energiaBanda (w.master[f], b0, b1);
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
            const auto info = infoSintoma (s);
            const float centro = std::sqrt (info.loHz * info.hiHz);
            if (loHz != nullptr) *loHz = info.loHz;
            if (hiHz != nullptr) *hiHz = info.hiHz;
            return densidad (info.loHz, info.hiHz) - (float) (base + codigo.pendienteDbOct * std::log2 (centro / 1000.0f));
        }

        case Sintoma::caeEnMono:
        {
            // Cuánto pierde cada octava al sumar a mono, más allá de los 3 dB de algo
            // descorrelacionado (una reverb ancha). Si L y R están en contrafase pierde mucho más.
            struct Banda { float lo, hi, exc; double e; };
            std::vector<Banda> bandas;
            const int limite = bus::kBinsLado - 1;
            for (float c = 62.5f; c <= 8000.0f; c *= 2.0f)
            {
                const int b0 = binDe (c / 1.414f, sr), b1 = std::min (binDe (c * 1.414f, sr), limite);
                if (b1 <= b0)
                    break;
                double M = 0, S = 0;
                for (size_t f = 0; f < w.master.size(); ++f)
                {
                    if (! validos[f])
                        continue;
                    M += energiaBanda (w.master[f], b0, b1);
                    S += energiaBanda (w.masterLado[f], b0, b1);
                }
                const float exc = (M + S) > 0 ? -3.0f - (float) (10.0 * std::log10 (std::max (1.0e-12, M / (M + S)))) : -100.0f;
                bandas.push_back ({ c / 1.414f, c * 1.414f, std::min (30.0f, exc), M + S });
            }
            double maxE = 0;
            for (auto& b : bandas)
                maxE = std::max (maxE, b.e);
            int peor = -1;
            for (int i = 0; i < (int) bandas.size(); ++i)
            {
                if (bandas[(size_t) i].e < maxE * 1.0e-3)
                    bandas[(size_t) i].exc = -100.0f; // casi no suena: no importa
                if (peor < 0 || bandas[(size_t) i].exc > bandas[(size_t) peor].exc)
                    peor = i;
            }
            if (peor < 0)
                return -100.0f;

            // Pista por pista: una pista que se oye en la banda (a menos de 12 dB del master)
            // y se cancela sola al sumar a mono, aunque el resto de la banda la tape.
            float peorPista = -100.0f;
            std::vector<float> excPista;
            for (size_t i = 0; i < w.pistas.size(); ++i)
            {
                std::vector<float> exc (bandas.size(), -100.0f);
                const double g2 = w.ganancias[i] * w.ganancias[i];
                for (size_t b = 0; b < bandas.size(); ++b)
                {
                    const int b0 = binDe (bandas[b].lo, sr), b1 = std::min (binDe (bandas[b].hi, sr), limite);
                    double Mi = 0, Si = 0;
                    for (size_t f = 0; f < w.master.size(); ++f)
                    {
                        if (! validos[f])
                            continue;
                        Mi += energiaBanda (w.pistas[i][f], b0, b1);
                        Si += energiaBanda (w.lados[i][f], b0, b1);
                    }
                    if (Si <= 1.4 * Mi || bandas[b].e <= 0 || g2 * (Mi + Si) < bandas[b].e * 0.063)
                        continue; // no se cancela (correlación > -0,17) o casi no se oye
                    exc[b] = std::min (30.0f, -3.0f - (float) (10.0 * std::log10 (std::max (1.0e-12, Mi / (Mi + Si)))));
                }
                for (size_t b = 0; b < exc.size(); ++b)
                    if (exc[b] > peorPista)
                    {
                        peorPista = exc[b];
                        excPista = exc;
                    }
            }

            const bool porPista = peorPista > bandas[(size_t) peor].exc;
            auto excDe = [&] (int b) { return porPista ? excPista[(size_t) b] : bandas[(size_t) b].exc; };
            if (porPista)
                for (int b = 0; b < (int) bandas.size(); ++b)
                    if (excPista[(size_t) b] >= peorPista)
                        peor = b;
            int a = peor, z = peor;
            while (a > 0 && excDe (a - 1) > 1.0f) --a;
            while (z + 1 < (int) bandas.size() && excDe (z + 1) > 1.0f) ++z;
            if (loHz != nullptr) *loHz = bandas[(size_t) a].lo;
            if (hiHz != nullptr) *hiHz = std::min (bandas[(size_t) z].hi, (float) (sr / 4.0 * 0.98));
            return excDe (peor);
        }

        case Sintoma::asfixia:
        {
            if (w.victima < 0)
                return -100.0f;
            const auto canta = cantando (w);
            if (contar (canta) < 2)
                return -100.0f;
            const auto a = proyectar (w.pistas, w.master, w.ganancias, canta, binDe (1000, sr), binDe (4000, sr));
            if (loHz != nullptr) *loHz = 1000.0f;
            if (hiHz != nullptr) *hiHz = 4000.0f;
            return codigo.espacioDb - espacioDe ((float) a[(size_t) w.victima]);
        }

        default:
            break;
    }
    return -100.0f;
}

Veredicto Investigacion::investigar (bus::Comisaria& c, int lugarDet, Sintoma pedido, const CodigoPenal& codigo, double segundos)
{
    return analizar (leerVentana (c, lugarDet, segundos), pedido, codigo);
}

// --- Los análisis, uno por síntoma o delito ----------------------------------
namespace
{
using I = Investigacion;

/** Barro, chillido, sibilancia, retumbe y "tapa la voz": quién llena la banda. */
void analizarBanda (const Ventana& w, Veredicto& v, const CodigoPenal& codigo)
{
    const double sr = w.sr;
    const auto sintoma = v.sintoma;
    const int b0 = binDe (v.info.loHz, sr), b1 = binDe (std::min ((double) v.info.hiHz, sr * 0.45), sr);
    auto validos = sintoma == Sintoma::tapaLaVoz ? I::cantando (w, v.info.loHz, v.info.hiHz) : w.enVentana;
    if (contar (validos) == 0)
    {
        v.error = T ("La voz no cantó en los últimos segundos.");
        return;
    }

    const auto aportes = I::proyectar (w.pistas, w.master, w.ganancias, validos, b0, b1);
    medirSospechosos (w, v, aportes, validos, b0, b1);
    espectroParaDibujar (w, v, validos, b0, b1);
    std::sort (v.sospechosos.begin(), v.sospechosos.end(),
               [] (const Sospechoso& a, const Sospechoso& b) { return a.porcentaje > b.porcentaje; });

    bool hayCulpable = false;
    for (auto& s : v.sospechosos)
    {
        const bool esVoz = s.meta.rol == bus::rolVictima;
        if (sintoma == Sintoma::tapaLaVoz && esVoz)
        {
            s.papel = Papel::victima;
            // Si los demás se llevan mucho de su lugar, también se la ayuda a ella a pasar.
            if (s.porcentaje < 60.0f)
            {
                const float pico = I::picoEnBanda (v.espectroDb, sr, v.info.loHz, v.info.hiHz, codigo.pendienteDbOct);
                s.eq = I::propuestaParaLaVoz (sintoma, s.porcentaje, pico, 0.0f);
                s.sentencia = T ("La voz (en su EQ) · ") + s.eq.describir() + ".";
            }
            continue;
        }
        papelClasico (s, hayCulpable);

        const bool merece = (s.papel == Papel::culpable || s.papel == Papel::complice) && s.porcentaje >= 12.0f;
        if (! merece)
            continue;

        const auto nombre = nombreDe (s);
        const float db = medioDb (-juce::jlimit (1.5f, 6.0f, s.porcentaje / 100.0f * 8.0f));
        if (esVoz)
        {
            if (sintoma == Sintoma::sibilancia)
            {
                s.sentencia = T ("La voz misma: abrí la Víctima, elegí las eses en la línea y dictá la sentencia ahí.");
                continue;
            }
            // A la voz no se le recorta desde un Testigo: se le dicta un EQ en su escena del crimen.
            const float pico = I::picoEnBanda (v.espectroDb, sr, v.info.loHz, v.info.hiHz, codigo.pendienteDbOct);
            s.eq = I::propuestaParaLaVoz (sintoma, s.porcentaje, pico, db);
            s.sentencia = s.eq.activa ? T ("La voz (en su EQ) · ") + s.eq.describir() + "."
                                      : T ("La voz: revisá su EQ ") + rangoHz (v.info.loHz, v.info.hiHz) + ".";
            if (sintoma == Sintoma::chillido)
                s.sentencia << T (" Las asperezas puntuales, en la línea de la Víctima.");
            continue;
        }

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
    cerrarSuma (v);

    juce::String t;
    t << v.info.nombre.toUpperCase() << " (" << rangoHz (v.info.loHz, v.info.hiHz) << ")";
    if (v.sintomaAutomatico)
        t << T (" · detectado solo, ") << textoDb (v.excesoDb, 1, true) << T (" sobre lo esperado para ") << codigo.nombre;
    t << ":\n" << listaAportes (v);
    if (std::abs (v.sinTestigo) >= 5.0f)
        t << T ("\nSin testigo: ") << porcentajeTexto (v.sinTestigo)
          << T (" (pistas sin Testigo, o procesos del master antes del Detective).");
    v.informe = t;
    v.ok = true;
}

/** Se cae en mono: el lado (L-R) del master, proyectado pista por pista. */
void analizarMono (const Ventana& w, Veredicto& v, const CodigoPenal& codigo)
{
    const double sr = w.sr;
    float lo = 100.0f, hi = 8000.0f;
    const float exc = I::exceso (w, Sintoma::caeEnMono, codigo, &lo, &hi);
    if (! v.sintomaAutomatico)
        v.excesoDb = exc;
    v.info.loHz = lo;
    v.info.hiHz = hi;
    const int b0 = binDe (lo, sr), b1 = std::min (binDe (hi, sr), bus::kBinsLado - 1);
    const auto& validos = w.enVentana;

    double eLado = 0, eTotal = 0, eCentro = 0;
    for (size_t f = 0; f < w.master.size(); ++f)
    {
        if (! validos[f])
            continue;
        eLado += energiaBanda (w.masterLado[f], b0, b1);
        eCentro += energiaBanda (w.master[f], b0, b1);
    }
    eTotal = eLado + eCentro;
    if (eLado <= eTotal * 1.0e-6)
    {
        v.error = T ("El master llega en mono: no hay nada que se cancele.");
        return;
    }

    std::vector<double> aportes (w.pistas.size(), 0.0);
    std::vector<double> centro (w.pistas.size(), 0.0), lado (w.pistas.size(), 0.0);
    for (size_t i = 0; i < w.pistas.size(); ++i)
    {
        for (size_t f = 0; f < w.master.size(); ++f)
        {
            if (! validos[f])
                continue;
            centro[i] += energiaBanda (w.pistas[i][f], b0, b1);
            const auto& L = w.lados[i][f];
            const auto& S = w.masterLado[f];
            if (L.empty())
                continue;
            lado[i] += energiaBanda (L, b0, b1);
            if (S.empty())
                continue;
            for (int k = b0; k <= b1; ++k)
                aportes[i] += (double) (L[(size_t) k].real() * S[(size_t) k].real() + L[(size_t) k].imag() * S[(size_t) k].imag());
        }
        aportes[i] = 100.0 * w.ganancias[i] * aportes[i] / eLado;
    }

    medirSospechosos (w, v, aportes, validos, b0, b1);
    espectroParaDibujar (w, v, validos, b0, b1);
    std::sort (v.sospechosos.begin(), v.sospechosos.end(),
               [] (const Sospechoso& a, const Sospechoso& b) { return a.porcentaje > b.porcentaje; });

    bool hayCulpable = false;
    for (auto& s : v.sospechosos)
    {
        const auto i = (size_t) s.pista;
        const double g2 = w.ganancias[i] * w.ganancias[i];
        s.energiaRelDb = aDb (g2 * (centro[i] + lado[i])) - aDb (eTotal);
        s.correlacion = (centro[i] + lado[i]) > 0 ? (float) ((centro[i] - lado[i]) / (centro[i] + lado[i])) : 1.0f;

        if (lado[i] <= 0)
        {
            s.papel = Papel::coartada;
            s.nota = T ("es mono");
            continue;
        }
        if (s.energiaRelDb < -30.0f)
        {
            s.papel = Papel::coartada;
            continue;
        }
        s.nota = T ("correlación ") + (s.correlacion < -0.005f ? T ("−") : juce::String())
               + juce::String (std::abs (s.correlacion), 2).replaceCharacter ('.', ',');
        if (s.correlacion < -0.15f && s.porcentaje >= 20.0f && ! hayCulpable)
        {
            s.papel = Papel::culpable;
            hayCulpable = true;
        }
        else if (s.correlacion < -0.15f && s.porcentaje >= 5.0f)
            s.papel = Papel::cancela;
        else
            s.papel = Papel::inocente;

        if (s.papel == Papel::culpable || s.papel == Papel::cancela)
        {
            // La sentencia cubre todas las octavas vecinas donde esta pista se cancela.
            float sLo = lo, sHi = hi;
            {
                struct Oct { float lo, hi; double M, S; };
                std::vector<Oct> oct;
                double maxE = 0;
                for (float c = 62.5f; c <= 8000.0f; c *= 2.0f)
                {
                    const int o0 = binDe (c / 1.414f, sr), o1 = std::min (binDe (c * 1.414f, sr), bus::kBinsLado - 1);
                    if (o1 <= o0)
                        break;
                    Oct o { c / 1.414f, c * 1.414f, 0, 0 };
                    for (size_t f = 0; f < w.master.size(); ++f)
                        if (validos[f])
                        {
                            o.M += energiaBanda (w.pistas[i][f], o0, o1);
                            o.S += energiaBanda (w.lados[i][f], o0, o1);
                        }
                    maxE = std::max (maxE, o.M + o.S);
                    oct.push_back (o);
                }
                auto cancela = [&] (size_t k) { return oct[k].S > 1.4 * oct[k].M && oct[k].M + oct[k].S >= maxE * 1.0e-3; };
                for (size_t k = 0; k < oct.size(); ++k)
                {
                    if (oct[k].hi <= lo || oct[k].lo >= hi || ! cancela (k))
                        continue;
                    size_t a = k, z = k;
                    while (a > 0 && cancela (a - 1)) --a;
                    while (z + 1 < oct.size() && cancela (z + 1)) ++z;
                    sLo = std::min (sLo, oct[a].lo);
                    sHi = std::max (sHi, std::min (oct[z].hi, (float) (sr / 4.0 * 0.98)));
                }
            }
            // Bajar el lado hasta que deje de cancelar (centro >= lado), con un dB de margen.
            const float corte = medioDb (juce::jlimit (-30.0f, -3.0f, (float) (10.0 * std::log10 (std::max (1.0e-9, centro[i]) / lado[i])) - 1.0f));
            s.datos.activa = true;
            s.datos.tipo = bus::sentAngostar;
            s.datos.condicion = bus::condSiempre;
            s.datos.loHz = sLo;
            s.datos.hiHz = sHi;
            s.datos.db = corte;
            s.sentencia = nombreDe (s) + T (": se cancela en mono ") + rangoHz (sLo, sHi) + " (" + s.nota
                        + T ("). Le angosto el estéreo ") + textoDb (corte) + T (" en esa banda.");
        }
    }
    ordenarPorPapel (v);
    cerrarSuma (v);

    const float perdida = 10.0f * std::log10 ((float) std::max (1.0e-12, eCentro / eTotal));
    juce::String t;
    t << T ("SE CAE EN MONO (") << rangoHz (lo, hi) << ")";
    if (v.sintomaAutomatico)
        t << T (" · detectado solo");
    t << ":\n";
    for (auto& s : v.sospechosos)
        if (s.papel == Papel::culpable || s.papel == Papel::cancela)
        {
            const float suya = 10.0f * std::log10 (std::max (1.0e-6f, (1.0f + s.correlacion) * 0.5f));
            t << nombreDe (s) << T (" pierde ") << textoDb (-suya).replace (" dB", "") << T (" dB al sumar a mono")
              << (suya < -12.0f ? T (" (casi desaparece)") : juce::String()) << ".\n";
        }
    t << T ("La banda entera pierde ") << textoDb (-perdida).replace (" dB", "")
      << T (" dB (lo normal es hasta 3 dB).\nLado del master: ") << listaAportes (v, true) << ".";
    if (std::none_of (v.sospechosos.begin(), v.sospechosos.end(), [] (const Sospechoso& s) { return s.papel == Papel::culpable || s.papel == Papel::cancela; }))
        t << T ("\nNadie se cancela: esta parte aguanta bien en mono.");
    if (std::abs (v.sinTestigo) >= 10.0f)
        t << T ("\nSin testigo: ") << porcentajeTexto (v.sinTestigo) << T (" (paneos del DAW o pistas sin Testigo).");
    v.informe = t;
    v.ok = true;
}

/** Pega en el limitador: quién está en los golpes más fuertes del master. */
void analizarLimitador (const Ventana& w, Veredicto& v, const CodigoPenal&)
{
    const double sr = w.sr;
    const auto& validos = w.enVentana;
    float maxP = 0;
    std::vector<float> picos;
    for (size_t f = 0; f < w.master.size(); ++f)
        if (validos[f] && w.masterPico[f] > 0)
        {
            maxP = std::max (maxP, w.masterPico[f]);
            picos.push_back (w.masterPico[f]);
        }
    if (picos.size() < 4)
    {
        v.error = T ("El master no sonó lo suficiente en los últimos segundos.");
        return;
    }
    std::nth_element (picos.begin(), picos.begin() + (long) picos.size() / 2, picos.end());
    const float mediana = picos[picos.size() / 2];

    std::vector<bool> golpes (w.master.size(), false), resto (w.master.size(), false);
    for (size_t f = 0; f < w.master.size(); ++f)
    {
        if (! validos[f])
            continue;
        const bool g = w.masterPico[f] >= maxP * 0.708f; // a menos de 3 dB del golpe más fuerte
        golpes[f] = g;
        resto[f] = ! g;
    }
    if (contar (resto) == 0)
        resto = golpes;

    v.excesoDb = 20.0f * std::log10 (maxP / std::max (1.0e-6f, mediana));
    v.info.loHz = 30.0f;
    v.info.hiHz = (float) std::min (16000.0, sr * 0.45);
    const int b0 = binDe (v.info.loHz, sr), b1 = binDe (v.info.hiHz, sr);
    const auto aG = I::proyectar (w.pistas, w.master, w.ganancias, golpes, b0, b1);
    const auto aR = I::proyectar (w.pistas, w.master, w.ganancias, resto, b0, b1);
    medirSospechosos (w, v, aG, golpes, b0, b1);
    espectroParaDibujar (w, v, golpes, b0, b1);
    std::sort (v.sospechosos.begin(), v.sospechosos.end(),
               [] (const Sospechoso& a, const Sospechoso& b) { return a.porcentaje > b.porcentaje; });

    bool hayCulpable = false;
    for (auto& s : v.sospechosos)
    {
        const auto i = (size_t) s.pista;
        s.nota = T ("en el resto ") + porcentajeTexto ((float) aR[i]);
        papelClasico (s, hayCulpable);
        if (! ((s.papel == Papel::culpable || s.papel == Papel::complice) && s.porcentaje >= 12.0f))
            continue;
        if (s.meta.rol == bus::rolVictima)
        {
            s.sentencia = T ("La voz: sus picos empujan al limitador. Compresión más rápida o un clipper suave en la voz.");
            continue;
        }
        // La octava donde esa pista pone más energía en los golpes.
        float mejorC = 62.5f;
        double mejorE = -1;
        for (float c = 31.25f; c <= 16000.0f && c * 1.414f < sr * 0.45; c *= 2.0f)
        {
            double e = 0;
            for (size_t f = 0; f < w.master.size(); ++f)
                if (golpes[f])
                    e += energiaBanda (w.pistas[i][f], binDe (c / 1.414f, sr), binDe (c * 1.414f, sr));
            if (e > mejorE)
            {
                mejorE = e;
                mejorC = c;
            }
        }
        const float db = medioDb (-juce::jlimit (1.5f, 4.0f, s.porcentaje / 100.0f * 5.0f));
        s.datos.activa = true;
        s.datos.tipo = bus::sentEq;
        s.datos.condicion = bus::condSiempre;
        s.datos.loHz = mejorC / 1.414f;
        s.datos.hiHz = mejorC * 1.414f;
        s.datos.db = db;
        s.sentencia = nombreDe (s) + ": " + textoDb (db) + " " + rangoHz (s.datos.loHz, s.datos.hiHz)
                    + T (", que es lo que empuja al limitador (también sirve un clipper o un compresor rápido en esa pista).");
    }
    cerrarSuma (v);

    juce::String t;
    t << T ("PEGA EN EL LIMITADOR:\nLos golpes están ") << textoDb (v.excesoDb).replace (" dB", "")
      << T (" dB arriba del resto (pico ") << textoDb (juce::Decibels::gainToDecibels (maxP, -100.0f))
      << T ("FS antes del limitador).\nEn los golpes: ") << listaAportes (v, true);
    v.informe = t;
    v.ok = true;
}

/** Asfixia: cuánto espacio le deja el instrumental a la voz entre 1 y 4 kHz. */
void analizarAsfixia (const Ventana& w, Veredicto& v, const CodigoPenal& codigo)
{
    const double sr = w.sr;
    const auto canta = I::cantando (w);
    if (contar (canta) < 2)
    {
        v.error = T ("La voz no cantó en los últimos segundos.");
        return;
    }
    const int b0 = binDe (1000, sr), b1 = binDe (4000, sr);
    const auto aportes = I::proyectar (w.pistas, w.master, w.ganancias, canta, b0, b1);
    const auto a1 = I::proyectar (w.pistas, w.master, w.ganancias, canta, b0, binDe (2000, sr));
    const auto a2 = I::proyectar (w.pistas, w.master, w.ganancias, canta, binDe (2000, sr), b1);
    medirSospechosos (w, v, aportes, canta, b0, b1);
    espectroParaDibujar (w, v, canta, b0, b1);
    std::sort (v.sospechosos.begin(), v.sospechosos.end(),
               [] (const Sospechoso& a, const Sospechoso& b) { return a.porcentaje > b.porcentaje; });

    const float espacio = espacioDe ((float) aportes[(size_t) w.victima]);
    const float falta = codigo.espacioDb - espacio;
    v.excesoDb = falta;

    bool hayCulpable = false;
    for (auto& s : v.sospechosos)
    {
        if (s.meta.rol == bus::rolVictima)
        {
            s.papel = Papel::victima;
            continue;
        }
        papelClasico (s, hayCulpable);
        if (falta <= 0.0f && s.papel == Papel::culpable)
            s.papel = Papel::complice; // la voz respira: nadie es culpable
        if (falta <= 0.0f || ! (s.papel == Papel::culpable || s.papel == Papel::complice) || s.porcentaje < 10.0f)
            continue;

        const auto i = (size_t) s.pista;
        const bool grave = a1[i] >= a2[i];
        const float lo = grave ? 1000.0f : 2000.0f, hi = grave ? 2000.0f : 4000.0f;
        const float db = medioDb (-juce::jlimit (1.5f, 4.5f, s.porcentaje / 100.0f * 8.0f));
        s.datos.activa = true;
        s.datos.condicion = bus::condMientrasCanta;
        s.datos.loHz = lo;
        s.datos.hiHz = hi;
        s.datos.db = db;
        s.sentencia = nombreDe (s) + ": " + textoDb (db) + " " + rangoHz (lo, hi) + T (", sólo mientras canta.");
    }
    cerrarSuma (v);

    juce::String t;
    t << T ("ASFIXIA (entre 1 y 4 kHz, mientras canta):\n");
    if (falta > 0.0f)
        t << T ("La voz tiene ") << textoDb (espacio, 1, true) << T (" de espacio. Para ") << codigo.nombre
          << T (" lo sano es ") << textoDb (codigo.espacioDb, 1, true) << T (": le faltan ") << textoDb (falta) << ".";
    else
        t << T ("La voz respira bien: ") << textoDb (espacio, 1, true) << T (" de espacio (para ") << codigo.nombre
          << T (" alcanza con ") << textoDb (codigo.espacioDb, 1, true) << ").";
    t << T ("\nSe meten: ") << listaAportes (v);
    v.informe = t;
    v.ok = true;
}

/** Fuego amigo: retornos que se comen el arranque de la frase y coros que le ganan o se le corren. */
void analizarFuegoAmigo (const Ventana& w, Veredicto& v, const CodigoPenal&)
{
    const double sr = w.sr;
    const auto canta = I::cantando (w);
    if (contar (canta) < 2)
    {
        v.error = T ("La voz no cantó en los últimos segundos.");
        return;
    }

    // Arranques de frase: los primeros 300 ms después de un silencio de la voz.
    std::vector<bool> arranque (canta.size(), false);
    const int largo = std::max (2, (int) std::lround (0.3 * sr / bus::kSalto));
    for (int f = 3; f < (int) canta.size(); ++f)
    {
        if (! canta[(size_t) f])
            continue;
        bool silencio = true;
        for (int k = 1; k <= 3; ++k)
            silencio = silencio && w.enVentana[(size_t) (f - k)] && ! canta[(size_t) (f - k)];
        if (silencio)
            for (int k = 0; k < largo && f + k < (int) canta.size() && canta[(size_t) (f + k)]; ++k)
                arranque[(size_t) (f + k)] = true;
    }
    const bool hayArranques = contar (arranque) >= 2;

    const int b0 = binDe (300, sr), b1 = binDe (4000, sr);
    const auto aportes = I::proyectar (w.pistas, w.master, w.ganancias, canta, b0, b1);
    const auto aArr = hayArranques ? I::proyectar (w.pistas, w.master, w.ganancias, arranque, b0, b1) : aportes;
    medirSospechosos (w, v, aportes, canta, b0, b1);
    espectroParaDibujar (w, v, canta, b0, b1);

    const float voz = (float) aportes[(size_t) w.victima];
    const float vozArr = (float) aArr[(size_t) w.victima];
    bool hayRetornos = false, hayCoros = false, hayCulpable = false;
    for (auto& s : v.sospechosos)
    {
        const auto i = (size_t) s.pista;
        if (s.meta.rol == bus::rolVictima)
        {
            s.papel = Papel::victima;
            continue;
        }
        if (s.energiaRelDb < -30.0f)
        {
            s.papel = Papel::coartada;
            hayRetornos |= s.meta.posicion == bus::posRetorno;
            hayCoros |= s.meta.posicion == bus::posCoros;
            continue;
        }
        auto acusar = [&] (Sospechoso& x)
        {
            x.papel = hayCulpable ? Papel::complice : Papel::culpable;
            hayCulpable = true;
        };

        if (s.meta.posicion == bus::posRetorno)
        {
            hayRetornos = true;
            const float enArranque = (float) aArr[i];
            if (hayArranques)
                s.nota = T ("al arrancar cada frase ") + porcentajeTexto (enArranque);
            if (enArranque >= 10.0f && enArranque >= 0.35f * std::max (1.0f, vozArr))
            {
                acusar (s);
                const float db = enArranque >= vozArr ? -4.5f : -3.0f;
                s.datos.activa = true;
                s.datos.condicion = bus::condMientrasCanta;
                s.datos.loHz = 300.0f;
                s.datos.hiHz = 4000.0f;
                s.datos.db = db;
                s.sentencia = nombreDe (s)
                            + (hayArranques ? T (": la cola se come el arranque de cada frase (aporta ") + porcentajeTexto (enArranque)
                                                  + T (" cuando la voz vuelve a entrar). ")
                                            : T (": se mezcla con la voz (aporta ") + porcentajeTexto (enArranque) + T (" mientras canta). "))
                            + T ("La agacho ") + textoDb (db) + T (" mientras canta.");
            }
            else
                s.papel = Papel::inocente;
        }
        else if (s.meta.posicion == bus::posCoros)
        {
            hayCoros = true;
            float fuerza = 0;
            const int lag = I::retraso (w.pistas[i], w.pistas[(size_t) w.victima], canta, sr, 300.0f, 4000.0f,
                                        (int) (0.04 * sr), &fuerza);
            s.retrasoMs = fuerza > 0.3f ? (float) (1000.0 * lag / sr) : 0.0f;
            const float dif = 10.0f * std::log10 (std::max (0.1f, s.porcentaje) / std::max (0.1f, voz));
            const bool gana = dif > -1.0f;
            const bool corre = std::abs (s.retrasoMs) >= 8.0f;
            s.nota = textoDb (dif, 1, true) + T (" contra la voz");
            if (! gana && ! corre)
            {
                s.papel = Papel::inocente;
                continue;
            }
            acusar (s);
            if (gana)
            {
                const float db = medioDb (-juce::jlimit (1.5f, 9.0f, dif + 3.0f));
                s.datos.activa = true;
                s.datos.condicion = bus::condSiempre;
                s.datos.loHz = 200.0f;
                s.datos.hiHz = 5000.0f;
                s.datos.db = db;
                s.sentencia = nombreDe (s) + T (": le ganan a la principal (") + textoDb (dif, 1, true) + "). "
                            + textoDb (db) + " " + rangoHz (200.0f, 5000.0f) + ".";
            }
            else
                s.sentencia = nombreDe (s) + ":";
            if (corre)
                s.sentencia << T (" Se le corren ") << juce::String (std::abs (s.retrasoMs), 0) << T (" ms (")
                            << (s.retrasoMs > 0 ? T ("tarde") : T ("adelantados")) << T ("): acomodalos a mano.");
        }
        else
        {
            s.papel = s.porcentaje < 1.0f ? Papel::coartada : Papel::inocente;
        }
    }
    ordenarPorPapel (v);
    cerrarSuma (v);

    juce::String t;
    t << T ("FUEGO AMIGO (la voz entre 300 Hz y 4 kHz, mientras canta):\n");
    if (! hayRetornos && ! hayCoros)
        t << T ("No veo retornos ni coros. En la plaquita de cada Testigo marcá \"Retorno de reverb o delay\" "
                "o \"Coros o dobles de la voz\".");
    else if (! hayCulpable)
        t << T ("Nadie le dispara a la voz: las reverbs y los coros están en su lugar.");
    else
    {
        juce::StringArray partes;
        for (auto& s : v.sospechosos)
            if (s.papel == Papel::culpable || s.papel == Papel::complice)
                partes.add (nombreDe (s) + " " + T ("—") + " " + porcentajeTexto (s.porcentaje)
                            + (s.nota.isNotEmpty() ? " (" + s.nota + ")" : juce::String()));
        t << partes.joinIntoString (T (" · "));
    }
    t << T ("\nLa voz: ") << porcentajeTexto (voz);
    if (hayArranques)
        t << T (" (") << porcentajeTexto (vozArr) << T (" al arrancar cada frase)");
    t << ".";
    v.informe = t;
    v.ok = true;
}

/** Suplantación: un instrumento que toca en el mismo registro que la voz mientras canta. */
void analizarSuplantacion (const Ventana& w, Veredicto& v, const CodigoPenal&)
{
    const double sr = w.sr;
    const auto canta = I::cantando (w);
    if (contar (canta) < 2)
    {
        v.error = T ("La voz no cantó en los últimos segundos.");
        return;
    }
    const int b0 = binDe (v.info.loHz, sr), b1 = binDe (v.info.hiHz, sr);
    const auto aportes = I::proyectar (w.pistas, w.master, w.ganancias, canta, b0, b1);
    medirSospechosos (w, v, aportes, canta, b0, b1);
    espectroParaDibujar (w, v, canta, b0, b1);

    const auto V = (size_t) w.victima;
    const int nb = b1 - b0 + 1;

    // Dónde pone la voz su energía (para la sentencia).
    float centroVoz = 500.0f;
    {
        double mejor = -1;
        for (float c = 177.0f; c <= 1414.0f; c *= 1.414f)
        {
            double e = 0;
            for (size_t f = 0; f < canta.size(); ++f)
                if (canta[f])
                    e += energiaBanda (w.pistas[V][f], binDe (c / 1.19f, sr), binDe (c * 1.19f, sr));
            if (e > mejor)
            {
                mejor = e;
                centroVoz = c;
            }
        }
    }

    bool hayCulpable = false;
    for (auto& s : v.sospechosos)
    {
        const auto i = (size_t) s.pista;
        if (s.meta.rol == bus::rolVictima)
        {
            s.papel = Papel::victima;
            continue;
        }
        if (s.meta.posicion == bus::posRetorno || s.meta.posicion == bus::posCoros)
        {
            s.papel = Papel::inocente;
            s.nota = T ("es eco de la voz");
            s.coincidencia = 0;
            continue;
        }

        // Correlación de las magnitudes (con la media restada) cuadro por cuadro:
        // alta si los armónicos caen en las mismas frecuencias que los de la voz.
        double suma = 0, pesos = 0, ei = 0, ev = 0;
        std::vector<double> a ((size_t) nb), b ((size_t) nb);
        for (size_t f = 0; f < canta.size(); ++f)
        {
            if (! canta[f] || w.pistas[i][f].empty() || w.pistas[V][f].empty())
                continue;
            double ma = 0, mb = 0;
            for (int k = 0; k < nb; ++k)
            {
                a[(size_t) k] = std::abs (w.pistas[i][f][(size_t) (b0 + k)]) * w.ganancias[i];
                b[(size_t) k] = std::abs (w.pistas[V][f][(size_t) (b0 + k)]) * w.ganancias[V];
                ma += a[(size_t) k];
                mb += b[(size_t) k];
            }
            ma /= nb;
            mb /= nb;
            double sab = 0, saa = 0, sbb = 0, eFrame = 0;
            for (int k = 0; k < nb; ++k)
            {
                const double x = a[(size_t) k] - ma, y = b[(size_t) k] - mb;
                sab += x * y;
                saa += x * x;
                sbb += y * y;
                eFrame += a[(size_t) k] * a[(size_t) k];
                ev += b[(size_t) k] * b[(size_t) k];
            }
            ei += eFrame;
            if (saa > 0 && sbb > 0)
            {
                suma += eFrame * sab / std::sqrt (saa * sbb);
                pesos += eFrame;
            }
        }
        const float corr = pesos > 0 ? (float) (suma / pesos) : 0.0f;
        const float rel = (float) (10.0 * std::log10 (std::max (1.0e-12, ei) / std::max (1.0e-12, ev)));
        s.coincidencia = std::max (0.0f, corr);
        s.nota = juce::String (juce::roundToInt (s.coincidencia * 100.0f)) + T ("% de coincidencia, ") + textoDb (rel, 1, true) + T (" contra la voz");

        if (s.energiaRelDb < -30.0f)
        {
            s.papel = Papel::coartada;
            continue;
        }
        const bool suplanta = corr >= 0.5f && rel >= -10.0f && s.porcentaje >= 5.0f;
        if (! suplanta)
        {
            s.papel = Papel::inocente;
            continue;
        }
        s.papel = hayCulpable ? Papel::complice : Papel::culpable;
        hayCulpable = true;

        const float db = medioDb (-juce::jlimit (2.0f, 6.0f, 3.0f + rel * 0.5f));
        const float lo = std::max (v.info.loHz, centroVoz / 2.0f), hi = std::min (v.info.hiHz, centroVoz * 2.0f);
        s.datos.activa = true;
        s.datos.condicion = bus::condMientrasCanta;
        s.datos.loHz = lo;
        s.datos.hiHz = hi;
        s.datos.db = db;
        s.sentencia = nombreDe (s) + T (": toca en el mismo registro que la voz mientras canta (coincidencia ")
                    + juce::String (juce::roundToInt (s.coincidencia * 100.0f)) + "%). " + textoDb (db) + " " + rangoHz (lo, hi)
                    + T (" mientras canta, o movelo una octava.");
    }
    // El de más coincidencia, primero.
    std::stable_sort (v.sospechosos.begin(), v.sospechosos.end(), [] (const Sospechoso& a, const Sospechoso& b)
    {
        if (rango (a.papel) != rango (b.papel))
            return rango (a.papel) < rango (b.papel);
        return a.coincidencia * std::max (1.0f, a.porcentaje) > b.coincidencia * std::max (1.0f, b.porcentaje);
    });
    cerrarSuma (v);

    juce::String t;
    t << T ("SUPLANTACIÓN DE IDENTIDAD (") << rangoHz (v.info.loHz, v.info.hiHz) << T (", mientras canta):\n");
    juce::StringArray partes;
    for (auto& s : v.sospechosos)
        if (s.papel == Papel::culpable || s.papel == Papel::complice)
            partes.add (nombreDe (s) + " " + T ("—") + " " + s.nota);
    t << (partes.isEmpty() ? T ("Nadie se hace pasar por la voz.") : partes.joinIntoString ("\n"));
    v.informe = t;
    v.ok = true;
}

/** Prueba en el celular: el mismo análisis, pero como suena por un parlante chico. */
void analizarCelular (const Ventana& w, Veredicto& v, const CodigoPenal&)
{
    const double sr = w.sr;
    const auto peso = I::pesoCelular (sr);
    const auto& validos = w.enVentana;
    const int b0 = binDe (30, sr), b1 = binDe (std::min (16000.0, sr * 0.45), sr);
    const auto aN = I::proyectar (w.pistas, w.master, w.ganancias, validos, b0, b1);
    const auto aC = I::proyectar (w.pistas, w.master, w.ganancias, validos, b0, b1, &peso);
    medirSospechosos (w, v, aC, validos, b0, b1);
    espectroParaDibujar (w, v, validos, binDe (v.info.loHz, sr), binDe (v.info.hiHz, sr), &peso);

    juce::String lineaVoz;
    bool hayCulpable = false;
    for (auto& s : v.sospechosos)
    {
        const auto i = (size_t) s.pista;
        const float antes = (float) aN[i], ahora = (float) aC[i];
        s.nota = T ("en monitores ") + porcentajeTexto (antes);
        if (s.meta.rol == bus::rolVictima)
        {
            s.papel = Papel::victima;
            lineaVoz = T ("La voz en el celu: ") + porcentajeTexto (ahora) + T (" (en monitores ") + porcentajeTexto (antes) + ").";
            continue;
        }
        if (s.energiaRelDb < -30.0f && antes < 1.0f)
        {
            s.papel = Papel::coartada;
            continue;
        }
        if (antes >= 10.0f && ahora < 0.4f * antes)
        {
            s.papel = Papel::desaparece;
            s.sentencia = nombreDe (s) + T (": en el celu desaparece (de ") + porcentajeTexto (antes) + T (" a ")
                        + porcentajeTexto (ahora) + T ("). Sumale armónicos (una saturación suave) para que se escuche en parlantes chicos.");
        }
        else if (ahora >= 25.0f && ahora >= 1.6f * std::max (1.0f, antes))
        {
            s.papel = hayCulpable ? Papel::complice : Papel::culpable;
            hayCulpable = true;
            s.sentencia = nombreDe (s) + T (": en el celu queda adelante (de ") + porcentajeTexto (antes) + T (" a ")
                        + porcentajeTexto (ahora) + T ("). Revisá sus medios: en parlantes chicos es lo que más se oye.");
        }
        else
            s.papel = Papel::inocente;
    }
    ordenarPorPapel (v);
    cerrarSuma (v);

    juce::String t;
    t << T ("PRUEBA EN EL CELULAR (como por el parlante de un celu, en mono):\n");
    if (lineaVoz.isNotEmpty())
        t << lineaVoz << "\n";
    t << listaAportes (v, true);
    v.informe = t;
    v.ok = true;
}
/** Qué suele haber en una banda de un beat (para cuando el beat viene en una sola pista). */
juce::String queHayEnElBeat (float lo, float hi)
{
    const float c = std::sqrt (std::max (1.0f, lo) * std::max (1.0f, hi));
    if (c < 60.0f)   return T ("sub o 808");
    if (c < 120.0f)  return T ("bombo y bajo");
    if (c < 300.0f)  return T ("bajo y cuerpo de los instrumentos");
    if (c < 800.0f)  return T ("pianos, guitarras y pads");
    if (c < 2500.0f) return T ("synths, guitarras o caja");
    if (c < 6000.0f) return T ("synths brillantes y ataque de caja y guitarras");
    return T ("hi-hats, platillos y aire");
}

/** El beat entero en una pista: no se puede bajar "un instrumento", así que el recorte se hace
    en la banda y, si toca la zona de la voz, sólo mientras canta (las partes sin voz quedan intactas). */
void adaptarAlBeat (const Ventana& w, Veredicto& v)
{
    juce::StringArray notas;
    for (auto& s : v.sospechosos)
    {
        if (s.meta.posicion != bus::posBeat || s.papel == Papel::coartada)
            continue;
        auto& d = s.datos;
        const bool eq = d.activa && d.tipo == bus::sentEq;
        const float lo = eq ? d.loHz : v.info.loHz, hi = eq ? d.hiHz : v.info.hiHz;
        if (hi > lo && (s.papel == Papel::culpable || s.papel == Papel::complice || s.papel == Papel::desaparece))
        {
            const auto que = queHayEnElBeat (lo, hi);
            if (s.nota.isEmpty())
                s.nota = T ("en el beat: ") + que;
            notas.add (T ("En el beat, entre ") + textoHz (lo) + " y " + textoHz (hi) + T (" suele haber ") + que + ".");
        }
        if (! eq || d.condicion != bus::condSiempre || w.victima < 0 || v.sintoma == Sintoma::limitador)
            continue;
        if (d.hiHz <= 150.0f || d.loHz >= 9000.0f)
            continue; // fuera de la zona de la voz: el recorte va siempre
        d.condicion = bus::condMientrasCanta;
        d.db = std::max (d.db, -6.0f); // es todo el beat: mejor de a poco
        s.sentencia = nombreDe (s) + ": " + textoDb (d.db) + " " + rangoHz (d.loHz, d.hiHz)
                    + T (", sólo mientras canta (es el beat entero: las partes sin voz quedan como están).");
    }
    if (! notas.isEmpty() && v.informe.isNotEmpty())
        v.informe << "\n" << notas.joinIntoString ("\n");
}
} // namespace

Veredicto Investigacion::analizar (const Ventana& w, Sintoma pedido, const CodigoPenal& codigo)
{
    Veredicto v;
    if (! w.ok)
    {
        v.error = w.error;
        return v;
    }
    v.sampleRate = w.sr;
    v.posFin = w.K * bus::kSalto;

    Sintoma sintoma = pedido;
    if (sintoma == Sintoma::automatico)
    {
        float peor = -1000.0f;
        for (auto s : { Sintoma::barro, Sintoma::chillido, Sintoma::sibilancia, Sintoma::retumbe, Sintoma::caeEnMono })
        {
            const float e = exceso (w, s, codigo);
            if (e > peor)
            {
                peor = e;
                sintoma = s;
            }
        }
        v.sintomaAutomatico = true;
        v.excesoDb = peor;
    }
    v.sintoma = sintoma;
    v.info = infoSintoma (sintoma);

    if (v.info.necesitaVictima && w.victima < 0)
    {
        v.error = T ("Para \"") + v.info.nombre + T ("\" necesito la Víctima en la voz principal.");
        return v;
    }

    switch (sintoma)
    {
        case Sintoma::caeEnMono:    analizarMono (w, v, codigo); break;
        case Sintoma::limitador:    analizarLimitador (w, v, codigo); break;
        case Sintoma::asfixia:      analizarAsfixia (w, v, codigo); break;
        case Sintoma::fuegoAmigo:   analizarFuegoAmigo (w, v, codigo); break;
        case Sintoma::suplantacion: analizarSuplantacion (w, v, codigo); break;
        case Sintoma::celular:      analizarCelular (w, v, codigo); break;
        default:                    analizarBanda (w, v, codigo); break;
    }
    if (v.ok)
        adaptarAlBeat (w, v);
    return v;
}

} // namespace culpable
