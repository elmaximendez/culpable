#include "Cadena.h"

namespace culpable::cadena
{

juce::String nombreModulo (int m)
{
    switch (m)
    {
        case modEq:         return T ("EQ");
        case modCompresor:  return T ("Compresor");
        case modSaturacion: return T ("Saturación");
        case modLimitador:  return T ("Limitador");
        default: break;
    }
    return {};
}

juce::String nombreCortoModulo (int m)
{
    switch (m)
    {
        case modEq:         return T ("EQ");
        case modCompresor:  return T ("COMP");
        case modSaturacion: return T ("SAT");
        case modLimitador:  return T ("LIM");
        default: break;
    }
    return {};
}

juce::String nombreFoco (int f)
{
    static const char* n[] = { "Toda la voz", "Graves", "Cuerpo", "Medios", "Presencia", "Aire" };
    return T (n[juce::jlimit (0, (int) cantidadFocos - 1, f)]);
}

std::pair<float, float> zonaFoco (int f)
{
    switch (f)
    {
        case focoGraves:    return { 80.0f, 250.0f };
        case focoCuerpo:    return { 250.0f, 800.0f };
        case focoMedios:    return { 800.0f, 2500.0f };
        case focoPresencia: return { 2500.0f, 6000.0f };
        case focoAire:      return { 6000.0f, 16000.0f };
        default: break;
    }
    return { 20.0f, 20000.0f };
}

juce::String nombreCaracter (int c)
{
    static const char* n[] = { "Cinta", "Válvula", "Transistor", "Excitador" };
    return T (n[juce::jlimit (0, (int) cantidadCaracteres - 1, c)]);
}

juce::String caracterCaracter (int c)
{
    switch (c)
    {
        case valvula:    return T ("asimétrica, suma armónicos pares: calor y cuerpo");
        case transistor: return T ("más dura, impares: presencia y filo");
        case excitador:  return T ("satura sólo los agudos y los suma: brillo e inteligibilidad sin subir el EQ");
        default: break;
    }
    return T ("suave y simétrica, redondea los agudos como una cinta");
}

juce::String nombreModelo (int m)
{
    static const char* n[] = { "FET", "Óptico", "VCA", "Válvula", "Diodo", "Óptico val." };
    return T (n[juce::jlimit (0, (int) cantidadModelos - 1, m)]);
}

juce::String caracterModelo (int m)
{
    switch (m)
    {
        case optico: return T ("lento y suave; suelta más despacio cuanto más comprimió");
        case fet:    return T ("rapidísimo y con mordida; con el ratio al máximo, \"todos los botones\"");
        case valvulaMu: return T ("ratio variable: cuanto más fuerte llega, más aprieta; pega todo");
        case diodo:     return T ("puente de diodos: codo blando, ataque medio y color que crece con la compresión");
        case opticoValvula: return T ("óptico con válvula: suelta en dos tiempos, rápido y después una cola larga; aplana suave");
        default: break;
    }
    return T ("limpio y preciso: hace lo que marcan las perillas");
}

juce::String nombreTipoLimitador (int t)
{
    return t == limClip ? T ("Clip") : T ("Suave");
}

Orden ordenPorDefecto()
{
    return { modEq, modCompresor, modSaturacion, modLimitador };
}

juce::String ordenATexto (const Orden& o)
{
    juce::String t;
    for (auto m : o)
        t << m;
    return t;
}

Orden ordenDesdeTexto (const juce::String& t)
{
    Orden o {};
    std::array<bool, cantidadModulos> visto {};
    int n = 0;
    for (auto c : t)
    {
        const int m = (int) c - '0';
        if (m >= 0 && m < cantidadModulos && ! visto[(size_t) m] && n < cantidadModulos)
        {
            visto[(size_t) m] = true;
            o[(size_t) n++] = m;
        }
    }
    return n == cantidadModulos ? o : ordenPorDefecto();
}

uint32_t empacar (const Orden& o)
{
    uint32_t v = 0;
    for (int i = 0; i < cantidadModulos; ++i)
        v |= (uint32_t) o[(size_t) i] << (i * 4);
    return v;
}

Orden desempacar (uint32_t v)
{
    Orden o {};
    for (int i = 0; i < cantidadModulos; ++i)
        o[(size_t) i] = (int) ((v >> (i * 4)) & 0xf);
    return o;
}

// ============================================================================
namespace
{
enum Id
{
    idCompOn = 0, idCompModelo, idCompFoco, idCompUmbral, idCompRatio, idCompAtaque, idCompRelajo, idCompGanancia, idCompMezcla,
    idSatOn, idSatCaracter, idSatDrive, idSatTono, idSatMezcla, idSatSalida,
    idLimOn, idLimTipo, idLimEntrada, idLimTecho, idLimRelajo,
    cantidadIds
};

const char* const kIds[] = {
    "comp_on", "comp_modelo", "comp_foco", "comp_umbral", "comp_ratio", "comp_ataque", "comp_relajo", "comp_ganancia", "comp_mezcla",
    "sat_on", "sat_caracter", "sat_drive", "sat_tono", "sat_mezcla", "sat_salida",
    "lim_on", "lim_tipo", "lim_entrada", "lim_techo", "lim_relajo",
};
static_assert (std::size (kIds) == cantidadIds);

std::unique_ptr<juce::AudioParameterFloat> flotante (int id, const juce::String& nombre, juce::NormalisableRange<float> r, float def,
                                                     std::function<juce::String (float)> texto)
{
    auto atributos = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([texto] (float v, int) { return texto (v); });
    return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kIds[id], 1 }, nombre, r, def, atributos);
}

