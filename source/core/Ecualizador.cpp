#include "Ecualizador.h"

namespace culpable::eq
{

juce::String nombrePersonalidad (int p)
{
    static const char* n[] = { "Lámpara", "Consola", "Gráfico", "Digital", "Dinámico", "Clase A", "Aire" };
    return T (n[juce::jlimit (0, (int) cantidadPersonalidades - 1, p)]);
}

juce::String caracterPersonalidad (int p)
{
    switch (p)
    {
        case consola:  return T ("de consola, con mordida: Q proporcional y transformador que suma impares");
        case grafico:  return T ("gráfico de rack: 10 bandas fijas por octava, se angostan cuanto más las movés");
        case digital:  return T ("quirúrgico y limpio: tres campanas con Q libre, sin color");
        case dinamico: return T ("dinámico: cada banda actúa sólo cuando esa zona se pasa del umbral");
        case claseA:   return T ("clase A de inductores: pasos fijos, medios anchos y musicales, hierro que engorda");
        case aire:     return T ("bandas anchas fijas que casi no se oyen moverse y un aire de estante muy ancho");
        default: break;
    }
    return T ("pasivo de válvulas, suave para el brillo: pasos fijos, subir y atenuar graves a la vez, calor de pares");
}

const std::array<float, kBandasGrafico>& frecuenciasGrafico()
{
    static const std::array<float, kBandasGrafico> f { 31.25f, 62.5f, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 };
    return f;
}

const std::vector<float>& pasosPasaAltosClaseA()
{
    static const std::vector<float> v { 0, 50, 80, 160, 300 };
    return v;
}

const std::vector<float>& pasosGravesClaseA()
{
    static const std::vector<float> v { 35, 60, 110, 220 };
    return v;
}

const std::vector<float>& pasosMediosClaseA()
{
    static const std::vector<float> v { 360, 700, 1600, 3200, 4800, 7200 };
    return v;
}

const std::vector<float>& pasosAire()
{
    static const std::vector<float> v { 2500, 5000, 10000, 20000, 40000 };
    return v;
}

const std::array<float, kBandasAire>& frecuenciasAire()
{
    static const std::array<float, kBandasAire> f { 10, 40, 160, 650, 2500 };
    return f;
}

const std::vector<float>& pasosGravesLampara()
{
    static const std::vector<float> v { 20, 30, 60, 100 };
    return v;
}

const std::vector<float>& pasosMediosLampara()
{
    static const std::vector<float> v { 200, 300, 500, 700, 1000, 1500, 2000, 3000, 4000, 5000 };
    return v;
}

const std::vector<float>& pasosAireLampara()
{
    static const std::vector<float> v { 3000, 4000, 5000, 8000, 10000, 12000, 16000 };
    return v;
}

int pasoMasCercano (const std::vector<float>& pasos, float hz)
{
    int mejor = 0;
    float dist = 1.0e9f;
    for (int i = 0; i < (int) pasos.size(); ++i)
    {
        const float d = std::abs (std::log2 (std::max (1.0f, hz) / pasos[(size_t) i]));
        if (d < dist)
        {
            dist = d;
            mejor = i;
        }
    }
    return mejor;
}

float qProporcional (float q, float db)
{
    return q * (0.7f + 0.9f * juce::jlimit (0.0f, 1.0f, std::abs (db) / 15.0f));
}

namespace
{
const std::vector<float>& pasosPorIndice (int i)
{
    return i == 0 ? pasosGravesLampara() : (i == 1 ? pasosMediosLampara() : pasosAireLampara());
}

float paso (int cual, int i)
{
    const auto& v = pasosPorIndice (cual);
    return v[(size_t) juce::jlimit (0, (int) v.size() - 1, i)];
}

// Cuánto vale cada punto de las perillas de 0 a 10 de la Lámpara.
constexpr float kDbRealce = 1.4f;
constexpr float kDbAtenuar = 0.8f;
constexpr float kDbAire = 1.0f;
constexpr float kDbSuavizar = 1.0f;
} // namespace

Filtros armarFiltros (const Ajustes& a, double sr, const float* gDin)
{
    Filtros f;
    // Cada banda ocupa siempre su lugar (plano si está en cero): así la cantidad de
    // filtros no cambia al mover una perilla y no se reinician los estados (sin clics).
    auto sumar = [&] () -> Biquad& { auto& q = f.b[(size_t) f.n++]; q.plano(); return q; };

    if (a.personalidad == grafico)
    {
        for (int i = 0; i < kBandasGrafico; ++i)
        {
            const float db = a.gra.db[(size_t) i];
            {
                auto& bq = sumar();
                if (std::abs (db) > 0.01f)
                    bq.pico (sr, std::min ((double) frecuenciasGrafico()[(size_t) i], sr * 0.45), qProporcional (1.0f, db) * 1.2f, db);
            }
        }
        return f;
    }
    if (a.personalidad == digital)
    {
        {
            auto& bq = sumar();
            if (a.dig.pasaAltosHz > 20.5f)
                bq.pasaAltos (sr, a.dig.pasaAltosHz);
        }
        for (auto& c : a.dig.c)
        {
            auto& bq = sumar();
            if (std::abs (c.db) > 0.01f)
                bq.pico (sr, c.hz, c.q, c.db);
        }
        {
            auto& bq = sumar();
            if (a.dig.pasaBajosHz < 19900.0f)
                bq.pasaBajos (sr, std::min ((double) a.dig.pasaBajosHz, sr * 0.45));
        }
        return f;
    }
    if (a.personalidad == claseA)
    {
        const auto& c = a.ca;
        const auto pick = [] (const std::vector<float>& v, int i) { return v[(size_t) juce::jlimit (0, (int) v.size() - 1, i)]; };
        {
            auto& bq = sumar();
            const float pa = pick (pasosPasaAltosClaseA(), c.pasaAltosPaso);
            if (pa > 1.0f)
                bq.pasaAltos (sr, pa, 0.6); // 18 dB/oct en el original; acá uno suave y uno más
        }
        {
            auto& bq = sumar();
            const float pa = pick (pasosPasaAltosClaseA(), c.pasaAltosPaso);
            if (pa > 1.0f)
                bq.pasaAltos (sr, pa * 1.2f, 0.9);
        }
        {
            auto& bq = sumar();
            if (std::abs (c.gravesDb) > 0.01f)
                bq.estanteGrave (sr, pick (pasosGravesClaseA(), c.gravesPaso), c.gravesDb, 0.8);
        }
        {
            // Medios del inductor: anchos, un poco más angostos cuanto más se mueven
            auto& bq = sumar();
            if (std::abs (c.mediosDb) > 0.01f)
                bq.pico (sr, pick (pasosMediosClaseA(), c.mediosPaso), 0.9f + 0.4f * std::abs (c.mediosDb) / 18.0f, c.mediosDb);
        }
        {
            auto& bq = sumar();
            if (std::abs (c.agudosDb) > 0.01f)
                bq.estanteAgudo (sr, 12000.0, c.agudosDb, 0.8);
        }
        return f;
    }
    if (a.personalidad == aire)
    {
        const auto& x = a.ai;
        for (int i = 0; i < kBandasAire; ++i)
        {
            auto& bq = sumar();
            const float db = x.db[(size_t) i];
            if (std::abs (db) > 0.01f)
            {
                if (i == 0)
                    bq.estanteGrave (sr, 20.0, db, 0.5); // "sub": todo lo de abajo
                else
                    bq.pico (sr, frecuenciasAire()[(size_t) i], 0.55, db);
            }
        }
        {
            // Estante de aire muy ancho: empieza a subir bastante antes de la frecuencia elegida.
            auto& bq = sumar();
            if (x.aireDb > 0.01f)
            {
                const auto& v = pasosAire();
                const double hz = std::min ((double) v[(size_t) juce::jlimit (0, (int) v.size() - 1, x.airePaso)], sr * 0.45);
                bq.estanteAgudo (sr, hz * 0.7, x.aireDb, 0.35);
            }
        }
        return f;
    }
    if (a.personalidad == dinamico)
    {
        for (int i = 0; i < 2; ++i)
        {
            const auto& b = a.din.b[(size_t) i];
            const float db = gDin != nullptr ? gDin[i] : b.rangoDb;
            {
                auto& bq = sumar();
                if (std::abs (db) > 0.01f)
                    bq.pico (sr, b.hz, b.q, db);
            }
        }
        return f;
    }

    if (a.personalidad == lampara)
    {
        const auto& l = a.lam;
        const float fg = paso (0, l.gravesPaso);
        {
            auto& bq = sumar();
            if (l.realce > 0.01f)
                bq.estanteGrave (sr, fg * 1.5f, l.realce * kDbRealce, 0.6);
        }
        // "Atenuar" corta más arriba: con los dos a la vez sube el fondo y queda un pozo
        // entre 150 y 250 Hz (con 60 Hz), donde suele estar el barro.
        {
            auto& bq = sumar();
            if (l.atenuar > 0.01f)
                bq.estanteGrave (sr, fg * 4.0f, -l.atenuar * kDbAtenuar, 0.6);
        }
        {
            auto& bq = sumar();
            if (std::abs (l.mediosDb) > 0.01f)
                bq.pico (sr, paso (1, l.mediosPaso), 0.7, l.mediosDb);
        }
        {
            auto& bq = sumar();
            if (l.aire > 0.01f)
                bq.pico (sr, paso (2, l.airePaso), 0.6, l.aire * kDbAire);
        }
        {
            auto& bq = sumar();
            if (l.suavizar > 0.01f)
                bq.estanteAgudo (sr, 10000.0, -l.suavizar * kDbSuavizar, 0.6);
        }
    }
    else
    {
        const auto& c = a.con;
        {
            auto& bq = sumar();
            if (c.pasaAltosHz > 20.5f)
                bq.pasaAltos (sr, c.pasaAltosHz);
        }
        {
            auto& bq = sumar();
            if (std::abs (c.gravesDb) > 0.01f)
                bq.estanteGrave (sr, c.gravesHz, c.gravesDb);
        }
        {
            auto& bq = sumar();
            if (std::abs (c.mgDb) > 0.01f)
                bq.pico (sr, c.mgHz, qProporcional (c.mgQ, c.mgDb), c.mgDb);
        }
        {
            auto& bq = sumar();
            if (std::abs (c.maDb) > 0.01f)
                bq.pico (sr, c.maHz, qProporcional (c.maQ, c.maDb), c.maDb);
        }
        {
            auto& bq = sumar();
            if (std::abs (c.agudosDb) > 0.01f)
                bq.estanteAgudo (sr, c.agudosHz, c.agudosDb);
        }
    }
    return f;
}

float respuestaDb (const Filtros& f, double sr, float hz)
{
    float db = 0;
    for (int i = 0; i < f.n; ++i)
        db += f.b[(size_t) i].respuestaDb (sr, hz);
    return db;
}

// ============================================================================
namespace
{
enum Id
{
    idEncendido = 0, idTipo,
    idLamGrHz, idLamRealce, idLamAtenuar, idLamMeHz, idLamMeDb, idLamAiHz, idLamAire, idLamSuavizar, idLamCalor, idLamSalida,
    idConPa, idConGrHz, idConGrDb, idConMgHz, idConMgDb, idConMgQ, idConMaHz, idConMaDb, idConMaQ, idConAgHz, idConAgDb, idConMordida, idConSalida,
    idGra0, idGraSalida = idGra0 + kBandasGrafico,
    idDigPa, idDigPb, idDig1Hz, idDigFin = idDig1Hz + 9,
    idDin1Hz = idDigFin, idDinAtaque = idDin1Hz + 8, idDinRelajo,
    idCaPa, idCaGrHz, idCaGrDb, idCaMeHz, idCaMeDb, idCaAgDb, idCaHierro, idCaSalida,
    idAi0, idAiHz = idAi0 + kBandasAire, idAiDb, idAiSalida,
    cantidadIds
};

const char* const kIds[] = {
    "eq_on", "eq_tipo",
    "lam_gr_hz", "lam_gr_realce", "lam_gr_atenuar", "lam_me_hz", "lam_me_db", "lam_ai_hz", "lam_ai_realce", "lam_suavizar", "lam_calor", "lam_salida",
    "con_pa_hz", "con_gr_hz", "con_gr_db", "con_mg_hz", "con_mg_db", "con_mg_q", "con_ma_hz", "con_ma_db", "con_ma_q", "con_ag_hz", "con_ag_db", "con_mordida", "con_salida",
    "gra_31", "gra_63", "gra_125", "gra_250", "gra_500", "gra_1k", "gra_2k", "gra_4k", "gra_8k", "gra_16k", "gra_salida",
    "dig_pa_hz", "dig_pb_hz", "dig_1_hz", "dig_1_db", "dig_1_q", "dig_2_hz", "dig_2_db", "dig_2_q", "dig_3_hz", "dig_3_db", "dig_3_q",
    "din_1_hz", "din_1_q", "din_1_umbral", "din_1_rango", "din_2_hz", "din_2_q", "din_2_umbral", "din_2_rango", "din_ataque", "din_relajo",
    "ca_pa", "ca_gr_hz", "ca_gr_db", "ca_me_hz", "ca_me_db", "ca_ag_db", "ca_hierro", "ca_salida",
    "ai_sub", "ai_40", "ai_160", "ai_650", "ai_2k5", "ai_hz", "ai_db", "ai_salida",
};
static_assert (std::size (kIds) == cantidadIds);

juce::StringArray textosPasos (const std::vector<float>& v)
{
    juce::StringArray s;
    for (auto hz : v)
        s.add (textoHz (hz));
    return s;
}

juce::NormalisableRange<float> rangoHz (float lo, float hi, float centro)
{
    juce::NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (centro);
    return r;
}

std::unique_ptr<juce::AudioParameterFloat> flotante (int id, const juce::String& nombre, juce::NormalisableRange<float> r, float def,
                                                     std::function<juce::String (float)> texto)
{
    auto atributos = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([texto] (float v, int) { return texto (v); });
    return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kIds[id], 1 }, nombre, r, def, atributos);
}

