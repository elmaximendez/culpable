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
    return juce::String (juce::roundToInt (p)) + "%";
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

    std::vector<Espectro> master ((size_t) totalCuadros);
    for (int f = 0; f < totalCuadros; ++f)
        master[(size_t) f] = leer (lugarDet, K - totalCuadros + 1 + f);

    int cuadrosMaster = 0;
    for (int f = totalCuadros - cuadrosVentana; f < totalCuadros; ++f)
        if (! master[(size_t) f].empty())
            ++cuadrosMaster;
    if (cuadrosMaster < cuadrosVentana / 2)
    {
        v.error = T ("El master no sonó lo suficiente en los últimos segundos.");
        return v;
    }

    // Testigos y Víctima que estaban sonando (los testigos de la cadena de la voz no
    // cuentan: su audio ya llega al master a través de la Víctima).
    std::vector<int> lugares;
    std::vector<bus::Meta> metas;
    std::vector<std::vector<Espectro>> pistas;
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

        std::vector<Espectro> p ((size_t) totalCuadros);
        int presentes = 0;
        for (int f = 0; f < totalCuadros; ++f)
        {
            if (master[(size_t) f].empty())
                continue;
            p[(size_t) f] = leer (i, K - totalCuadros + 1 + f);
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
    }

    if (pistas.empty())
    {
        v.error = T ("No hay testigos. Poné un Testigo último en cada pista (y en los retornos de reverb y delay).");
        return v;
    }

    // Faders estimados con todo el anillo (≈4 s), banda ancha.
    const int bAncho0 = binDe (40, sr), bAncho1 = binDe (std::min (16000.0, sr * 0.45), sr);
    const auto ganancias = estimarGanancias (pistas, master, bAncho0, bAncho1);

    // Ventana de análisis: los últimos "segundos".
    std::vector<bool> validos ((size_t) totalCuadros, false);
    for (int f = totalCuadros - cuadrosVentana; f < totalCuadros; ++f)
        validos[(size_t) f] = ! master[(size_t) f].empty();

    // Síntoma automático: la banda que más se pasa de la pendiente esperada.
    Sintoma sintoma = pedido;
    if (sintoma == Sintoma::automatico)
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
        v.sintomaAutomatico = true;
        v.excesoDb = peor;
    }
    v.sintoma = sintoma;
    v.info = infoSintoma (sintoma);
    const int b0 = binDe (v.info.loHz, sr), b1 = binDe (std::min ((double) v.info.hiHz, sr * 0.45), sr);

    // "Tapa la voz": sólo los cuadros donde la voz canta.
    if (sintoma == Sintoma::tapaLaVoz)
    {
        if (lugarVictima < 0)
        {
            v.error = T ("Para \"Tapa la voz\" necesito la Víctima en la voz principal.");
            return v;
        }
        std::vector<double> energiaVoz ((size_t) totalCuadros, 0.0);
        double maxVoz = 0;
        for (int f = 0; f < totalCuadros; ++f)
        {
            if (! validos[(size_t) f] || pistas[(size_t) lugarVictima][(size_t) f].empty())
                continue;
            for (int k = b0; k <= b1; ++k)
                energiaVoz[(size_t) f] += std::norm (pistas[(size_t) lugarVictima][(size_t) f][(size_t) k]);
            maxVoz = std::max (maxVoz, energiaVoz[(size_t) f]);
        }
        int quedan = 0;
        for (int f = 0; f < totalCuadros; ++f)
        {
            validos[(size_t) f] = validos[(size_t) f] && energiaVoz[(size_t) f] > maxVoz * 0.01;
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
                            ? T ("La voz misma: abrí la Víctima, elegí las eses en la línea y dictá la sentencia ahí.")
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
    if (v.sintomaAutomatico)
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