juce::NormalisableRange<float> sesgado (float lo, float hi, float centro)
{
    juce::NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (centro);
    return r;
}

juce::String txtDb (float v) { return textoDb (v, 1, true); }
juce::String txtMs (float v) { return juce::String (v, v < 10 ? 1 : 0).replaceCharacter ('.', ',') + " ms"; }
juce::String txtPct (float v) { return juce::String (juce::roundToInt (v)) + " %"; }
juce::String txtRatio (float v) { return v >= 19.95f ? T ("Todos") : juce::String (v, 1).replaceCharacter ('.', ',') + ":1"; }
juce::String txt10 (float v) { return juce::String (v, 1).replaceCharacter ('.', ','); }

juce::StringArray nombres (int cuantos, juce::String (*f) (int))
{
    juce::StringArray s;
    for (int i = 0; i < cuantos; ++i)
        s.add (f (i));
    return s;
}

inline double logCosh (double x) noexcept
{
    const double a = std::abs (x);
    return a + std::log1p (std::exp (-2.0 * a)) - 0.69314718055994531;
}
} // namespace

void agregarParametros (juce::AudioProcessorValueTreeState::ParameterLayout& l)
{
    using juce::NormalisableRange;
    auto booleano = [] (int id, const juce::String& n) { return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { kIds[id], 1 }, n, false); };
    auto eleccion = [] (int id, const juce::String& n, const juce::StringArray& op)
    { return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kIds[id], 1 }, n, op, 0); };

    l.add (booleano (idCompOn, T ("Compresor encendido")));
    l.add (eleccion (idCompModelo, T ("Compresor modelo"), nombres (cantidadModelos, nombreModelo)));
    l.add (eleccion (idCompFoco, T ("Compresor foco"), nombres (cantidadFocos, nombreFoco)));
    l.add (flotante (idCompUmbral, T ("Compresor umbral"), NormalisableRange<float> (-50.0f, 0.0f, 0.1f), -18.0f, txtDb));
    l.add (flotante (idCompRatio, T ("Compresor ratio"), sesgado (1.0f, 20.0f, 4.0f), 3.0f, txtRatio));
    l.add (flotante (idCompAtaque, T ("Compresor ataque"), sesgado (0.1f, 100.0f, 10.0f), 10.0f, txtMs));
    l.add (flotante (idCompRelajo, T ("Compresor relajo"), sesgado (10.0f, 1000.0f, 120.0f), 120.0f, txtMs));
    l.add (flotante (idCompGanancia, T ("Compresor ganancia"), NormalisableRange<float> (-6.0f, 18.0f, 0.1f), 0.0f, txtDb));
    l.add (flotante (idCompMezcla, T ("Compresor mezcla"), NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, txtPct));

    l.add (booleano (idSatOn, T ("Saturación encendida")));
    l.add (eleccion (idSatCaracter, T ("Saturación carácter"), nombres (cantidadCaracteres, nombreCaracter)));
    l.add (flotante (idSatDrive, T ("Saturación drive"), NormalisableRange<float> (0.0f, 10.0f, 0.1f), 2.0f, txt10));
    l.add (flotante (idSatTono, T ("Saturación tono"), NormalisableRange<float> (-6.0f, 6.0f, 0.1f), 0.0f, txtDb));
    l.add (flotante (idSatMezcla, T ("Saturación mezcla"), NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, txtPct));
    l.add (flotante (idSatSalida, T ("Saturación salida"), NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, txtDb));

    l.add (booleano (idLimOn, T ("Limitador encendido")));
    l.add (eleccion (idLimTipo, T ("Limitador tipo"), nombres (cantidadTiposLim, nombreTipoLimitador)));
    l.add (flotante (idLimEntrada, T ("Limitador entrada"), NormalisableRange<float> (0.0f, 18.0f, 0.1f), 0.0f, txtDb));
    l.add (flotante (idLimTecho, T ("Limitador techo"), NormalisableRange<float> (-12.0f, 0.0f, 0.1f), -1.0f, txtDb));
    l.add (flotante (idLimRelajo, T ("Limitador relajo"), sesgado (5.0f, 500.0f, 80.0f), 80.0f, txtMs));
}