juce::String txtDb (float v) { return textoDb (v, 1, true); }
juce::String txtHz (float v) { return textoHz (v); }
juce::String txtPerilla (float v) { return juce::String (v, 1).replaceCharacter ('.', ','); }
juce::String txtQ (float v) { return juce::String (v, 1).replaceCharacter ('.', ','); }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout crearParametros()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    const juce::NormalisableRange<float> cero10 (0.0f, 10.0f, 0.1f);
    const juce::NormalisableRange<float> salida (-12.0f, 12.0f, 0.1f);

    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { kIds[idEncendido], 1 }, T ("EQ encendido"), true));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kIds[idTipo], 1 }, T ("EQ personalidad"),
                                                         juce::StringArray { T ("Lámpara"), T ("Consola"), T ("Gráfico"), T ("Digital"), T ("Dinámico"), T ("Clase A"), T ("Aire") }, 0));

    // Lámpara
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kIds[idLamGrHz], 1 }, T ("Lámpara graves Hz"), textosPasos (pasosGravesLampara()), 2));
    l.add (flotante (idLamRealce, T ("Lámpara graves realce"), cero10, 0.0f, txtPerilla));
    l.add (flotante (idLamAtenuar, T ("Lámpara graves atenuar"), cero10, 0.0f, txtPerilla));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kIds[idLamMeHz], 1 }, T ("Lámpara medios Hz"), textosPasos (pasosMediosLampara()), 6));
    l.add (flotante (idLamMeDb, T ("Lámpara medios"), juce::NormalisableRange<float> (-10.0f, 10.0f, 0.1f), 0.0f, txtDb));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kIds[idLamAiHz], 1 }, T ("Lámpara aire Hz"), textosPasos (pasosAireLampara()), 4));
    l.add (flotante (idLamAire, T ("Lámpara aire"), cero10, 0.0f, txtPerilla));
    l.add (flotante (idLamSuavizar, T ("Lámpara suavizar"), cero10, 0.0f, txtPerilla));
    l.add (flotante (idLamCalor, T ("Lámpara calor"), cero10, 0.0f, txtPerilla));
    l.add (flotante (idLamSalida, T ("Lámpara salida"), salida, 0.0f, txtDb));

    // Consola
    l.add (flotante (idConPa, T ("Consola pasa altos"), rangoHz (20.0f, 400.0f, 80.0f), 20.0f,
                     [] (float v) { return v <= 20.5f ? T ("Apagado") : textoHz (v); }));
    l.add (flotante (idConGrHz, T ("Consola graves Hz"), rangoHz (30.0f, 450.0f, 120.0f), 100.0f, txtHz));
    l.add (flotante (idConGrDb, T ("Consola graves"), juce::NormalisableRange<float> (-15.0f, 15.0f, 0.1f), 0.0f, txtDb));
    l.add (flotante (idConMgHz, T ("Consola medios graves Hz"), rangoHz (150.0f, 2500.0f, 600.0f), 400.0f, txtHz));
    l.add (flotante (idConMgDb, T ("Consola medios graves"), juce::NormalisableRange<float> (-15.0f, 15.0f, 0.1f), 0.0f, txtDb));
    l.add (flotante (idConMgQ, T ("Consola medios graves Q"), rangoHz (0.4f, 4.0f, 1.2f), 1.0f, txtQ));
    l.add (flotante (idConMaHz, T ("Consola medios agudos Hz"), rangoHz (600.0f, 8000.0f, 2500.0f), 3000.0f, txtHz));
    l.add (flotante (idConMaDb, T ("Consola medios agudos"), juce::NormalisableRange<float> (-15.0f, 15.0f, 0.1f), 0.0f, txtDb));
    l.add (flotante (idConMaQ, T ("Consola medios agudos Q"), rangoHz (0.4f, 4.0f, 1.2f), 1.0f, txtQ));
    l.add (flotante (idConAgHz, T ("Consola agudos Hz"), rangoHz (1500.0f, 16000.0f, 6000.0f), 10000.0f, txtHz));
    l.add (flotante (idConAgDb, T ("Consola agudos"), juce::NormalisableRange<float> (-15.0f, 15.0f, 0.1f), 0.0f, txtDb));
    l.add (flotante (idConMordida, T ("Consola mordida"), cero10, 0.0f, txtPerilla));
    l.add (flotante (idConSalida, T ("Consola salida"), salida, 0.0f, txtDb));

    // Gráfico
    const juce::NormalisableRange<float> doce (-12.0f, 12.0f, 0.1f);
    for (int i = 0; i < kBandasGrafico; ++i)
        l.add (flotante (idGra0 + i, T ("Gráfico ") + textoHz (frecuenciasGrafico()[(size_t) i]), doce, 0.0f, txtDb));
    l.add (flotante (idGraSalida, T ("Gráfico salida"), salida, 0.0f, txtDb));

    // Digital
    l.add (flotante (idDigPa, T ("Digital pasa altos"), rangoHz (20.0f, 1000.0f, 100.0f), 20.0f,
                     [] (float v) { return v <= 20.5f ? T ("Apagado") : textoHz (v); }));
    l.add (flotante (idDigPb, T ("Digital pasa bajos"), rangoHz (1000.0f, 20000.0f, 8000.0f), 20000.0f,
                     [] (float v) { return v >= 19900.0f ? T ("Apagado") : textoHz (v); }));
    const float defHz[3] = { 250.0f, 1500.0f, 6000.0f };
    for (int i = 0; i < 3; ++i)
    {
        const auto n = T ("Digital ") + juce::String (i + 1);
        l.add (flotante (idDig1Hz + i * 3, n + " Hz", rangoHz (20.0f, 20000.0f, 1000.0f), defHz[i], txtHz));
        l.add (flotante (idDig1Hz + i * 3 + 1, n + " dB", juce::NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f, txtDb));
        l.add (flotante (idDig1Hz + i * 3 + 2, n + " Q", rangoHz (0.2f, 18.0f, 2.0f), 1.0f, txtQ));
    }

    // Dinámico
    const float defDin[2] = { 300.0f, 3500.0f };
    for (int i = 0; i < 2; ++i)
    {
        const auto n = T ("Dinámico ") + juce::String (i + 1);
        l.add (flotante (idDin1Hz + i * 4, n + " Hz", rangoHz (40.0f, 16000.0f, 1500.0f), defDin[i], txtHz));
        l.add (flotante (idDin1Hz + i * 4 + 1, n + " Q", rangoHz (0.3f, 8.0f, 1.5f), i == 0 ? 1.2f : 2.0f, txtQ));
        l.add (flotante (idDin1Hz + i * 4 + 2, n + " umbral", juce::NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -30.0f, txtDb));
        l.add (flotante (idDin1Hz + i * 4 + 3, n + " rango", juce::NormalisableRange<float> (-18.0f, 12.0f, 0.1f), 0.0f, txtDb));
    }
    l.add (flotante (idDinAtaque, T ("Dinámico ataque"), rangoHz (0.5f, 100.0f, 10.0f), 5.0f,
                     [] (float v) { return juce::String (v, v < 10 ? 1 : 0).replaceCharacter ('.', ',') + " ms"; }));
    l.add (flotante (idDinRelajo, T ("Dinámico relajo"), rangoHz (10.0f, 1000.0f, 120.0f), 120.0f,
                     [] (float v) { return juce::String (juce::roundToInt (v)) + " ms"; }));

    // Clase A
    {
        juce::StringArray pa { T ("Apagado") };
        for (size_t i = 1; i < pasosPasaAltosClaseA().size(); ++i)
            pa.add (textoHz (pasosPasaAltosClaseA()[i]));
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kIds[idCaPa], 1 }, T ("Clase A pasa altos"), pa, 0));
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kIds[idCaGrHz], 1 }, T ("Clase A graves Hz"), textosPasos (pasosGravesClaseA()), 1));
        l.add (flotante (idCaGrDb, T ("Clase A graves"), juce::NormalisableRange<float> (-16.0f, 16.0f, 0.1f), 0.0f, txtDb));
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kIds[idCaMeHz], 1 }, T ("Clase A medios Hz"), textosPasos (pasosMediosClaseA()), 3));
        l.add (flotante (idCaMeDb, T ("Clase A medios"), juce::NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f, txtDb));
        l.add (flotante (idCaAgDb, T ("Clase A agudos"), juce::NormalisableRange<float> (-16.0f, 16.0f, 0.1f), 0.0f, txtDb));
        l.add (flotante (idCaHierro, T ("Clase A hierro"), cero10, 0.0f, txtPerilla));
        l.add (flotante (idCaSalida, T ("Clase A salida"), salida, 0.0f, txtDb));
    }
    // Aire
    {
        const char* nombres[] = { "Aire sub", "Aire 40 Hz", "Aire 160 Hz", "Aire 650 Hz", "Aire 2,5 kHz" };
        for (int i = 0; i < kBandasAire; ++i)
            l.add (flotante (idAi0 + i, T (nombres[i]), juce::NormalisableRange<float> (-10.0f, 10.0f, 0.1f), 0.0f, txtDb));
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kIds[idAiHz], 1 }, T ("Aire Hz"), textosPasos (pasosAire()), 3));
        l.add (flotante (idAiDb, T ("Aire"), juce::NormalisableRange<float> (0.0f, 15.0f, 0.1f), 0.0f, txtDb));
        l.add (flotante (idAiSalida, T ("Aire salida"), salida, 0.0f, txtDb));
    }
    return l;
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
    a.encendido = f (idEncendido) > 0.5f;
    a.personalidad = juce::jlimit (0, (int) cantidadPersonalidades - 1, n (idTipo));
    a.lam.gravesPaso = n (idLamGrHz);
    a.lam.realce = f (idLamRealce);
    a.lam.atenuar = f (idLamAtenuar);
    a.lam.mediosPaso = n (idLamMeHz);
    a.lam.mediosDb = f (idLamMeDb);
    a.lam.airePaso = n (idLamAiHz);
    a.lam.aire = f (idLamAire);
    a.lam.suavizar = f (idLamSuavizar);
    a.lam.calor = f (idLamCalor);
    a.lam.salidaDb = f (idLamSalida);
    a.con.pasaAltosHz = f (idConPa);
    a.con.gravesHz = f (idConGrHz);
    a.con.gravesDb = f (idConGrDb);
    a.con.mgHz = f (idConMgHz);
    a.con.mgDb = f (idConMgDb);
    a.con.mgQ = f (idConMgQ);
    a.con.maHz = f (idConMaHz);
    a.con.maDb = f (idConMaDb);
    a.con.maQ = f (idConMaQ);
    a.con.agudosHz = f (idConAgHz);
    a.con.agudosDb = f (idConAgDb);
    a.con.mordida = f (idConMordida);
    a.con.salidaDb = f (idConSalida);
    for (int i = 0; i < kBandasGrafico; ++i)
        a.gra.db[(size_t) i] = f (idGra0 + i);
    a.gra.salidaDb = f (idGraSalida);
    a.dig.pasaAltosHz = f (idDigPa);
    a.dig.pasaBajosHz = f (idDigPb);
    for (int i = 0; i < 3; ++i)
        a.dig.c[(size_t) i] = { f (idDig1Hz + i * 3), f (idDig1Hz + i * 3 + 1), f (idDig1Hz + i * 3 + 2) };
    for (int i = 0; i < 2; ++i)
        a.din.b[(size_t) i] = { f (idDin1Hz + i * 4), f (idDin1Hz + i * 4 + 1), f (idDin1Hz + i * 4 + 2), f (idDin1Hz + i * 4 + 3) };
    a.din.ataqueMs = f (idDinAtaque);
    a.din.relajoMs = f (idDinRelajo);
    a.ca.pasaAltosPaso = n (idCaPa);
    a.ca.gravesPaso = n (idCaGrHz);
    a.ca.gravesDb = f (idCaGrDb);
    a.ca.mediosPaso = n (idCaMeHz);
    a.ca.mediosDb = f (idCaMeDb);
    a.ca.agudosDb = f (idCaAgDb);
    a.ca.hierro = f (idCaHierro);
    a.ca.salidaDb = f (idCaSalida);
    for (int i = 0; i < kBandasAire; ++i)
        a.ai.db[(size_t) i] = f (idAi0 + i);
    a.ai.airePaso = n (idAiHz);
    a.ai.aireDb = f (idAiDb);
    a.ai.salidaDb = f (idAiSalida);
    return a;
}

