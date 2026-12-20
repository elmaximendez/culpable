#include "Patrulla.h"

#include "../core/Cuadrador.h"

namespace culpable
{

float centroBanda (int b)
{
    return 31.5f * std::pow (2.0f, (float) b / 3.0f);
}

namespace
{
juce::String nombreDe (const bus::Meta& m, int lugar)
{
    return m.nombre.isNotEmpty() ? m.nombre : T ("Testigo #") + juce::String (lugar + 1).paddedLeft ('0', 2);
}

float espacio (float porcentajeVoz)
{
    return juce::jlimit (-30.0f, 30.0f, 10.0f * std::log10 (std::max (0.1f, porcentajeVoz) / std::max (0.1f, 100.0f - porcentajeVoz)));
}

/** Energía por tercio de octava de un espectro. */
std::array<double, kBandasHuella> porBandas (const Espectro& e, double sr, double ganancia2)
{
    std::array<double, kBandasHuella> r {};
    if (e.empty())
        return r;
    for (int b = 0; b < kBandasHuella; ++b)
    {
        const float c = centroBanda (b);
        const int b0 = binDe (c / 1.1225f, sr), b1 = std::max (b0, binDe (c * 1.1225f, sr) - 1);
        double x = 0;
        for (int k = b0; k <= b1; ++k)
            x += std::norm (e[(size_t) k]);
        r[(size_t) b] = x * ganancia2;
    }
    return r;
}

juce::String hace (int64_t ms)
{
    const auto min = (int) (ms / 60000);
    if (min < 1) return T ("hace un momento");
    if (min == 1) return T ("hace 1 minuto");
    if (min < 120) return T ("hace ") + juce::String (min) + T (" minutos");
    return T ("hace ") + juce::String (min / 60) + T (" horas");
}

juce::String rangosDeTiempo (std::vector<double> inicios, double largo)
{
    std::sort (inicios.begin(), inicios.end());
    juce::StringArray r;
    for (size_t i = 0; i < inicios.size();)
    {
        size_t j = i;
        while (j + 1 < inicios.size() && inicios[j + 1] - inicios[j] <= largo * 1.5)
            ++j;
        r.add (formatoTiempo (inicios[i]) + T ("–") + formatoTiempo (inicios[j] + largo));
        i = j + 1;
    }
    return r.joinIntoString (", ");
}
} // namespace

Patrulla::Patrulla (std::shared_ptr<bus::Comisaria> c, int lugar)
    : juce::Thread ("Culpable patrulla"), comisaria (std::move (c)), lugarDet (lugar)
{
}

Patrulla::~Patrulla()
{
    stopThread (2000);
}

void Patrulla::run()
{
    while (! threadShouldExit())
    {
        paso();
        wait (200);
    }
}

bool Patrulla::paso()
{
    if (! activa.load() || comisaria == nullptr || ! comisaria->ok() || lugarDet < 0)
        return false;
    std::unique_lock<std::mutex> l (pasoMutex, std::try_to_lock);
    if (! l.owns_lock())
        return false;

    const int64_t K = comisaria->ultimoCuadro (lugarDet);
    if (K == std::numeric_limits<int64_t>::min() || K < 0)
        return false;
    const int64_t tramo = K / kCuadrosTramo;
    if (tramo == ultimoTramo)
        return false;
    if (ultimoK != std::numeric_limits<int64_t>::min() && (K < ultimoK || K - ultimoK > 3 * kCuadrosTramo))
        ++pasada; // se volvió atrás o saltó: otra pasada por el tema
    ultimoK = K;
    ultimoTramo = tramo;

    const auto w = Investigacion::leerVentana (*comisaria, lugarDet, 2.0);
    if (! w.ok)
        return false;

    srVisto = w.sr;
    const auto& codigo = codigosPenales()[(size_t) juce::jlimit (0, 5, genero.load())];
    const double fin = (double) (w.K * bus::kSalto) / w.sr;
    const double inicio = fin - (double) (w.cuadrosVentana * bus::kSalto) / w.sr;

    std::vector<float> escena;
    for (size_t f = 0; f < w.masterPico.size(); ++f)
        if (w.enVentana[f])
            escena.push_back (w.masterPico[f]);

    // 1) Incidentes
    std::vector<Sintoma> rondas { Sintoma::barro, Sintoma::chillido, Sintoma::sibilancia, Sintoma::retumbe, Sintoma::caeEnMono };
    if (w.victima >= 0)
        rondas.push_back (Sintoma::asfixia);
    for (auto s : rondas)
    {
        const float umbral = s == Sintoma::asfixia ? 2.0f : 3.0f;
        const float e = Investigacion::exceso (w, s, codigo);
        if (e >= umbral)
        {
            auto v = Investigacion::analizar (w, s, codigo);
            if (v.ok)
            {
                v.excesoDb = e;
                registrar (v, inicio, fin, escena);
            }
        }
        else if (e < umbral - 1.0f)
            cerrarCasos (s, inicio, fin);
    }

    // 2) Huellas y choques
    std::vector<std::vector<std::array<double, kBandasHuella>>> bandas (w.pistas.size() + 1);
    for (size_t i = 0; i <= w.pistas.size(); ++i)
    {
        bandas[i].resize ((size_t) w.total);
        for (int f = 0; f < w.total; ++f)
        {
            if (! w.enVentana[(size_t) f])
                continue;
            if (i == w.pistas.size())
                bandas[i][(size_t) f] = porBandas (w.master[(size_t) f], w.sr, 1.0);
            else
                bandas[i][(size_t) f] = porBandas (w.pistas[i][(size_t) f], w.sr, w.ganancias[i] * w.ganancias[i]);
        }
    }
    anotarTramo (w, bandas);
    anotarChoques (w, bandas);
    return true;
}

void Patrulla::registrar (const Veredicto& v, double inicio, double fin, const std::vector<float>& escena)
{
    juce::String culpable;
    float porcentaje = 0;
    for (auto& s : v.sospechosos)
        if (s.papel == Papel::culpable)
        {
            culpable = s.meta.nombre;
            porcentaje = s.porcentaje;
            break;
        }
    if (culpable.isEmpty())
        for (auto& s : v.sospechosos)
            if (s.papel != Papel::victima && s.papel != Papel::coartada)
            {
                culpable = s.meta.nombre;
                porcentaje = s.porcentaje;
                break;
            }
    if (culpable.isEmpty())
        culpable = T ("sin culpable claro");

    std::lock_guard<std::mutex> l (datos);
    for (auto& c : expediente)
    {
        if (c.sintoma != v.sintoma || c.culpable != culpable)
            continue;
        if (inicio > c.fin + 4.0 || fin < c.inicio - 4.0)
            continue;
        c.inicio = std::min (c.inicio, inicio);
        c.fin = std::max (c.fin, fin);
        c.cerrado = false;
        c.pasada = pasada;
        if (v.excesoDb > c.excesoDb)
        {
            c.excesoDb = v.excesoDb;
            c.porcentaje = porcentaje;
            c.veredicto = v;
            c.escena = escena;
        }
        return;
    }

    if (expediente.size() >= 200)
        return;
    Caso c;
    c.numero = ++contador;
    c.sintoma = v.sintoma;
    c.inicio = inicio;
    c.fin = fin;
    c.culpable = culpable;
    c.porcentaje = porcentaje;
    c.excesoDb = v.excesoDb;
    c.pasada = pasada;
    c.veredicto = v;
    c.escena = escena;
    expediente.push_back (std::move (c));
}

void Patrulla::cerrarCasos (Sintoma s, double inicio, double fin)
{
    std::lock_guard<std::mutex> l (datos);
    const double medio = 0.5 * (inicio + fin);
    for (auto& c : expediente)
    {
        if (c.sintoma != s || c.cerrado || c.pasada >= pasada)
            continue;
        const double medioCaso = 0.5 * (c.inicio + c.fin);
        if ((medio >= c.inicio && medio <= c.fin) || (medioCaso >= inicio && medioCaso <= fin))
            c.cerrado = true; // en otra pasada por la misma parte, el síntoma ya no está
    }
}

void Patrulla::anotarTramo (const Ventana& w, const std::vector<std::vector<std::array<double, kBandasHuella>>>& bandas)
{
    Tramo t;
    t.indice = w.K / kCuadrosTramo;
    t.horaMs = juce::Time::currentTimeMillis();

    const int limiteLado = bus::kBinsLado - 1;
    for (size_t i = 0; i < w.pistas.size(); ++i)
    {
        HuellaPista h;
        h.lugar = w.lugares[i];
        h.nombre = nombreDe (w.metas[i], w.lugares[i]);
        h.esVoz = w.metas[i].rol == bus::rolVictima;
        std::array<double, kBandasHuella> suma {};
        double centro = 0, lado = 0;
        int n = 0;
        for (int f = 0; f < w.total; ++f)
        {
            if (! w.enVentana[(size_t) f])
                continue;
            ++n;
            for (int b = 0; b < kBandasHuella; ++b)
                suma[(size_t) b] += bandas[i][(size_t) f][(size_t) b];
            const auto& c = w.pistas[i][(size_t) f];
            const auto& s = w.lados[i][(size_t) f];
            if (! c.empty())
                for (int k = 1; k <= limiteLado; ++k)
                    centro += std::norm (c[(size_t) k]);
            if (! s.empty())
                for (int k = 1; k <= limiteLado; ++k)
                    lado += std::norm (s[(size_t) k]);
        }
        double total = 0;
        for (int b = 0; b < kBandasHuella; ++b)
        {
            h.db[(size_t) b] = aDb (suma[(size_t) b] / std::max (1, n));
            total += suma[(size_t) b] / std::max (1, n);
        }
        h.nivelDb = aDb (total);
        h.anchoDb = lado > 0 && centro > 0 ? aDb (lado) - aDb (centro) : -60.0f;
        t.pistas.push_back (h);
    }

    if (w.victima >= 0)
    {
        const auto canta = Investigacion::cantando (w, 200.0f, 5000.0f);
        const int n = (int) std::count (canta.begin(), canta.end(), true);
        if (n >= w.cuadrosVentana * 3 / 10)
        {
            const int b0 = binDe (200, w.sr), b1 = binDe (5000, w.sr);
            const auto a = Investigacion::proyectar (w.pistas, w.master, w.ganancias, canta, b0, b1);
            const float p = (float) a[(size_t) w.victima];
            double em = 0;
            for (size_t f = 0; f < canta.size(); ++f)
                if (canta[f])
                    for (int k = b0; k <= b1; ++k)
                        em += std::norm (w.master[f][(size_t) k]);
            t.canta = true;
            t.vozContraResto = espacio (p);
            t.instrumentalDb = aDb (em / n * std::max (0.001, 1.0 - p / 100.0));
        }
    }

    std::lock_guard<std::mutex> l (datos);
    for (auto& h : t.pistas)
        ultimaHuella[h.nombre] = h;
    tramos[t.indice] = std::move (t);
}

void Patrulla::anotarChoques (const Ventana& w, const std::vector<std::vector<std::array<double, kBandasHuella>>>& bandas)
{
    // Pistas que se comparan: no los retornos ni los coros (se parecen a su fuente a propósito).
    std::vector<size_t> quienes;
    for (size_t i = 0; i < w.pistas.size(); ++i)
        if (w.metas[i].posicion != bus::posRetorno && w.metas[i].posicion != bus::posCoros)
            quienes.push_back (i);
    const auto M = w.pistas.size();

    std::map<std::pair<juce::String, juce::String>, Acumulado> nuevos;
    for (size_t a = 0; a < quienes.size(); ++a)
    {
        for (size_t b = a + 1; b < quienes.size(); ++b)
        {
            const auto i = quienes[a], j = quienes[b];
            Acumulado acc;
            double suma = 0;
            int n = 0;
            for (int f = 0; f < w.total; ++f)
            {
                if (! w.enVentana[(size_t) f])
                    continue;
                double compartido = 0, total = 0;
                std::array<double, kBandasHuella> x {};
                for (int k = 0; k < kBandasHuella; ++k)
                {
                    const double m = bandas[M][(size_t) f][(size_t) k];
                    total += m;
                    const double ei = bandas[i][(size_t) f][(size_t) k], ej = bandas[j][(size_t) f][(size_t) k];
                    if (m <= 0 || ei < 0.1 * m || ej < 0.1 * m)
                        continue;
                    x[(size_t) k] = std::min (ei, ej);
                    compartido += x[(size_t) k];
                }
                if (total > 0)
                {
                    suma += 2.0 * compartido / total;
                    ++n;
                    // La banda del choque es la que más energía comparten (no la más vacía del master).
                    for (int k = 0; k < kBandasHuella; ++k)
                        acc.porBanda[(size_t) k] += x[(size_t) k] / total;
                }
            }
            if (n == 0)
                continue;
            acc.suma = suma / n;
            acc.pasos = 1;
            auto na = nombreDe (w.metas[i], w.lugares[i]), nb = nombreDe (w.metas[j], w.lugares[j]);
            if (nb < na)
                std::swap (na, nb);
            nuevos[{ na, nb }] = acc;
        }
    }

    std::lock_guard<std::mutex> l (datos);
    for (auto& [k, acc] : nuevos)
    {
        auto& d = choquesAcum[k];
        d.suma += acc.suma;
        d.pasos += 1;
        for (int b = 0; b < kBandasHuella; ++b)
            d.porBanda[(size_t) b] += acc.porBanda[(size_t) b];
    }
}

// --- Consultas -----------------------------------------------------------------

std::vector<Caso> Patrulla::casos() const
{
    std::lock_guard<std::mutex> l (datos);
    return expediente;
}

int Patrulla::casosAbiertos() const
{
    std::lock_guard<std::mutex> l (datos);
    return (int) std::count_if (expediente.begin(), expediente.end(), [] (const Caso& c) { return ! c.cerrado; });
}

void Patrulla::borrarExpediente()
{
    std::lock_guard<std::mutex> l (datos);
    expediente.clear();
    contador = 0;
    tramos.clear();
}

float Patrulla::caidaEstribilloDb() const
{
    std::lock_guard<std::mutex> l (datos);
    std::vector<const Tramo*> t;
    for (auto& [k, x] : tramos)
        if (x.canta)
            t.push_back (&x);
    if (t.size() < 4)
        return 0.0f;
    std::sort (t.begin(), t.end(), [] (auto* a, auto* b) { return a->instrumentalDb < b->instrumentalDb; });
    size_t corte = 0;
    float salto = 0;
    for (size_t i = 1; i + 1 < t.size(); ++i)
        if (t[i]->instrumentalDb - t[i - 1]->instrumentalDb > salto)
        {
            salto = t[i]->instrumentalDb - t[i - 1]->instrumentalDb;
            corte = i;
        }
    if (salto < 1.5f || corte < 2 || t.size() - corte < 2)
        return 0.0f;
    double suaves = 0, fuertes = 0;
    for (size_t i = 0; i < corte; ++i) suaves += t[i]->vozContraResto;
    for (size_t i = corte; i < t.size(); ++i) fuertes += t[i]->vozContraResto;
    return (float) (suaves / corte - fuertes / (t.size() - corte));
}

juce::String Patrulla::informeSecciones() const
{
    std::lock_guard<std::mutex> l (datos);
    std::vector<const Tramo*> t;
    for (auto& [k, x] : tramos)
        if (x.canta)
            t.push_back (&x);
    if (t.size() < 4)
        return T ("DESAPARICIÓN EN EL ESTRIBILLO: todavía no escuché cantar lo suficiente. Dejá correr el tema entero con la Víctima en la voz.");

    std::sort (t.begin(), t.end(), [] (auto* a, auto* b) { return a->instrumentalDb < b->instrumentalDb; });
    size_t corte = 0;
    float salto = 0;
    for (size_t i = 1; i + 1 < t.size(); ++i)
        if (t[i]->instrumentalDb - t[i - 1]->instrumentalDb > salto)
        {
            salto = t[i]->instrumentalDb - t[i - 1]->instrumentalDb;
            corte = i;
        }
    if (salto < 1.5f || corte < 2 || t.size() - corte < 2)
        return T ("DESAPARICIÓN EN EL ESTRIBILLO: el instrumental tiene el mismo nivel en todo lo que escuché; no hay partes fuertes y suaves para comparar.");

    const double largo = (double) (kCuadrosTramo * bus::kSalto) / srVisto;
    std::vector<double> iniSuaves, iniFuertes;
    double suaves = 0, fuertes = 0;
    for (size_t i = 0; i < t.size(); ++i)
    {
        const double ini = (double) (t[i]->indice * kCuadrosTramo * bus::kSalto) / srVisto - largo;
        if (i < corte) { suaves += t[i]->vozContraResto; iniSuaves.push_back (ini); }
        else { fuertes += t[i]->vozContraResto; iniFuertes.push_back (ini); }
    }
    const float caida = (float) (suaves / corte - fuertes / (t.size() - corte));

    juce::String r = T ("DESAPARICIÓN EN EL ESTRIBILLO\n");
    r << T ("Partes fuertes (estribillo): ") << rangosDeTiempo (iniFuertes, largo) << "\n"
      << T ("Partes suaves (verso): ") << rangosDeTiempo (iniSuaves, largo) << "\n";
    if (caida >= 1.5f)
        r << T ("En el estribillo la voz queda ") << textoDb (caida).replace (" dB", "")
          << T (" dB más abajo que en el verso, comparada con el instrumental. Subila en el estribillo o bajá el instrumental ahí.");
    else if (caida <= -1.5f)
        r << T ("En el estribillo la voz queda ") << textoDb (-caida).replace (" dB", "")
          << T (" dB más arriba que en el verso, comparada con el instrumental.");
    else
        r << T ("La voz se mantiene pareja entre verso y estribillo (diferencia ") << textoDb (caida) << ").";
    return r;
}

void Patrulla::sacarFoto()
{
    std::lock_guard<std::mutex> l (datos);
    foto = tramos;
    fotoMs = juce::Time::currentTimeMillis();
}

bool Patrulla::hayFoto() const
{
    std::lock_guard<std::mutex> l (datos);
    return ! foto.empty();
}

int64_t Patrulla::horaFoto() const
{
    std::lock_guard<std::mutex> l (datos);
    return fotoMs;
}

std::vector<Cambio> Patrulla::queCambio (juce::String& informe) const
{
    std::lock_guard<std::mutex> l (datos);
    std::vector<Cambio> r;
    if (foto.empty())
    {
        informe = T ("Todavía no hay foto. Cuando la mezcla te guste, apretá \"Sacar foto\".");
        return r;
    }

    struct Suma { std::array<double, kBandasHuella> banda {}, bandaFoto {}; double nivel = 0, ancho = 0; int n = 0; bool voz = false; };
    std::map<juce::String, Suma> sumas;
    int tramosComparados = 0;
    for (auto& [idx, tf] : foto)
    {
        auto it = tramos.find (idx);
        if (it == tramos.end() || it->second.horaMs <= fotoMs)
            continue;
        ++tramosComparados;
        for (auto& pf : tf.pistas)
        {
            for (auto& pa : it->second.pistas)
            {
                if (pa.nombre != pf.nombre)
                    continue;
                auto& s = sumas[pf.nombre];
                for (int b = 0; b < kBandasHuella; ++b)
                {
                    s.banda[(size_t) b] += pa.db[(size_t) b] - pf.db[(size_t) b];
                    s.bandaFoto[(size_t) b] += pf.db[(size_t) b];
                }
                s.nivel += pa.nivelDb - pf.nivelDb;
                s.ancho += pa.anchoDb - pf.anchoDb;
                s.voz = pf.esVoz;
                ++s.n;
            }
        }
    }

    const auto cuando = hace (juce::Time::currentTimeMillis() - fotoMs);
    if (tramosComparados == 0)
    {
        informe = T ("Todavía no volví a escuchar las partes del tema que estaban en la foto (") + cuando
                + T ("). Reproducí esa misma parte y volvé a preguntar.");
        return r;
    }

    for (auto& [nombre, s] : sumas)
    {
        if (s.n == 0)
            continue;
        Cambio c;
        c.nombre = nombre;
        c.nivelDb = (float) (s.nivel / s.n);
        c.anchoDb = (float) (s.ancho / s.n);
        float maxFoto = -200;
        for (int b = 0; b < kBandasHuella; ++b)
            maxFoto = std::max (maxFoto, (float) (s.bandaFoto[(size_t) b] / s.n));
        float mejor = 0;
        for (int b = 0; b < kBandasHuella; ++b)
        {
            if (s.bandaFoto[(size_t) b] / s.n < maxFoto - 30.0f)
                continue; // ahí la pista casi no suena
            const float d = (float) (s.banda[(size_t) b] / s.n) - c.nivelDb; // cambio de color, aparte del volumen
            if (std::abs (d) > std::abs (mejor))
            {
                mejor = d;
                c.bandaDb = (float) (s.banda[(size_t) b] / s.n);
                c.bandaHz = centroBanda (b);
            }
        }
        const bool cambiaNivel = std::abs (c.nivelDb) >= 1.0f;
        const bool cambiaColor = std::abs (mejor) >= 1.5f;
        const bool cambiaAncho = std::abs (c.anchoDb) >= 2.0f && c.anchoDb > -50.0f;
        c.peso = std::max ({ std::abs (c.nivelDb), cambiaColor ? std::abs (mejor) : 0.0f, cambiaAncho ? std::abs (c.anchoDb) * 0.5f : 0.0f });
        if (! cambiaNivel && ! cambiaColor && ! cambiaAncho)
            continue;

        juce::StringArray partes;
        if (cambiaColor)
            partes.add (T ("tiene ") + textoDb (c.bandaDb, 1, true) + T (" en ") + textoHz (c.bandaHz));
        if (cambiaNivel && (! cambiaColor || std::abs (c.nivelDb - c.bandaDb) >= 1.0f))
            partes.add (c.nivelDb > 0 ? T ("está ") + textoDb (c.nivelDb) + T (" más fuerte")
                                      : T ("está ") + textoDb (-c.nivelDb) + T (" más baja"));
        if (cambiaAncho)
            partes.add (c.anchoDb < 0 ? T ("está más angosta") : T ("está más ancha"));
        juce::String frase = (s.voz ? T ("La voz (") + nombre + ")" : T ("La pista ") + nombre) + " ";
        for (int k = 0; k < partes.size(); ++k)
            frase << (k == 0 ? juce::String() : k == partes.size() - 1 ? T (" y ") : T (", ")) << partes[k];
        c.texto = frase + T (" que ") + cuando + ".";
        r.push_back (c);
    }
    std::sort (r.begin(), r.end(), [] (const Cambio& a, const Cambio& b) { return a.peso > b.peso; });

    if (r.empty())
        informe = T ("RECONSTRUCCIÓN DE LOS HECHOS\nNada cambió más de 1 dB desde la foto (") + cuando + T ("). Si suena peor, es el oído cansado.");
    else
    {
        informe = T ("RECONSTRUCCIÓN DE LOS HECHOS\nLo que más cambió desde la foto:\n");
        for (size_t i = 0; i < r.size() && i < 6; ++i)
            informe << T ("  · ") << r[i].texto << "\n";
    }
    return r;
}

std::vector<HuellaPista> Patrulla::fichas() const
{
    std::lock_guard<std::mutex> l (datos);
    std::vector<HuellaPista> r;
    for (auto& [n, h] : ultimaHuella)
        r.push_back (h);
    return r;
}

std::vector<Choque> Patrulla::choques() const
{
    std::lock_guard<std::mutex> l (datos);
    std::vector<Choque> r;
    for (auto& [k, acc] : choquesAcum)
    {
        if (acc.pasos == 0)
            continue;
        Choque c;
        c.a = k.first;
        c.b = k.second;
        c.puntaje = (float) (acc.suma / acc.pasos);
        int mejor = 0;
        for (int b = 1; b < kBandasHuella; ++b)
            if (acc.porBanda[(size_t) b] > acc.porBanda[(size_t) mejor])
                mejor = b;
        c.hz = centroBanda (mejor);
        r.push_back (c);
    }
    std::sort (r.begin(), r.end(), [] (const Choque& a, const Choque& b) { return a.puntaje > b.puntaje; });
    return r;
}

void Patrulla::borrarTablero()
{
    std::lock_guard<std::mutex> l (datos);
    choquesAcum.clear();
    ultimaHuella.clear();
}

// --- Estado del proyecto --------------------------------------------------------

juce::ValueTree Patrulla::aArbol() const
{
    std::lock_guard<std::mutex> l (datos);
    juce::ValueTree v ("PATRULLA");
    v.setProperty ("contador", contador, nullptr);
    v.setProperty ("activa", activa.load(), nullptr);
    for (auto& c : expediente)
    {
        juce::ValueTree x ("CASO");
        x.setProperty ("numero", c.numero, nullptr);
        x.setProperty ("sintoma", (int) c.sintoma, nullptr);
        x.setProperty ("inicio", c.inicio, nullptr);
        x.setProperty ("fin", c.fin, nullptr);
        x.setProperty ("culpable", c.culpable, nullptr);
        x.setProperty ("porcentaje", c.porcentaje, nullptr);
        x.setProperty ("exceso", c.excesoDb, nullptr);
        x.setProperty ("cerrado", c.cerrado, nullptr);
        x.setProperty ("informe", c.veredicto.informe, nullptr);
        for (auto& s : c.veredicto.sospechosos)
        {
            juce::ValueTree y ("SOSPECHOSO");
            y.setProperty ("lugar", s.lugar, nullptr);
            y.setProperty ("nombre", s.meta.nombre, nullptr);
            y.setProperty ("rol", s.meta.rol, nullptr);
            y.setProperty ("porcentaje", s.porcentaje, nullptr);
            y.setProperty ("coincidencia", s.coincidencia, nullptr);
            y.setProperty ("papel", (int) s.papel, nullptr);
            y.setProperty ("sentencia", s.sentencia, nullptr);
            y.setProperty ("activa", s.datos.activa, nullptr);
            y.setProperty ("tipo", s.datos.tipo, nullptr);
            y.setProperty ("cond", s.datos.condicion, nullptr);
            y.setProperty ("lo", s.datos.loHz, nullptr);
            y.setProperty ("hi", s.datos.hiHz, nullptr);
            y.setProperty ("db", s.datos.db, nullptr);
            x.appendChild (y, nullptr);
        }
        v.appendChild (x, nullptr);
    }
    if (! foto.empty())
    {
        juce::ValueTree f ("FOTO");
        f.setProperty ("hora", (juce::int64) fotoMs, nullptr);
        for (auto& [idx, t] : foto)
        {
            juce::ValueTree x ("TRAMO");
            x.setProperty ("indice", (juce::int64) idx, nullptr);
            x.setProperty ("canta", t.canta, nullptr);
            x.setProperty ("voz", t.vozContraResto, nullptr);
            x.setProperty ("instrumental", t.instrumentalDb, nullptr);
            for (auto& p : t.pistas)
            {
                juce::ValueTree y ("PISTA");
                y.setProperty ("nombre", p.nombre, nullptr);
                y.setProperty ("voz", p.esVoz, nullptr);
                y.setProperty ("nivel", p.nivelDb, nullptr);
                y.setProperty ("ancho", p.anchoDb, nullptr);
                y.setProperty ("bandas", juce::var (juce::MemoryBlock (p.db.data(), sizeof (float) * kBandasHuella)), nullptr);
                x.appendChild (y, nullptr);
            }
            f.appendChild (x, nullptr);
        }
        v.appendChild (f, nullptr);
    }
    return v;
}

void Patrulla::desdeArbol (const juce::ValueTree& v)
{
    if (! v.hasType ("PATRULLA"))
        return;
    std::lock_guard<std::mutex> l (datos);
    contador = (int) v.getProperty ("contador", 0);
    activa.store ((bool) v.getProperty ("activa", true));
    expediente.clear();
    foto.clear();
    for (const auto& x : v)
    {
        if (x.hasType ("CASO"))
        {
            Caso c;
            c.numero = (int) x.getProperty ("numero");
            c.sintoma = (Sintoma) (int) x.getProperty ("sintoma");
            c.inicio = (double) x.getProperty ("inicio");
            c.fin = (double) x.getProperty ("fin");
            c.culpable = x.getProperty ("culpable").toString();
            c.porcentaje = (float) x.getProperty ("porcentaje");
            c.excesoDb = (float) x.getProperty ("exceso");
            c.cerrado = (bool) x.getProperty ("cerrado");
            c.pasada = -1;
            auto& ver = c.veredicto;
            ver.ok = true;
            ver.sintoma = c.sintoma;
            ver.info = infoSintoma (c.sintoma);
            ver.excesoDb = c.excesoDb;
            ver.informe = x.getProperty ("informe").toString();
            ver.sampleRate = 48000.0;
            ver.posFin = (int64_t) (c.fin * 48000.0);
            for (const auto& y : x)
            {
                Sospechoso s;
                s.lugar = (int) y.getProperty ("lugar");
                s.meta.nombre = y.getProperty ("nombre").toString();
                s.meta.rol = (int) y.getProperty ("rol");
                s.porcentaje = (float) y.getProperty ("porcentaje");
                s.coincidencia = (float) y.getProperty ("coincidencia");
                s.papel = (Papel) (int) y.getProperty ("papel");
                s.sentencia = y.getProperty ("sentencia").toString();
                s.datos.activa = (bool) y.getProperty ("activa");
                s.datos.tipo = (int) y.getProperty ("tipo");
                s.datos.condicion = (int) y.getProperty ("cond");
                s.datos.loHz = (float) y.getProperty ("lo");
                s.datos.hiHz = (float) y.getProperty ("hi");
                s.datos.db = (float) y.getProperty ("db");
                ver.sospechosos.push_back (s);
            }
            expediente.push_back (std::move (c));
        }
        else if (x.hasType ("FOTO"))
        {
            fotoMs = (int64_t) (juce::int64) x.getProperty ("hora");
            for (const auto& y : x)
            {
                Tramo t;
                t.indice = (int64_t) (juce::int64) y.getProperty ("indice");
                t.canta = (bool) y.getProperty ("canta");
                t.vozContraResto = (float) y.getProperty ("voz");
                t.instrumentalDb = (float) y.getProperty ("instrumental");
                t.horaMs = fotoMs;
                for (const auto& z : y)
                {
                    HuellaPista p;
                    p.nombre = z.getProperty ("nombre").toString();
                    p.esVoz = (bool) z.getProperty ("voz");
                    p.nivelDb = (float) z.getProperty ("nivel");
                    p.anchoDb = (float) z.getProperty ("ancho");
                    if (auto* mb = z.getProperty ("bandas").getBinaryData())
                        if (mb->getSize() == sizeof (float) * kBandasHuella)
                            std::memcpy (p.db.data(), mb->getData(), mb->getSize());
                    t.pistas.push_back (p);
                }
                foto[t.indice] = std::move (t);
            }
        }
    }
}

} // namespace culpable