void Lector::conectar (juce::AudioProcessorValueTreeState& v)
{
    for (int i = 0; i < cantidadIds; ++i)
        p[i] = v.getRawParameterValue (kIds[i]);
}

Ajustes Lector::leer() const noexcept
{
    Ajustes a;
    if (p[0] == nullptr)
        return a;
    auto f = [this] (int i) { return p[i]->load (std::memory_order_relaxed); };
    auto n = [&] (int i) { return juce::roundToInt (f (i)); };
    a.comp.encendido = f (idCompOn) > 0.5f;
    a.comp.modelo = juce::jlimit (0, (int) cantidadModelos - 1, n (idCompModelo));
    a.comp.foco = juce::jlimit (0, (int) cantidadFocos - 1, n (idCompFoco));
    a.comp.umbralDb = f (idCompUmbral);
    a.comp.ratio = f (idCompRatio);
    a.comp.ataqueMs = f (idCompAtaque);
    a.comp.relajoMs = f (idCompRelajo);
    a.comp.gananciaDb = f (idCompGanancia);
    a.comp.mezcla = f (idCompMezcla);
    a.sat.encendido = f (idSatOn) > 0.5f;
    a.sat.caracter = juce::jlimit (0, (int) cantidadCaracteres - 1, n (idSatCaracter));
    a.sat.drive = f (idSatDrive);
    a.sat.tonoDb = f (idSatTono);
    a.sat.mezcla = f (idSatMezcla);
    a.sat.salidaDb = f (idSatSalida);
    a.lim.encendido = f (idLimOn) > 0.5f;
    a.lim.tipo = juce::jlimit (0, (int) cantidadTiposLim - 1, n (idLimTipo));
    a.lim.entradaDb = f (idLimEntrada);
    a.lim.techoDb = f (idLimTecho);
    a.lim.relajoMs = f (idLimRelajo);
    return a;
}