void escribir (juce::AudioProcessorValueTreeState& v, const char* id, float valorReal)
{
    if (auto* p = v.getParameter (id))
    {
        const float norm = p->convertTo0to1 (valorReal);
        if (std::abs (norm - p->getValue()) < 1.0e-6f)
            return;
        p->beginChangeGesture();
        p->setValueNotifyingHost (norm);
        p->endChangeGesture();
    }
}

void escribirTodo (juce::AudioProcessorValueTreeState& v, const Ajustes& a)
{
    escribir (v, kIds[idEncendido], a.encendido ? 1.0f : 0.0f);
    escribir (v, kIds[idTipo], (float) a.personalidad);
    escribir (v, kIds[idLamGrHz], (float) a.lam.gravesPaso);
    escribir (v, kIds[idLamRealce], a.lam.realce);
    escribir (v, kIds[idLamAtenuar], a.lam.atenuar);
    escribir (v, kIds[idLamMeHz], (float) a.lam.mediosPaso);
    escribir (v, kIds[idLamMeDb], a.lam.mediosDb);
    escribir (v, kIds[idLamAiHz], (float) a.lam.airePaso);
    escribir (v, kIds[idLamAire], a.lam.aire);
    escribir (v, kIds[idLamSuavizar], a.lam.suavizar);
    escribir (v, kIds[idLamCalor], a.lam.calor);
    escribir (v, kIds[idLamSalida], a.lam.salidaDb);
    escribir (v, kIds[idConPa], a.con.pasaAltosHz);
    escribir (v, kIds[idConGrHz], a.con.gravesHz);
    escribir (v, kIds[idConGrDb], a.con.gravesDb);
    escribir (v, kIds[idConMgHz], a.con.mgHz);
    escribir (v, kIds[idConMgDb], a.con.mgDb);
    escribir (v, kIds[idConMgQ], a.con.mgQ);
    escribir (v, kIds[idConMaHz], a.con.maHz);
    escribir (v, kIds[idConMaDb], a.con.maDb);
    escribir (v, kIds[idConMaQ], a.con.maQ);
    escribir (v, kIds[idConAgHz], a.con.agudosHz);
    escribir (v, kIds[idConAgDb], a.con.agudosDb);
    escribir (v, kIds[idConMordida], a.con.mordida);
    escribir (v, kIds[idConSalida], a.con.salidaDb);
    for (int i = 0; i < kBandasGrafico; ++i)
        escribir (v, kIds[idGra0 + i], a.gra.db[(size_t) i]);
    escribir (v, kIds[idGraSalida], a.gra.salidaDb);
    escribir (v, kIds[idDigPa], a.dig.pasaAltosHz);
    escribir (v, kIds[idDigPb], a.dig.pasaBajosHz);
    for (int i = 0; i < 3; ++i)
    {
        escribir (v, kIds[idDig1Hz + i * 3], a.dig.c[(size_t) i].hz);
        escribir (v, kIds[idDig1Hz + i * 3 + 1], a.dig.c[(size_t) i].db);
        escribir (v, kIds[idDig1Hz + i * 3 + 2], a.dig.c[(size_t) i].q);
    }
    for (int i = 0; i < 2; ++i)
    {
        escribir (v, kIds[idDin1Hz + i * 4], a.din.b[(size_t) i].hz);
        escribir (v, kIds[idDin1Hz + i * 4 + 1], a.din.b[(size_t) i].q);
        escribir (v, kIds[idDin1Hz + i * 4 + 2], a.din.b[(size_t) i].umbralDb);
        escribir (v, kIds[idDin1Hz + i * 4 + 3], a.din.b[(size_t) i].rangoDb);
    }
    escribir (v, kIds[idDinAtaque], a.din.ataqueMs);
    escribir (v, kIds[idDinRelajo], a.din.relajoMs);
    escribir (v, kIds[idCaPa], (float) a.ca.pasaAltosPaso);
    escribir (v, kIds[idCaGrHz], (float) a.ca.gravesPaso);
    escribir (v, kIds[idCaGrDb], a.ca.gravesDb);
    escribir (v, kIds[idCaMeHz], (float) a.ca.mediosPaso);
    escribir (v, kIds[idCaMeDb], a.ca.mediosDb);
    escribir (v, kIds[idCaAgDb], a.ca.agudosDb);
    escribir (v, kIds[idCaHierro], a.ca.hierro);
    escribir (v, kIds[idCaSalida], a.ca.salidaDb);
    for (int i = 0; i < kBandasAire; ++i)
        escribir (v, kIds[idAi0 + i], a.ai.db[(size_t) i]);
    escribir (v, kIds[idAiHz], (float) a.ai.airePaso);
    escribir (v, kIds[idAiDb], a.ai.aireDb);
    escribir (v, kIds[idAiSalida], a.ai.salidaDb);
}

