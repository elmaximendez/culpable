#include "Dinamica.h"

namespace culpable
{

const std::array<Dinamica::InfoBanda, Dinamica::kBandas>& Dinamica::bandas()
{
    // Rangos iniciales, para calibrar con tomas reales (como los perfiles por género).
    static const std::array<InfoBanda, kBandas> b { {
        { "Graves",    80.0f,   250.0f,  6.0f, 16.0f },
        { "Cuerpo",    250.0f,  800.0f,  5.0f, 13.0f },
        { "Medios",    800.0f,  2500.0f, 5.0f, 13.0f },
        { "Presencia", 2500.0f, 6000.0f, 5.0f, 14.0f },
        { "Aire",      6000.0f, 16000.0f, 7.0f, 20.0f },
    } };
    return b;
}

juce::String nombreEstado (Dinamica::Estado e)
{
    switch (e)
    {
        case Dinamica::Estado::aplastada: return T ("APLASTADA");
        case Dinamica::Estado::salta:     return T ("SALTA");
        case Dinamica::Estado::enRegla:   return T ("EN REGLA");
        case Dinamica::Estado::sinDatos:  break;
    }
    return T ("—");
}

void Dinamica::preparar (double sr)
{
    for (int i = 0; i < kBandas; ++i)
    {
        const auto& b = bandas()[(size_t) i];
        filtros[(size_t) i][0].pasaAltos (sr, b.loHz);
        filtros[(size_t) i][1].pasaBajos (sr, std::min ((double) b.hiHz, sr * 0.45));
    }
    for (auto& e : estados)
        for (auto& x : e)
            x.reset();
    suma.fill (0.0);
    largoVentana = std::max (64, juce::roundToInt (0.03 * sr));
    segVentana = (double) largoVentana / sr;
    enVentana = 0;
}

void Dinamica::procesar (const float* x, int n) noexcept
{
    for (int i = 0; i < n; ++i)
    {
        const float s = x[i];
        suma[kBandas] += (double) s * s;
        for (int b = 0; b < kBandas; ++b)
        {
            const float y = estados[(size_t) b][1].procesar (filtros[(size_t) b][1],
                                                             estados[(size_t) b][0].procesar (filtros[(size_t) b][0], s));
            suma[(size_t) b] += (double) y * y;
        }
        if (++enVentana >= largoVentana)
        {
            if (cola.getFreeSpace() >= 1)
            {
                int a1, n1, a2, n2;
                cola.prepareToWrite (1, a1, n1, a2, n2);
                auto& f = buffer[(size_t) (n1 > 0 ? a1 : a2)];
                for (int b = 0; b <= kBandas; ++b)
                    f.db[b] = juce::jlimit (-120.0f, 20.0f, aDb (suma[(size_t) b] / largoVentana));
                cola.finishedWrite (1);
            }
            suma.fill (0.0);
            enVentana = 0;
        }
    }
}

bool Dinamica::recoger()
{
    bool hubo = false;
    for (;;)
    {
        int a1, n1, a2, n2;
        cola.prepareToRead (cola.getNumReady(), a1, n1, a2, n2);
        if (n1 + n2 == 0)
            break;
        for (int k = 0; k < n1; ++k)
            filas.push_back (buffer[(size_t) (a1 + k)]);
        for (int k = 0; k < n2; ++k)
            filas.push_back (buffer[(size_t) (a2 + k)]);
        cola.finishedRead (n1 + n2);
        hubo = true;
    }
    // Hasta ~20 minutos de escucha; después se olvida lo más viejo.
    const size_t maximo = (size_t) (1200.0 / segVentana);
    if (filas.size() > maximo)
        filas.erase (filas.begin(), filas.begin() + (long) (filas.size() - maximo));
    return hubo;
}

void Dinamica::reiniciar()
{
    recoger();
    filas.clear();
}

namespace
{
float percentil (std::vector<float>& v, float p)
{
    if (v.empty())
        return 0.0f;
    const auto k = (size_t) juce::jlimit (0, (int) v.size() - 1, (int) std::round (p * (float) (v.size() - 1)));
    std::nth_element (v.begin(), v.begin() + (long) k, v.end());
    return v[k];
}
} // namespace

Dinamica::Informe Dinamica::informe (const CodigoPenal& codigo) const
{
    Informe r;
    if (filas.empty())
    {
        r.texto = T ("Dale play: mido la dinámica de cada banda mientras canta.");
        return r;
    }

    // Puerta: sólo cuando canta (ventanas a menos de 30 dB de los picos de la voz entera).
    std::vector<float> total;
    total.reserve (filas.size());
    for (auto& f : filas)
        total.push_back (f.db[kBandas]);
    auto copia = total;
    const float picos = percentil (copia, 0.98f);
    const float puerta = std::max (-60.0f, picos - 30.0f);

    std::vector<size_t> canta;
    for (size_t i = 0; i < filas.size(); ++i)
        if (filas[i].db[kBandas] >= puerta)
            canta.push_back (i);
    r.segundosVoz = (double) canta.size() * segVentana;
    if (r.segundosVoz < 4.0)
    {
        r.texto = T ("Escuché ") + juce::String (r.segundosVoz, 1).replaceCharacter ('.', ',') + T (" s de voz; necesito al menos 4 para opinar.");
        return r;
    }

    auto medir = [&] (int b, float minDb, float maxDb)
    {
        // Además de que cante, la banda tiene que estar presente en esa ventana: las
        // eses no cuentan como "graves en silencio" ni las vocales como "aire apagado".
        std::vector<float> v;
        v.reserve (canta.size());
        for (auto i : canta)
            v.push_back (filas[i].db[b]);
        auto c2 = v;
        const float picoBanda = percentil (c2, 0.98f);
        v.erase (std::remove_if (v.begin(), v.end(), [&] (float x) { return x < picoBanda - 30.0f; }), v.end());
        Lectura l;
        l.minDb = minDb;
        l.maxDb = maxDb;
        if (v.size() < 20)
            return l;
        l.p10 = percentil (v, 0.10f);
        l.p95 = percentil (v, 0.95f);
        l.rangoDb = l.p95 - l.p10;
        if (l.p95 < puerta - 40.0f)
            l.estado = Estado::sinDatos; // la banda casi no tiene energía en esta voz
        else if (l.rangoDb < minDb)
            l.estado = Estado::aplastada;
        else if (l.rangoDb > maxDb)
            l.estado = Estado::salta;
        else
            l.estado = Estado::enRegla;
        return l;
    };

    const float ajuste = codigo.dinamicaDb;
    r.total = medir (kBandas, 5.0f + ajuste, 14.0f + ajuste);
    for (int b = 0; b < kBandas; ++b)
    {
        const auto& info = bandas()[(size_t) b];
        r.banda[(size_t) b] = medir (b, info.minDb + ajuste, info.maxDb + ajuste);
        r.banda[(size_t) b].frenteAlTotalDb = r.banda[(size_t) b].rangoDb - r.total.rangoDb;
    }

    // El informe: lo más grave primero.
    juce::StringArray lineas;
    for (int b = 0; b < kBandas; ++b)
    {
        const auto& l = r.banda[(size_t) b];
        const juce::String nombre = T (bandas()[(size_t) b].nombre);
        const auto rango = textoDb (l.rangoDb).replace (" dB", "");
        if (l.estado == Estado::aplastada)
        {
            juce::String t = nombre + T (" aplastada: se mueve ") + rango + T (" dB (esperado ")
                           + juce::String (juce::roundToInt (l.minDb)) + T ("–") + juce::String (juce::roundToInt (l.maxDb)) + ")";
            if (l.frenteAlTotalDb < -4.0f && r.total.estado != Estado::aplastada)
                t << T (", y mucho menos que la voz entera: algo la aplasta sólo a ella (¿multibanda o de-esser pasado?)");
            else
                t << T (": aflojá la compresión");
            lineas.add (t + ".");
        }
        else if (l.estado == Estado::salta)
        {
            juce::String t = nombre + T (" salta: se mueve ") + rango + T (" dB (esperado ")
                           + juce::String (juce::roundToInt (l.minDb)) + T ("–") + juce::String (juce::roundToInt (l.maxDb)) + ")";
            if (l.frenteAlTotalDb > 4.0f && r.total.estado != Estado::salta)
                t << T (": le falta control sólo en esa zona (compresión por banda o EQ dinámico)");
            else
                t << T (": le falta compresión");
            lineas.add (t + ".");
        }
    }
    if (lineas.isEmpty())
        r.texto = T ("DINÁMICA EN REGLA: ninguna banda está aplastada ni salta (") + codigo.nombre + ").";
    else
        r.texto = lineas.joinIntoString ("\n");
    return r;
}

Dinamica::Propuesta Dinamica::proponer (const Informe& in, cadena::Ajustes a)
{
    Propuesta p;
    if (in.total.estado == Estado::sinDatos || in.segundosVoz < 4.0)
    {
        p.texto = T ("Todavía no escuché suficiente voz para proponer una cadena. Dale play.");
        return p;
    }
    p.lista = true;
    const auto& t = in.total;
    const float objetivo = 0.5f * (t.minDb + t.maxDb);
    juce::StringArray partes;

    // Compresor
    int peorBanda = -1;
    float peorExceso = 0;
    for (int b = 0; b < kBandas; ++b)
    {
        const auto& l = in.banda[(size_t) b];
        if (l.estado == Estado::salta && l.frenteAlTotalDb > 4.0f && l.rangoDb - l.maxDb > peorExceso)
        {
            peorExceso = l.rangoDb - l.maxDb;
            peorBanda = b;
        }
    }
    auto& c = a.comp;
    c.mezcla = 100;
    if (t.estado == Estado::aplastada)
    {
        c.encendido = false;
        partes.add (T ("sin compresor: la voz ya llega aplastada (aflojá lo que tengas antes)"));
    }
    else if (t.estado == Estado::salta)
    {
        c.encendido = true;
        c.modelo = cadena::vca;
        c.foco = cadena::focoToda;
        c.ratio = std::round (juce::jlimit (2.0f, 6.0f, t.rangoDb / std::max (1.0f, objetivo)) * 2.0f) / 2.0f;
        c.umbralDb = std::round (0.5f * (t.p10 + t.p95));
        c.ataqueMs = 10;
        c.relajoMs = 120;
        c.gananciaDb = std::round (0.5f * (t.p95 - c.umbralDb) * (1.0f - 1.0f / c.ratio) * 2.0f) / 2.0f;
        partes.add (T ("compresor VCA ") + juce::String (c.ratio, 1).replaceCharacter ('.', ',') + T (":1 en ") + textoDb (c.umbralDb));
    }
    else if (peorBanda >= 0)
    {
        const auto& l = in.banda[(size_t) peorBanda];
        c.encendido = true;
        c.modelo = cadena::vca;
        c.foco = peorBanda + 1; // los focos siguen el orden de las bandas
        c.ratio = 3;
        c.umbralDb = std::round (0.5f * (l.p10 + l.p95));
        c.ataqueMs = 5;
        c.relajoMs = 80;
        c.gananciaDb = 0;
        partes.add (T ("compresor sólo en ") + cadena::nombreFoco (c.foco).toLowerCase() + T (", 3:1 en ") + textoDb (c.umbralDb));
    }
    else
    {
        // En regla: un óptico suave que la pega sin que se note.
        c.encendido = true;
        c.modelo = cadena::optico;
        c.foco = cadena::focoToda;
        c.ratio = 2;
        c.umbralDb = std::round (t.p95 - 4.0f);
        c.ataqueMs = 20;
        c.relajoMs = 150;
        c.gananciaDb = 1;
        partes.add (T ("óptico 2:1 suave para pegarla"));
    }

    // Saturación: un poco de cinta, salvo que ya esté aplastada.
    a.sat.encendido = t.estado != Estado::aplastada;
    a.sat.caracter = cadena::cinta;
    a.sat.drive = 2;
    a.sat.tonoDb = 0;
    a.sat.mezcla = 100;
    a.sat.salidaDb = 0;
    if (a.sat.encendido)
        partes.add (T ("un poco de cinta"));

    // Limitador: suave, a −1 dB, sólo para los picos sueltos.
    a.lim.encendido = true;
    a.lim.tipo = cadena::limSuave;
    a.lim.entradaDb = 0;
    a.lim.techoDb = -1;
    a.lim.relajoMs = 80;
    partes.add (T ("limitador suave a −1 dB"));

    p.ajustes = a;
    p.orden = cadena::ordenPorDefecto();
    p.texto = T ("EQ → ") + partes.joinIntoString (T (" → ")) + ".";
    return p;
}

} // namespace culpable