void escribirTodo (juce::AudioProcessorValueTreeState& v, const Ajustes& a)
{
    auto w = [&] (int id, float x) { eq::escribir (v, kIds[id], x); };
    w (idCompOn, a.comp.encendido ? 1.0f : 0.0f);
    w (idCompModelo, (float) a.comp.modelo);
    w (idCompFoco, (float) a.comp.foco);
    w (idCompUmbral, a.comp.umbralDb);
    w (idCompRatio, a.comp.ratio);
    w (idCompAtaque, a.comp.ataqueMs);
    w (idCompRelajo, a.comp.relajoMs);
    w (idCompGanancia, a.comp.gananciaDb);
    w (idCompMezcla, a.comp.mezcla);
    w (idSatOn, a.sat.encendido ? 1.0f : 0.0f);
    w (idSatCaracter, (float) a.sat.caracter);
    w (idSatDrive, a.sat.drive);
    w (idSatTono, a.sat.tonoDb);
    w (idSatMezcla, a.sat.mezcla);
    w (idSatSalida, a.sat.salidaDb);
    w (idLimOn, a.lim.encendido ? 1.0f : 0.0f);
    w (idLimTipo, (float) a.lim.tipo);
    w (idLimEntrada, a.lim.entradaDb);
    w (idLimTecho, a.lim.techoDb);
    w (idLimRelajo, a.lim.relajoMs);
}

// ============================================================================
namespace
{
float rodillaDe (int modelo)
{
    switch (modelo)
    {
        case optico:    return 12.0f;
        case fet:       return 3.0f;
        case valvulaMu: return 20.0f;
        case diodo:     return 8.0f;
        case opticoValvula: return 10.0f;
        default: break;
    }
    return 6.0f;
}

/** Reducción estática (dB, ≤ 0) con codo suave. */
float computar (float nivelDb, float umbral, float ratio, float rodilla, int modelo = vca)
{
    const float sobra = nivelDb - umbral;
    if (modelo == valvulaMu)
        ratio = 1.0f + (ratio - 1.0f) * juce::jlimit (0.15f, 1.0f, (sobra + 10.0f) / 22.0f);
    if (modelo == fet && ratio >= 19.95f)
        ratio = 12.0f; // "todos los botones": la reducción es rara y el carácter cambia (ver abajo)
    const float pendiente = 1.0f / std::max (1.0f, ratio) - 1.0f;
    if (2.0f * sobra < -rodilla)
        return 0.0f;
    if (2.0f * std::abs (sobra) <= rodilla)
    {
        const float x = sobra + rodilla * 0.5f;
        return pendiente * x * x / (2.0f * rodilla);
    }
    return pendiente * sobra;
}

float coef (double sr, float ms)
{
    return (float) std::exp (-1.0 / (std::max (0.01, (double) ms) * 0.001 * sr));
}
} // namespace

float curvaCompresor (const Ajustes::Compresor& c, float entradaDb)
{
    return entradaDb + computar (entradaDb, c.umbralDb, c.ratio, rodillaDe (c.modelo), c.modelo) + c.gananciaDb;
}

void Compresor::preparar (double s, int ch)
{
    sr = s;
    canales = juce::jlimit (1, kMax, ch);
    focoArmado = -1;
    reiniciar();
}

void Compresor::reiniciar()
{
    for (auto* v : { &detPa, &detPb, &banPa, &banPb })
        for (auto& e : *v)
            e.reset();
    env = 0;
    gSuave = 1;
    reduccion.store (0);
}