// ============================================================================
juce::String Propuesta::describir() const
{
    juce::StringArray partes;
    for (auto& m : movimientos)
    {
        juce::String t;
        if (personalidad == consola)
        {
            switch (m.banda)
            {
                case conPasaAltos:    t << T ("pasa altos en ") << textoHz (m.hz); break;
                case conGraves:       t << T ("graves ") << textoDb (m.db, 1, true) << T (" desde ") << textoHz (m.hz); break;
                case conMediosGraves: t << T ("medios graves ") << textoDb (m.db, 1, true) << T (" en ") << textoHz (m.hz) << " (Q " << txtQ (m.q) << ")"; break;
                case conMediosAgudos: t << T ("medios agudos ") << textoDb (m.db, 1, true) << T (" en ") << textoHz (m.hz) << " (Q " << txtQ (m.q) << ")"; break;
                case conAgudos:       t << T ("agudos ") << textoDb (m.db, 1, true) << T (" desde ") << textoHz (m.hz); break;
                default: break;
            }
        }
        else
        {
            switch (m.banda)
            {
                case lamGraves:   t << T ("graves ") << textoDb (m.db, 1, true) << T (" en ") << textoHz (paso (0, pasoMasCercano (pasosGravesLampara(), m.hz))); break;
                case lamMedios:   t << T ("medios ") << textoDb (m.db, 1, true) << T (" en ") << textoHz (paso (1, pasoMasCercano (pasosMediosLampara(), m.hz))); break;
                case lamAire:     t << T ("aire ") << textoDb (m.db, 1, true) << T (" en ") << textoHz (paso (2, pasoMasCercano (pasosAireLampara(), m.hz))); break;
                case lamSuavizar: t << T ("suavizar ") << textoDb (m.db) << T (" arriba de 10 kHz"); break;
                default: break;
            }
        }
        if (t.isNotEmpty())
            partes.add (t);
    }
    return nombrePersonalidad (personalidad) + ": " + partes.joinIntoString (", ");
}

