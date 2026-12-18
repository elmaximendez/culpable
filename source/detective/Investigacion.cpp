#include "Investigacion.h"

#include "../core/Cuadrador.h"

#include <complex>

namespace culpable
{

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
        case Sintoma::automatico:
        case Sintoma::cantidad:
            return p;
    }
    p.activa = true;
    return p;
}

std::vector<double> Investigacion::resolverGanancias (const std::vector<double>& A, const std::vector<double>& b, int n)
{
    std::vector<double> g ((size_t) n, 1.0);
    if (n == 0)
        return g;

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

// ----------------------------------------------------------------------------
void Expediente::acumular (int64_t indice, const Espectro& m, const std::array<Espectro, bus::kSlots>& sujetos, bool enVentana)
{
    if (m.empty())
        return;
    if (primerCuadro == std::numeric_limits<int64_t>::min())
        primerCuadro = indice;
    ultimoCuadro = std::max (ultimoCuadro, indice);

    std::array<int, bus::kSlots> idx {};
    int n = 0;
    for (int i = 0; i < bus::kSlots; ++i)
        if (! sujetos[(size_t) i].empty())
            idx[(size_t) n++] = i;

    // Faders: ecuaciones normales en banda ancha.
    const int a0 = binDe (40, sr), a1 = binDe (std::min (16000.0, sr * 0.45), sr);
    for (int k = a0; k <= a1; ++k)
    {
        const auto mk = m[(size_t) k];
        for (int p = 0; p < n; ++p)
        {
            const int i = idx[(size_t) p];
            const auto xi = sujetos[(size_t) i][(size_t) k];
            b[(size_t) i] += (double) (xi.real() * mk.real() + xi.imag() * mk.imag());
            for (int q = p; q < n; ++q)
            {
                const int j = idx[(size_t) q];
                const auto xj = sujetos[(size_t) j][(size_t) k];
                const double v = (double) (xi.real() * xj.real() + xi.imag() * xj.imag());
                A[(size_t) (i * bus::kSlots + j)] += v;
                if (i != j)
                    A[(size_t) (j * bus::kSlots + i)] += v;
            }
        }
    }
    if (! enVentana)
        return;

    ++cuadrosMaster;
    for (int p = 0; p < n; ++p)
        ++presentes[(size_t) idx[(size_t) p]];

    double total = 0;
    for (int k = 0; k < bus::kBins; ++k)
    {
        const double pw = std::norm (m[(size_t) k]);
        potencia[(size_t) k] += pw;
        if (k >= a0 && k <= a1)
            total += pw;
    }
    envolvente.push_back (aDb (total / std::max (1, a1 - a0 + 1)));

    auto sumarBanda = [&] (Banda& banda, int b0, int b1)
    {
        ++banda.cuadros;
        for (int k = b0; k <= b1; ++k)
        {
            const auto mk = m[(size_t) k];
            const double am = std::abs (mk);
            banda.master += (double) std::norm (mk);
            for (int p = 0; p < n; ++p)
            {
                const int i = idx[(size_t) p];
                const auto x = sujetos[(size_t) i][(size_t) k];
                banda.cruce[(size_t) i] += (double) (x.real() * mk.real() + x.imag() * mk.imag());
                banda.energia[(size_t) i] += (double) std::norm (x);
                banda.absCruce[(size_t) i] += (double) std::abs (x) * am;
            }
        }
    };

    for (int s = 0; s < kBandas; ++s)
    {
        const auto info = infoSintoma ((Sintoma) s);
        sumarBanda (bandas[(size_t) s], binDe (info.loHz, sr), binDe (std::min ((double) info.hiHz, sr * 0.45), sr));
    }

    // "Tapa la voz": sólo cuenta cuando la voz canta (energía de la voz en su banda).
    const auto info = infoSintoma (Sintoma::tapaLaVoz);
    const int v0 = binDe (info.loHz, sr), v1 = binDe (info.hiHz, sr);
    for (int i = 0; i < bus::kSlots; ++i)
    {
        if (metas[(size_t) i].rol != bus::rolVictima || sujetos[(size_t) i].empty())
            continue;
        double e = 0;
        for (int k = v0; k <= v1; ++k)
            e += std::norm (sujetos[(size_t) i][(size_t) k]);
        maxVoz = std::max (maxVoz, e);
        if (e > maxVoz * 0.01 && e > 0)
            sumarBanda (vozCantando, v0, v1);
        break;
    }
}

// ----------------------------------------------------------------------------
void Interrogatorio::empezar (bus::Comisaria& c, int lugarDetective)
{
    x = {};
    lugarDet = lugarDetective;
    const auto meta = c.leerMeta (lugarDet);
    x.sr = meta.sampleRate > 0 ? meta.sampleRate : 48000.0;
    const auto k = c.ultimoCuadro (lugarDet);
    siguiente = k == std::numeric_limits<int64_t>::min() ? k : k + 1;
}

int Interrogatorio::recoger (bus::Comisaria& c, int64_t inicioTramo)
{
    if (! c.ok() || lugarDet < 0)
        return 0;
    const int64_t K = c.ultimoCuadro (lugarDet);
    if (K == std::numeric_limits<int64_t>::min())
        return 0;
    constexpr auto nada = std::numeric_limits<int64_t>::min();
    if (inicioTramo != nada && inicioTramo <= K && (siguiente == nada || K + 1 < siguiente || inicioTramo > siguiente))
        siguiente = inicioTramo; // el DAW saltó (para atrás o para adelante): seguir desde donde empezó a sonar
    else if (siguiente == nada || K + 1 < siguiente)
        siguiente = K;
    if (K - siguiente >= bus::kFrames - 8)
    {
        // Nos quedamos atrás: el anillo ya pisó esos cuadros.
        const int64_t nuevo = K - (bus::kFrames - 16);
        x.cuadrosPerdidos += (int) (nuevo - siguiente);
        siguiente = nuevo;
    }

    const auto metaDet = c.leerMeta (lugarDet);
    if (metaDet.sampleRate > 0)
        x.sr = metaDet.sampleRate;

    std::array<bool, bus::kSlots> leer {};
    for (int i = 0; i < bus::kSlots; ++i)
    {
        if (i == lugarDet)
            continue;
        auto m = c.leerMeta (i);
        if (m.vivo && (m.rol == bus::rolTestigo || m.rol == bus::rolVictima))
        {
            x.metas[(size_t) i] = m;
            leer[(size_t) i] = true;
        }
    }

    std::vector<float> re ((size_t) bus::kBins), im ((size_t) bus::kBins);
    auto leerCuadro = [&] (int lugar, int64_t idx) -> Espectro
    {
        if (! c.leerCuadro (lugar, idx, re.data(), im.data()))
            return {};
        Espectro e ((size_t) bus::kBins);
        for (int k = 0; k < bus::kBins; ++k)
            e[(size_t) k] = { re[(size_t) k], im[(size_t) k] };
        return e;
    };

    int sumados = 0;
    std::array<Espectro, bus::kSlots> sujetos;
    for (; siguiente <= K; ++siguiente)
    {
        const auto master = leerCuadro (lugarDet, siguiente);
        if (master.empty())
            continue;
        for (int i = 0; i < bus::kSlots; ++i)
            sujetos[(size_t) i] = leer[(size_t) i] ? leerCuadro (i, siguiente) : Espectro {};
        x.acumular (siguiente, master, sujetos, true);
        ++sumados;
    }
    return sumados;
}

// ----------------------------------------------------------------------------
Veredicto Investigacion::investigar (bus::Comisaria& c, int lugarDet, Sintoma pedido, const CodigoPenal& codigo, double segundos)
{
    Veredicto v;
    if (! c.ok() || lugarDet < 0)
    {
        v.error = T ("No pude abrir la comisaría (memoria compartida).");
        return v;
    }

    Expediente x;
    const auto metaDet = c.leerMeta (lugarDet);
    x.sr = metaDet.sampleRate > 0 ? metaDet.sampleRate : 48000.0;

    const int64_t K = c.ultimoCuadro (lugarDet);
    if (K == std::numeric_limits<int64_t>::min())
    {
        v.error = T ("Todavía no escuché nada en el master. Dale play y volvé a probar.");
        return v;
    }

    const int totalCuadros = bus::kFrames - 8; // para estimar faders
    const int cuadrosVentana = juce::jlimit (2, totalCuadros, (int) std::lround (segundos * x.sr / bus::kSalto));

    std::array<bool, bus::kSlots> leer {};
    for (int i = 0; i < bus::kSlots; ++i)
    {
        if (i == lugarDet)
            continue;
        auto m = c.leerMeta (i);
        if (m.vivo && (m.rol == bus::rolTestigo || m.rol == bus::rolVictima))
        {
            x.metas[(size_t) i] = m;
            leer[(size_t) i] = true;
        }
    }

    std::vector<float> re ((size_t) bus::kBins), im ((size_t) bus::kBins);
    auto leerCuadro = [&] (int lugar, int64_t idx) -> Espectro
    {
        if (! c.leerCuadro (lugar, idx, re.data(), im.data()))
            return {};
        Espectro e ((size_t) bus::kBins);
        for (int k = 0; k < bus::kBins; ++k)
            e[(size_t) k] = { re[(size_t) k], im[(size_t) k] };
        return e;
    };

    std::array<Espectro, bus::kSlots> sujetos;
    for (int f = 0; f < totalCuadros; ++f)
    {
        const int64_t idx = K - totalCuadros + 1 + f;
        const auto master = leerCuadro (lugarDet, idx);
        if (master.empty())
            continue;
        for (int i = 0; i < bus::kSlots; ++i)
            sujetos[(size_t) i] = leer[(size_t) i] ? leerCuadro (i, idx) : Espectro {};
        x.acumular (idx, master, sujetos, f >= totalCuadros - cuadrosVentana);
    }

    if (x.cuadrosMaster < cuadrosVentana / 2)
    {
        v.error = T ("El master no sonó lo suficiente en los últimos segundos.");
        return v;
    }
    v = juzgar (x, pedido, codigo);
    v.posFin = K * bus::kSalto;
    return v;
}

Veredicto Investigacion::juzgar (const Expediente& x, Sintoma pedido, const CodigoPenal& codigo)
{
    Veredicto v;
    const double sr = x.sr;
    v.sampleRate = sr;
    v.posFin = x.ultimoCuadro == std::numeric_limits<int64_t>::min() ? 0 : x.ultimoCuadro * bus::kSalto;
    v.segundosEscuchados = x.segundos();

    if (x.cuadrosMaster < 2)
    {
        v.error = T ("Todavía no escuché nada en el master. Dale play.");
        return v;
    }

    // Quiénes declaran. Los Testigos de la cadena de la voz no cuentan (su audio llega
    // al master por la Víctima); tampoco las pistas que ya entran por un bus de su tipo.
    std::array<bool, bus::cantidadTipos> hayBus {};
    for (int i = 0; i < bus::kSlots; ++i)
    {
        const auto& m = x.metas[(size_t) i];
        if (m.rol == bus::rolTestigo && m.posicion == bus::posBus && m.tipo > bus::tipoOtro && m.tipo < bus::cantidadTipos
            && x.presentes[(size_t) i] >= x.cuadrosMaster / 4)
            hayBus[(size_t) m.tipo] = true;
    }

    std::vector<int> lugares;
    int victima = -1;
    for (int i = 0; i < bus::kSlots; ++i)
    {
        const auto& m = x.metas[(size_t) i];
        if (m.rol != bus::rolTestigo && m.rol != bus::rolVictima)
            continue;
        if (x.presentes[(size_t) i] < x.cuadrosMaster / 4)
            continue;
        if (m.rol == bus::rolTestigo && m.posicion == bus::posCadenaVoz)
            continue;
        if (m.rol == bus::rolTestigo && m.posicion == bus::posPista && m.tipo > bus::tipoOtro && m.tipo < bus::cantidadTipos
            && hayBus[(size_t) m.tipo])
        {
            v.dentroDeBus.add (m.nombre);
            continue;
        }
        if (m.rol == bus::rolVictima)
            victima = i;
        lugares.push_back (i);
    }

    if (lugares.empty())
    {
        v.error = T ("No hay testigos. Poné un Testigo último en cada pista o en cada bus (y en los retornos de reverb y delay).");
        return v;
    }

    // Faders estimados con todo lo escuchado.
    const int n = (int) lugares.size();
    std::vector<double> A ((size_t) (n * n)), b ((size_t) n);
    for (int p = 0; p < n; ++p)
    {
        b[(size_t) p] = x.b[(size_t) lugares[(size_t) p]];
        for (int q = 0; q < n; ++q)
            A[(size_t) (p * n + q)] = x.A[(size_t) (lugares[(size_t) p] * bus::kSlots + lugares[(size_t) q])];
    }
    const auto ganancias = resolverGanancias (A, b, n);

    const int bAncho0 = binDe (40, sr), bAncho1 = binDe (std::min (16000.0, sr * 0.45), sr);
    auto densidad = [&] (float lo, float hi)
    {
        double e = 0;
        for (int k = binDe (lo, sr); k <= binDe (hi, sr); ++k)
            e += x.potencia[(size_t) k];
        return aDb (e) - 10.0f * std::log10 (std::max (0.1f, std::log2 (hi / lo)));
    };

    // Síntoma automático: la banda que más se pasa de la pendiente esperada.
    Sintoma sintoma = pedido;
    if (sintoma == Sintoma::automatico)
    {
        double suma = 0;
        int cuantas = 0;
        for (float oct = 62.5f; oct <= 8000.0f; oct *= 2.0f)
        {
            suma += densidad (oct / 1.414f, oct * 1.414f) - codigo.pendienteDbOct * std::log2 (oct / 1000.0f);
            ++cuantas;
        }
        const double base = suma / cuantas;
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

    if (sintoma == Sintoma::tapaLaVoz)
    {
        if (victima < 0)
        {
            v.error = T ("Para \"Tapa la voz\" necesito la Víctima en la voz principal.");
            return v;
        }
        if (x.vozCantando.cuadros == 0)
        {
            v.error = T ("La voz no cantó mientras escuchaba.");
            return v;
        }
    }
    const auto& banda = sintoma == Sintoma::tapaLaVoz ? x.vozCantando : x.bandas[(size_t) sintoma];
    const double energiaMaster = banda.master;

    {
        double total = 0;
        v.espectroDb.resize ((size_t) bus::kBins);
        for (int k = 0; k < bus::kBins; ++k)
        {
            v.espectroDb[(size_t) k] = aDb (x.potencia[(size_t) k] / std::max (1, x.cuadrosMaster));
            if (k >= bAncho0 && k <= bAncho1)
                total += x.potencia[(size_t) k];
        }
        v.fraccionBanda = total > 0 ? (float) (energiaMaster / total) : 0.0f;
    }

    for (int p = 0; p < n; ++p)
    {
        const int i = lugares[(size_t) p];
        const double g = ganancias[(size_t) p];
        Sospechoso s;
        s.lugar = i;
        s.meta = x.metas[(size_t) i];
        s.ganancia = (float) g;
        s.porcentaje = energiaMaster > 0 ? (float) (100.0 * g * banda.cruce[(size_t) i] / energiaMaster) : 0.0f;
        const double e = g * g * banda.energia[(size_t) i];
        const double cruce = g * banda.absCruce[(size_t) i];
        s.energiaRelDb = aDb (e) - aDb (energiaMaster);
        s.coincidencia = (e > 0 && energiaMaster > 0) ? (float) (cruce / std::sqrt (e * energiaMaster)) : 0.0f;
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
        {
            s.papel = Papel::victima;
            // Si los demás se llevan mucho de su lugar, también se la ayuda a ella a pasar.
            if (s.porcentaje < 60.0f)
            {
                const float pico = picoEnBanda (v.espectroDb, sr, v.info.loHz, v.info.hiHz, codigo.pendienteDbOct);
                s.eq = propuestaParaLaVoz (sintoma, s.porcentaje, pico, 0.0f);
                s.sentencia = T ("La voz (en su EQ) · ") + s.eq.describir() + ".";
            }
        }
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
        float db = -juce::jlimit (1.5f, 6.0f, s.porcentaje / 100.0f * 8.0f);
        db = std::round (db * 2.0f) / 2.0f;

        if (esVoz)
        {
            if (sintoma == Sintoma::sibilancia)
            {
                s.sentencia = T ("La voz misma: abrí la Víctima, elegí las eses en la línea y dictá la sentencia ahí.");
                continue;
            }
            const float pico = picoEnBanda (v.espectroDb, sr, v.info.loHz, v.info.hiHz, codigo.pendienteDbOct);
            s.eq = propuestaParaLaVoz (sintoma, s.porcentaje, pico, db);
            s.sentencia = T ("La voz (en su EQ) · ") + s.eq.describir() + ".";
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
    v.sinTestigo = 100.0f - suma;

    v.cuadrosUsados = banda.cuadros;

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
    if (! v.dentroDeBus.isEmpty())
        t << T ("\nNo cuento aparte ") << v.dentroDeBus.joinIntoString (", ") << T (": ya entran por su bus.");
    v.informe = t;
    v.ok = true;
    return v;
}

} // namespace culpable