void Compresor::procesar (juce::AudioBuffer<float>& b, const Ajustes::Compresor& c) noexcept
{
    if (c.foco != focoArmado)
    {
        focoArmado = c.foco;
        const auto [lo, hi] = zonaFoco (c.foco);
        pa.pasaAltos (sr, lo);
        pb.pasaBajos (sr, std::min ((double) hi, sr * 0.45));
        for (auto* v : { &banPa, &banPb })
            for (auto& e : *v)
                e.reset();
    }

    const bool conFoco = c.foco != focoToda;
    const bool todos = c.modelo == fet && c.ratio >= 19.95f;
    const float rodilla = rodillaDe (c.modelo);
    float ataque = c.ataqueMs, relajo = c.relajoMs;
    if (c.modelo == optico) ataque *= 2.0f;
    if (c.modelo == fet)    ataque *= todos ? 0.15f : 0.3f;
    if (c.modelo == valvulaMu) ataque *= 1.5f;
    if (c.modelo == diodo) ataque = std::max (ataque, 2.0f); // nunca tan rápido como un FET
    if (c.modelo == opticoValvula) ataque *= 2.5f;
    const float kA = coef (sr, ataque);
    const float mezcla = juce::jlimit (0.0f, 1.0f, c.mezcla / 100.0f);
    const float maquillaje = desdeDbAGanancia (c.gananciaDb);
    const int n = b.getNumSamples();
    const int ch = std::min (canales, b.getNumChannels());
    float maxRed = 0;

    for (int i = 0; i < n; ++i)
    {
        float enBanda[kMax] {};
        float pico = 0;
        for (int k = 0; k < ch; ++k)
        {
            const float x = b.getSample (k, i);
            if (conFoco)
            {
                enBanda[k] = banPb[(size_t) k].procesar (pb, banPa[(size_t) k].procesar (pa, x));
                pico = std::max (pico, std::abs (enBanda[k]));
            }
            else
            {
                pico = std::max (pico, std::abs (x));
            }
        }
        const float nivel = 20.0f * std::log10 (pico + 1.0e-9f);
        const float objetivo = computar (nivel, c.umbralDb, c.ratio, rodilla, c.modelo);
        // Óptico: suelta más despacio cuanto más comprimió.
        // Óptico con válvula: dos tiempos. Suelta rápido lo grueso y la última parte con cola larga.
        float rel = relajo;
        if (c.modelo == optico)
            rel = relajo * (1.0f + std::abs (env) / 6.0f);
        else if (c.modelo == opticoValvula)
            rel = env < -3.0f ? relajo * 0.6f : relajo * 4.0f;
        const float k = objetivo < env ? kA : coef (sr, rel);
        env = objetivo + (env - objetivo) * k;
        maxRed = std::max (maxRed, -env);
        const float g = desdeDbAGanancia (env);

        for (int q = 0; q < ch; ++q)
        {
            const float x = b.getSample (q, i);
            float y = conFoco ? x + (g - 1.0f) * enBanda[q] : x * g;
            if (c.modelo == fet && env < -0.5f)
            {
                // El FET colorea cuando aprieta; con "todos los botones", mucho más.
                const float kc = todos ? 2.2f : 1.3f;
                y = std::tanh (kc * y) / kc;
            }
            else if (c.modelo == diodo && env < -0.5f)
            {
                // El puente de diodos suma pares cuando aprieta: más color cuanto más comprime.
                const float a = 1.0f + 0.6f * std::min (1.0f, -env / 10.0f);
                constexpr float sesgo = 0.2f;
                const float tb = std::tanh (sesgo);
                y = (std::tanh (a * y + sesgo) - tb) / (a * (1.0f - tb * tb));
            }
            else if (c.modelo == opticoValvula && env < -0.5f)
            {
                y = std::tanh (1.15f * y) / 1.15f; // la válvula de salida, apenas
            }
            y *= maquillaje;
            b.setSample (q, i, x + (y - x) * mezcla);
        }
    }
    reduccion.store (maxRed, std::memory_order_relaxed);
}