Ajustes aplicar (Ajustes a, const Propuesta& p)
{
    if (! p.activa)
        return a;
    a.encendido = true;
    a.personalidad = juce::jlimit (0, (int) cantidadPersonalidades - 1, p.personalidad);
    for (auto& m : p.movimientos)
    {
        if (a.personalidad == consola)
        {
            auto& c = a.con;
            switch (m.banda)
            {
                case conPasaAltos:    c.pasaAltosHz = juce::jlimit (20.0f, 400.0f, m.hz); break;
                case conGraves:       c.gravesHz = juce::jlimit (30.0f, 450.0f, m.hz); c.gravesDb = juce::jlimit (-15.0f, 15.0f, m.db); break;
                case conMediosGraves: c.mgHz = juce::jlimit (150.0f, 2500.0f, m.hz); c.mgDb = juce::jlimit (-15.0f, 15.0f, m.db); c.mgQ = juce::jlimit (0.4f, 4.0f, m.q); break;
                case conMediosAgudos: c.maHz = juce::jlimit (600.0f, 8000.0f, m.hz); c.maDb = juce::jlimit (-15.0f, 15.0f, m.db); c.maQ = juce::jlimit (0.4f, 4.0f, m.q); break;
                case conAgudos:       c.agudosHz = juce::jlimit (1500.0f, 16000.0f, m.hz); c.agudosDb = juce::jlimit (-15.0f, 15.0f, m.db); break;
                default: break;
            }
        }
        else
        {
            auto& l = a.lam;
            switch (m.banda)
            {
                case lamGraves:
                    l.gravesPaso = pasoMasCercano (pasosGravesLampara(), m.hz);
                    if (m.db >= 0) l.realce = juce::jlimit (0.0f, 10.0f, m.db / kDbRealce);
                    else           l.atenuar = juce::jlimit (0.0f, 10.0f, -m.db / kDbAtenuar);
                    break;
                case lamMedios:
                    l.mediosPaso = pasoMasCercano (pasosMediosLampara(), m.hz);
                    l.mediosDb = juce::jlimit (-10.0f, 10.0f, m.db);
                    break;
                case lamAire:
                    l.airePaso = pasoMasCercano (pasosAireLampara(), m.hz);
                    l.aire = juce::jlimit (0.0f, 10.0f, m.db / kDbAire);
                    break;
                case lamSuavizar:
                    l.suavizar = juce::jlimit (0.0f, 10.0f, -m.db / kDbSuavizar);
                    break;
                default: break;
            }
        }
    }
    return a;
}

// ============================================================================
namespace
{
inline double logCosh (double x) noexcept
{
    const double a = std::abs (x);
    return a + std::log1p (std::exp (-2.0 * a)) - 0.69314718055994531;
}
} // namespace

void Motor::preparar (double sampleRate, int numCanales)
{
    sr = sampleRate;
    canales = juce::jlimit (1, kMaxCanales, numCanales);
    rDc = (float) (1.0 - juce::MathConstants<double>::twoPi * 10.0 / sr);
    reiniciar();
}

void Motor::reiniciar()
{
    for (auto& c : estados)
        for (auto& e : c)
            e.reset();
    for (auto& s : sat)
        s = {};
    hayAjustes = false;
}

void Motor::recalcular (const Ajustes& a)
{
    const auto nuevos = armarFiltros (a, sr, a.personalidad == dinamico ? gDinActual.data() : nullptr);
    // Si cambió la forma de la cadena (se prendió o apagó una banda), los estados no sirven.
    if (nuevos.n != filtros.n)
        for (auto& c : estados)
            for (auto& e : c)
                e.reset();
    filtros = nuevos;
    const float sal = a.personalidad == consola ? a.con.salidaDb
                    : a.personalidad == lampara ? a.lam.salidaDb
                    : a.personalidad == grafico ? a.gra.salidaDb
                    : a.personalidad == claseA ? a.ca.salidaDb
                    : a.personalidad == aire ? a.ai.salidaDb : 0.0f;
    ganSalida = desdeDbAGanancia (sal);
}