// ============================================================================
namespace
{
constexpr double kSesgoValvula = 0.35;

/** Curva y antiderivada de cada carácter. */
inline double curva (int c, double u) noexcept
{
    switch (c)
    {
        case valvula:    return std::tanh (u + kSesgoValvula) - std::tanh (kSesgoValvula);
        case transistor: return juce::jlimit (-1.0, 1.0, u);
        default: break;
    }
    return std::tanh (u);
}

inline double antiderivada (int c, double u) noexcept
{
    switch (c)
    {
        case valvula:    return logCosh (u + kSesgoValvula) - std::tanh (kSesgoValvula) * u;
        case transistor: return std::abs (u) <= 1.0 ? 0.5 * u * u : std::abs (u) - 0.5;
        default: break;
    }
    return logCosh (u);
}

inline double pendienteEnCero (int c) noexcept
{
    if (c == valvula)
    {
        const double t = std::tanh (kSesgoValvula);
        return 1.0 - t * t;
    }
    return 1.0;
}

inline double kDrive (float drive) { return 1.0 + (double) drive * 0.5; }
} // namespace

float curvaSaturacion (const Ajustes::Saturacion& s, float x)
{
    if (s.caracter == excitador)
    {
        // Lo que le pasa a una señal aguda (arriba de 3 kHz): se suma su versión saturada.
        const double kE = 1.0 + 0.3 * s.drive;
        const double y = x + s.drive / 10.0 * 0.25 * std::tanh (3.0 * kE * x) / 3.0;
        const float m = s.mezcla / 100.0f;
        return (x + ((float) y - x) * m) * desdeDbAGanancia (s.salidaDb);
    }
    const double k = kDrive (s.drive);
    const double y = curva (s.caracter, k * x) / (k * pendienteEnCero (s.caracter));
    const float m = s.mezcla / 100.0f;
    return (x + ((float) y - x) * m) * desdeDbAGanancia (s.salidaDb);
}

void Saturador::preparar (double s, int ch)
{
    sr = s;
    canales = juce::jlimit (1, kMax, ch);
    rDc = (float) (1.0 - juce::MathConstants<double>::twoPi * 10.0 / sr);
    tonoArmado = 1000;
    exArmado = false;
    reiniciar();
}

void Saturador::reiniciar()
{
    for (auto& e : est)
        e = {};
    driveSuave = -1;
}

void Saturador::procesar (juce::AudioBuffer<float>& b, const Ajustes::Saturacion& s) noexcept
{
    if (std::abs (s.tonoDb - tonoArmado) > 0.01f)
    {
        tonoArmado = s.tonoDb;
        tono.estanteAgudo (sr, 5000.0, s.tonoDb, 0.7);
    }
    if (driveSuave < 0)
        driveSuave = s.drive;
    if (s.caracter == excitador && ! exArmado)
    {
        exPa.pasaAltos (sr, 3000.0, 0.7);
        exArmado = true;
    }
    const int n = b.getNumSamples();
    const int ch = std::min (canales, b.getNumChannels());
    const float mezcla = juce::jlimit (0.0f, 1.0f, s.mezcla / 100.0f);
    const float salida = desdeDbAGanancia (s.salidaDb);

    // Cinta: la cabeza redondea los agudos, más cuanto más se la empuja.
    const double corte = 20000.0 - 700.0 * driveSuave;
    aLp = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * std::min (corte, sr * 0.45) / sr));

    const float paso = (s.drive - driveSuave) / (float) std::max (1, n);
    for (int c = 0; c < ch; ++c)
    {
        auto* d = b.getWritePointer (c);
        auto& e = est[(size_t) c];
        float drv = driveSuave;
        if (s.caracter == excitador)
        {
            // Excitador: separa lo de arriba de 3 kHz, lo satura (con ADAA) y lo suma al original.
            for (int i = 0; i < n; ++i)
            {
                drv += paso;
                const double kE = 1.0 + 0.3 * drv;
                const double cant = drv / 10.0 * 0.25;
                const double u = 3.0 * kE * (double) e.ex.procesar (exPa, d[i]);
                const double G = logCosh (u);
                const double du = u - e.x1;
                const double h = std::abs (du) > 1.0e-5 ? (G - e.g1) / du : std::tanh (0.5 * (u + e.x1));
                e.x1 = u;
                e.g1 = G;
                float w = d[i] + (float) (cant * h / 3.0);
                if (std::abs (s.tonoDb) > 0.01f)
                    w = e.tono.procesar (tono, w);
                d[i] = (d[i] + (w - d[i]) * mezcla) * salida;
            }
            continue;
        }
        for (int i = 0; i < n; ++i)
        {
            drv += paso;
            const double k = kDrive (drv);
            const double u = k * (double) d[i];
            const double G = antiderivada (s.caracter, u);
            const double du = u - e.x1;
            double y = std::abs (du) > 1.0e-5 ? (G - e.g1) / du : curva (s.caracter, 0.5 * (u + e.x1));
            e.x1 = u;
            e.g1 = G;
            float w = (float) (y / (k * pendienteEnCero (s.caracter)));
            if (s.caracter == valvula)
            {
                const float x0 = w;
                w = x0 - e.dcX + rDc * e.dcY;
                e.dcX = x0;
                e.dcY = w;
            }
            else if (s.caracter == cinta)
            {
                e.lp += (w - e.lp) * aLp;
                w = e.lp;
            }
            if (std::abs (s.tonoDb) > 0.01f)
                w = e.tono.procesar (tono, w);
            d[i] = (d[i] + (w - d[i]) * mezcla) * salida;
        }
    }
    driveSuave = s.drive;
}