bool Motor::detectarDinamico (const juce::AudioBuffer<float>& buffer, int i0, int m) noexcept
{
    const auto& d = suave.din;
    const int ch = std::min (buffer.getNumChannels(), canales);
    const float kA = (float) std::exp (-(double) m / (std::max (0.1, (double) d.ataqueMs) * 0.001 * sr));
    const float kR = (float) std::exp (-(double) m / (std::max (1.0, (double) d.relajoMs) * 0.001 * sr));
    bool cambio = false;
    for (size_t b = 0; b < 2; ++b)
    {
        const auto& banda = d.b[b];
        detector[b].pasaBanda (sr, banda.hz, banda.q);
        double e = 0;
        for (int i = 0; i < m; ++i)
        {
            float x = 0;
            for (int c = 0; c < ch; ++c)
                x += buffer.getSample (c, i0 + i);
            x /= (float) std::max (1, ch);
            const float y = estDetector[b].procesar (detector[b], x);
            e += (double) y * y;
        }
        const float nivel = aDb (e / std::max (1, m));
        envDin[b] = nivel > envDin[b] ? nivel + (envDin[b] - nivel) * kA : nivel + (envDin[b] - nivel) * kR;
        const float sobra = std::max (0.0f, envDin[b] - banda.umbralDb);
        const float g = banda.rangoDb < 0 ? -std::min (-banda.rangoDb, sobra * 0.6f)
                                          : std::min (banda.rangoDb, sobra * 0.6f);
        if (std::abs (g - gDinActual[b]) > 0.02f)
        {
            gDinActual[b] = g;
            cambio = true;
        }
        gDin[b].store (g, std::memory_order_relaxed);
    }
    return cambio;
}

void Motor::procesar (juce::AudioBuffer<float>& buffer, const Ajustes& pedido) noexcept
{
    if (! pedido.encendido)
    {
        if (hayAjustes)
            reiniciar();
        return;
    }

    if (! hayAjustes || pedido.personalidad != suave.personalidad)
    {
        suave = pedido;
        hayAjustes = true;
        for (auto& c : estados)
            for (auto& e : c)
                e.reset();
        for (auto& s : sat)
            s = {};
        recalcular (suave);
    }

    // Suavizado de un polo por sub-bloque (~30 ms): mover una perilla no hace clic.
    const float k = (float) (1.0 - std::exp (-(double) kSub / (0.03 * sr)));
    auto seguir = [k] (float& v, float objetivo, bool& cambio)
    {
        if (std::abs (v - objetivo) < 1.0e-4f)
        {
            cambio = cambio || std::abs (v - objetivo) > 0.0f;
            v = objetivo;
            return;
        }
        v += (objetivo - v) * k;
        cambio = true;
    };

    const int n = buffer.getNumSamples();
    const int ch = std::min (buffer.getNumChannels(), canales);
    const bool esConsola = pedido.personalidad == consola;

    for (int i0 = 0; i0 < n; i0 += kSub)
    {
        bool cambio = false;
        auto& s = suave;
        const auto& p = pedido;
        if (s.lam.gravesPaso != p.lam.gravesPaso || s.lam.mediosPaso != p.lam.mediosPaso || s.lam.airePaso != p.lam.airePaso)
        {
            s.lam.gravesPaso = p.lam.gravesPaso;
            s.lam.mediosPaso = p.lam.mediosPaso;
            s.lam.airePaso = p.lam.airePaso;
            cambio = true;
        }
        seguir (s.lam.realce, p.lam.realce, cambio);
        seguir (s.lam.atenuar, p.lam.atenuar, cambio);
        seguir (s.lam.mediosDb, p.lam.mediosDb, cambio);
        seguir (s.lam.aire, p.lam.aire, cambio);
        seguir (s.lam.suavizar, p.lam.suavizar, cambio);
        seguir (s.lam.calor, p.lam.calor, cambio);
        seguir (s.lam.salidaDb, p.lam.salidaDb, cambio);
        seguir (s.con.pasaAltosHz, p.con.pasaAltosHz, cambio);
        seguir (s.con.gravesHz, p.con.gravesHz, cambio);
        seguir (s.con.gravesDb, p.con.gravesDb, cambio);
        seguir (s.con.mgHz, p.con.mgHz, cambio);
        seguir (s.con.mgDb, p.con.mgDb, cambio);
        seguir (s.con.mgQ, p.con.mgQ, cambio);
        seguir (s.con.maHz, p.con.maHz, cambio);
        seguir (s.con.maDb, p.con.maDb, cambio);
        seguir (s.con.maQ, p.con.maQ, cambio);
        seguir (s.con.agudosHz, p.con.agudosHz, cambio);
        seguir (s.con.agudosDb, p.con.agudosDb, cambio);
        seguir (s.con.mordida, p.con.mordida, cambio);
        seguir (s.con.salidaDb, p.con.salidaDb, cambio);
        for (int b = 0; b < kBandasGrafico; ++b)
            seguir (s.gra.db[(size_t) b], p.gra.db[(size_t) b], cambio);
        seguir (s.gra.salidaDb, p.gra.salidaDb, cambio);
        seguir (s.dig.pasaAltosHz, p.dig.pasaAltosHz, cambio);
        seguir (s.dig.pasaBajosHz, p.dig.pasaBajosHz, cambio);
        for (size_t b = 0; b < 3; ++b)
        {
            seguir (s.dig.c[b].hz, p.dig.c[b].hz, cambio);
            seguir (s.dig.c[b].db, p.dig.c[b].db, cambio);
            seguir (s.dig.c[b].q, p.dig.c[b].q, cambio);
        }
        s.din = p.din; // el Dinámico ya se mueve suave por su detector
        if (s.ca.pasaAltosPaso != p.ca.pasaAltosPaso || s.ca.gravesPaso != p.ca.gravesPaso || s.ca.mediosPaso != p.ca.mediosPaso
            || s.ai.airePaso != p.ai.airePaso)
        {
            s.ca.pasaAltosPaso = p.ca.pasaAltosPaso;
            s.ca.gravesPaso = p.ca.gravesPaso;
            s.ca.mediosPaso = p.ca.mediosPaso;
            s.ai.airePaso = p.ai.airePaso;
            cambio = true;
        }
        seguir (s.ca.gravesDb, p.ca.gravesDb, cambio);
        seguir (s.ca.mediosDb, p.ca.mediosDb, cambio);
        seguir (s.ca.agudosDb, p.ca.agudosDb, cambio);
        seguir (s.ca.hierro, p.ca.hierro, cambio);
        seguir (s.ca.salidaDb, p.ca.salidaDb, cambio);
        for (size_t b = 0; b < (size_t) kBandasAire; ++b)
            seguir (s.ai.db[b], p.ai.db[b], cambio);
        seguir (s.ai.aireDb, p.ai.aireDb, cambio);
        seguir (s.ai.salidaDb, p.ai.salidaDb, cambio);

        if (s.personalidad == dinamico)
            cambio = detectarDinamico (buffer, i0, std::min (kSub, n - i0)) || cambio;
        if (cambio)
            recalcular (s);

        const int m = std::min (kSub, n - i0);
        const bool esClaseA = s.personalidad == claseA;
        const float drive = esConsola ? s.con.mordida
                          : s.personalidad == lampara ? s.lam.calor
                          : esClaseA ? s.ca.hierro : 0.0f;
        const bool saturar = drive > 0.01f;

        // Lámpara: válvula asimétrica (pares). Consola: transformador simétrico (impares).
        // Clase A: el hierro del transformador, mayormente impar con un poco de par.
        const double kIn = esConsola ? 1.0 + drive * 0.4 : (esClaseA ? 1.0 + drive * 0.35 : 1.0 + drive * 0.3);
        const double sesgo = esConsola ? 0.0 : (esClaseA ? 0.12 : 0.3);
        const double tSesgo = std::tanh (sesgo);
        const double normal = kIn * (1.0 - tSesgo * tSesgo); // pendiente en 0: señales bajas pasan igual

        for (int c = 0; c < ch; ++c)
        {
            auto* d = buffer.getWritePointer (c) + i0;
            auto& est = estados[(size_t) c];
            for (int f = 0; f < filtros.n; ++f)
            {
                const auto& bq = filtros.b[(size_t) f];
                auto& e = est[(size_t) f];
                for (int i = 0; i < m; ++i)
                    d[i] = e.procesar (bq, d[i]);
            }

            auto& st = sat[(size_t) c];
            if (saturar)
            {
                for (int i = 0; i < m; ++i)
                {
                    const double u = kIn * (double) d[i] + sesgo;
                    const double G = logCosh (u) - tSesgo * (u - sesgo);
                    const double du = u - st.x1;
                    double y;
                    if (std::abs (du) > 1.0e-5)
                        y = (G - st.g1) / du;
                    else
                        y = std::tanh (0.5 * (u + st.x1)) - tSesgo;
                    st.x1 = u;
                    st.g1 = G;
                    float salidaSat = (float) (y / normal);
                    if (! esConsola) // la asimetría deja continua: se saca
                    {
                        const float x = salidaSat;
                        salidaSat = x - st.dcX + rDc * st.dcY;
                        st.dcX = x;
                        st.dcY = salidaSat;
                    }
                    d[i] = salidaSat;
                }
            }
            else
            {
                st = {};
            }

            if (std::abs (ganSalida - 1.0f) > 1.0e-5f)
                juce::FloatVectorOperations::multiply (d, ganSalida, m);
        }
    }
}

} // namespace culpable::eq