// ============================================================================
void Limitador::preparar (double s, int)
{
    sr = s;
    reiniciar();
}

void Limitador::reiniciar()
{
    g = 1;
    reduccion.store (0);
}

void Limitador::procesar (juce::AudioBuffer<float>& b, const Ajustes::Limitador& l) noexcept
{
    const int n = b.getNumSamples();
    const int ch = b.getNumChannels();
    const float entrada = desdeDbAGanancia (l.entradaDb);
    const float techo = desdeDbAGanancia (l.techoDb);
    float maxRed = 0;

    if (l.tipo == limClip)
    {
        // Lineal hasta el 70 % del techo y después curva redonda que nunca lo pasa.
        const float a = 0.7f * techo, r = techo - a;
        for (int c = 0; c < ch; ++c)
        {
            auto* d = b.getWritePointer (c);
            for (int i = 0; i < n; ++i)
            {
                const float x = d[i] * entrada, ax = std::abs (x);
                const float y = ax <= a ? x : std::copysign (a + r * std::tanh ((ax - a) / r), x);
                if (ax > 1.0e-6f)
                    maxRed = std::max (maxRed, 20.0f * std::log10 (ax / std::max (1.0e-9f, std::abs (y))));
                d[i] = y;
            }
        }
        reduccion.store (maxRed, std::memory_order_relaxed);
        return;
    }

    // Suave: el codo empieza 3 dB debajo del techo; agarra al instante y suelta despacio.
    const float kRel = coef (sr, l.relajoMs);
    const float codo = desdeDbAGanancia (-3.0f) * techo;
    for (int i = 0; i < n; ++i)
    {
        float pico = 0;
        for (int c = 0; c < ch; ++c)
            pico = std::max (pico, std::abs (b.getSample (c, i) * entrada));
        float objetivo = 1;
        if (pico > codo)
        {
            // Entre el codo y el techo comprime cada vez más; arriba del techo, no pasa.
            const float sobra = pico / codo;
            const float salidaPico = std::min (techo, codo * std::pow (sobra, 0.25f));
            objetivo = salidaPico / pico;
        }
        g = objetivo < g ? objetivo : objetivo + (g - objetivo) * kRel;
        maxRed = std::max (maxRed, -20.0f * std::log10 (g));
        for (int c = 0; c < ch; ++c)
        {
            const float y = b.getSample (c, i) * entrada * g;
            b.setSample (c, i, juce::jlimit (-techo, techo, y)); // red de seguridad
        }
    }
    reduccion.store (maxRed, std::memory_order_relaxed);
}

} // namespace culpable::cadena
