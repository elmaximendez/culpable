#include "EscenaEq.h"

namespace culpable
{

using namespace estilo;

namespace
{
juce::Colour acentoDe (int personalidad)
{
    return personalidad == eq::consola ? color::rojo : color::cinta;
}

juce::Colour colorEstado (Dinamica::Estado e)
{
    switch (e)
    {
        case Dinamica::Estado::aplastada: return color::rojo;
        case Dinamica::Estado::salta:     return color::cinta;
        case Dinamica::Estado::enRegla:   return color::verde;
        case Dinamica::Estado::sinDatos:  break;
    }
    return color::gris;
}
} // namespace

// ============================================================================
EscenaEq::Perilla::Perilla (juce::AudioProcessorValueTreeState& v, const juce::String& id, const juce::String& n, bool bipolar)
    : param (v.getParameter (id)), nombre (n), union_ (v, id, slider)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setPopupDisplayEnabled (false, false, nullptr);
    if (param != nullptr)
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}

void EscenaEq::Perilla::setAcento (juce::Colour c)
{
    slider.getProperties().set ("acento", (juce::int64) c.getARGB());
    slider.repaint();
}

void EscenaEq::Perilla::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom (26);
    slider.setBounds (r.withSizeKeepingCentre (std::min (r.getWidth(), r.getHeight()), r.getHeight()));
}

void EscenaEq::Perilla::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().removeFromBottom (26).toFloat();
    g.setColour (color::gris);
    g.setFont (rotulo (9.0f));
    g.drawText (nombre.toUpperCase(), r.removeFromTop (12.0f), juce::Justification::centred, false);
    g.setColour (color::tiza);
    g.setFont (maquina (10.5f));
    g.drawText (param != nullptr ? param->getCurrentValueAsText() : juce::String(), r, juce::Justification::centred, false);
}

// ============================================================================
EscenaEq::EscenaEq (VictimaProcessor& p)
    : proc (p), unionEncendido (p.parametros, "eq_on", encendido)
{
    for (auto* b : { &botonLampara, &botonConsola })
    {
        b->setClickingTogglesState (false);
        b->setColour (juce::TextButton::buttonOnColourId, color::manilaOscuro);
        addAndMakeVisible (*b);
    }
    botonLampara.onClick = [this] { elegir (eq::lampara); };
    botonConsola.onClick = [this] { elegir (eq::consola); };
    botonLampara.setTooltip (T ("Lámpara: ") + eq::caracterPersonalidad (eq::lampara));
    botonConsola.setTooltip (T ("Consola: ") + eq::caracterPersonalidad (eq::consola));

    encendido.setTooltip (T ("Prender o apagar el EQ de la escena"));
    addAndMakeVisible (encendido);

    medirDeNuevo.setTooltip (T ("Olvida lo medido y vuelve a medir la dinámica desde ahora"));
    medirDeNuevo.onClick = [this] { proc.medirDinamicaDeNuevo(); };
    addAndMakeVisible (medirDeNuevo);

    auto& v = proc.parametros;
    auto nueva = [&] (const char* id, const char* nombre, bool bipolar = false) -> Perilla*
    {
        perillas.push_back (std::make_unique<Perilla> (v, id, T (nombre), bipolar));
        addChildComponent (*perillas.back());
        return perillas.back().get();
    };

    // Lámpara
    {
        auto& gs = grupos[(size_t) eq::lampara];
        gs.push_back ({ T ("GRAVES"), { nueva ("lam_gr_hz", "Hz"), nueva ("lam_gr_realce", "Realce"), nueva ("lam_gr_atenuar", "Atenuar") }, {} });
        gs.push_back ({ T ("MEDIOS"), { nueva ("lam_me_hz", "Hz"), nueva ("lam_me_db", "Medios", true) }, {} });
        gs.push_back ({ T ("AIRE"), { nueva ("lam_ai_hz", "Hz"), nueva ("lam_ai_realce", "Aire"), nueva ("lam_suavizar", "Suavizar") }, {} });
        gs.push_back ({ T ("VÁLVULA"), { nueva ("lam_calor", "Calor"), nueva ("lam_salida", "Salida", true) }, {} });
    }
    // Consola
    {
        auto& gs = grupos[(size_t) eq::consola];
        gs.push_back ({ T ("PASA ALTOS"), { nueva ("con_pa_hz", "Hz") }, {} });
        gs.push_back ({ T ("GRAVES"), { nueva ("con_gr_hz", "Hz"), nueva ("con_gr_db", "dB", true) }, {} });
        gs.push_back ({ T ("MEDIOS GRAVES"), { nueva ("con_mg_hz", "Hz"), nueva ("con_mg_db", "dB", true), nueva ("con_mg_q", "Q") }, {} });
        gs.push_back ({ T ("MEDIOS AGUDOS"), { nueva ("con_ma_hz", "Hz"), nueva ("con_ma_db", "dB", true), nueva ("con_ma_q", "Q") }, {} });
        gs.push_back ({ T ("AGUDOS"), { nueva ("con_ag_hz", "Hz"), nueva ("con_ag_db", "dB", true) }, {} });
        gs.push_back ({ T ("TRANSFORMADOR"), { nueva ("con_mordida", "Mordida"), nueva ("con_salida", "Salida", true) }, {} });
    }
    for (int pers = 0; pers < eq::cantidadPersonalidades; ++pers)
        for (auto& gr : grupos[(size_t) pers])
            for (auto* k : gr.perillas)
                k->setAcento (acentoDe (pers));

    sincronizar();
}

EscenaEq::~EscenaEq() = default;

void EscenaEq::elegir (int personalidad)
{
    eq::escribir (proc.parametros, "eq_tipo", (float) personalidad);
    sincronizar();
}

void EscenaEq::sincronizar()
{
    const auto a = proc.ajustesEq();
    if (a.personalidad != personalidadVista)
    {
        personalidadVista = a.personalidad;
        for (int pers = 0; pers < eq::cantidadPersonalidades; ++pers)
            for (auto& gr : grupos[(size_t) pers])
                for (auto* k : gr.perillas)
                    k->setVisible (pers == a.personalidad);
        botonLampara.setToggleState (a.personalidad == eq::lampara, juce::dontSendNotification);
        botonConsola.setToggleState (a.personalidad == eq::consola, juce::dontSendNotification);
        botonLampara.setColour (juce::TextButton::textColourOnId, color::cinta);
        botonConsola.setColour (juce::TextButton::textColourOnId, color::rojo);
        resized();
    }
    medirDeNuevo.setEnabled (proc.dinamica().segundosVoz > 0 || proc.dinamica().texto.isNotEmpty());
    repaint();
}

void EscenaEq::tick()
{
    const auto a = proc.ajustesEq();
    if (! hayVistos || ! (a == vistos))
    {
        vistos = a;
        hayVistos = true;
        sincronizar();
    }
}

// ----------------------------------------------------------------------------
void EscenaEq::paint (juce::Graphics& g)
{
    const auto a = proc.ajustesEq();
    dibujarChasis (g, getLocalBounds().toFloat());

    // Cabecera: rótulo de la escena y lo que dictó el Detective.
    {
        auto t = zonaCabecera.toFloat();
        t.removeFromLeft ((float) (encendido.getRight() - zonaCabecera.getX()) + 14.0f);
        t.removeFromRight ((float) zonaDinamica.getWidth() + 12.0f);
        g.setColour (color::tinta);
        g.setFont (rotulo (10.0f));
        g.drawText (T ("ESCENA DEL CRIMEN"), t, juce::Justification::centredLeft, false);

        auto d = zonaCabecera.toFloat().removeFromRight ((float) zonaDinamica.getWidth());
        d.removeFromRight ((float) medirDeNuevo.getWidth() + 8.0f);
        g.setColour (color::tinta);
        g.setFont (rotulo (10.0f));
        g.drawText (T ("DINÁMICA POR BANDA"), d, juce::Justification::centredLeft, false);
    }

    dibujarPantalla (g, zonaCurva.toFloat(), a.encendido ? acentoDe (a.personalidad).withAlpha (0.25f) : juce::Colours::transparentBlack, 10.0f);
    dibujarCurva (g, zonaCurva.toFloat().reduced (8.0f, 6.0f));

    dibujarPantalla (g, zonaDinamica.toFloat(), juce::Colours::transparentBlack, 10.0f);
    dibujarDinamica (g, zonaDinamica.toFloat().reduced (10.0f, 6.0f));

    // Módulos hundidos con su rótulo, uno por grupo de perillas.
    for (auto& gr : grupos[(size_t) a.personalidad])
    {
        dibujarModulo (g, gr.zona.toFloat(), 8.0f);
        g.setColour (color::gris);
        g.setFont (rotulo (9.0f));
        g.drawText (gr.titulo, gr.zona.toFloat().removeFromTop (16.0f).withTrimmedTop (3.0f), juce::Justification::centred, false);
    }
}

void EscenaEq::dibujarCurva (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto a = proc.ajustesEq();
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    constexpr float lo = 20.0f, hi = 20000.0f, rangoDb = 15.0f;
    auto xDe = [&] (float hz) { return r.getX() + r.getWidth() * std::log (hz / lo) / std::log (hi / lo); };
    auto yDe = [&] (float db) { return r.getCentreY() - r.getHeight() * 0.5f * juce::jlimit (-1.0f, 1.0f, db / rangoDb); };

    // Grilla
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        g.drawVerticalLine ((int) xDe (hz), r.getY(), r.getBottom());
    for (float db : { -10.0f, -5.0f, 5.0f, 10.0f })
        g.drawHorizontalLine ((int) yDe (db), r.getX(), r.getRight());
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawHorizontalLine ((int) yDe (0.0f), r.getX(), r.getRight());
    g.setColour (color::gris.withAlpha (0.8f));
    g.setFont (maquina (9.0f));
    for (auto [hz, txt] : { std::pair<float, const char*> { 100.0f, "100" }, { 1000.0f, "1k" }, { 10000.0f, "10k" } })
        g.drawText (txt, juce::Rectangle<float> (30.0f, 10.0f).withPosition (xDe (hz) + 2.0f, r.getBottom() - 10.0f), juce::Justification::left, false);

    const auto f = eq::armarFiltros (a, sr);
    const float salida = a.personalidad == eq::consola ? a.con.salidaDb : a.lam.salidaDb;
    juce::Path curva, relleno;
    const int puntos = std::max (2, (int) r.getWidth() / 2);
    for (int i = 0; i <= puntos; ++i)
    {
        const float x = r.getX() + r.getWidth() * (float) i / (float) puntos;
        const float hz = lo * std::pow (hi / lo, (float) i / (float) puntos);
        const float y = yDe (eq::respuestaDb (f, sr, std::min (hz, (float) sr * 0.49f)) + salida);
        if (i == 0)
            curva.startNewSubPath (x, y);
        else
            curva.lineTo (x, y);
    }
    relleno = curva;
    relleno.lineTo (r.getRight(), yDe (0.0f));
    relleno.lineTo (r.getX(), yDe (0.0f));
    relleno.closeSubPath();

    const auto col = a.encendido ? acentoDe (a.personalidad) : color::gris;
    g.setColour (col.withAlpha (a.encendido ? 0.16f : 0.06f));
    g.fillPath (relleno);
    if (a.encendido)
    {
        g.setColour (col.withAlpha (0.25f));
        g.strokePath (curva, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (col);
    g.strokePath (curva, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Arriba a la izquierda: lo que dictó el Detective, o el carácter de la personalidad.
    {
        auto t = r.withHeight (14.0f).withTrimmedRight (90.0f);
        const auto sentencia = proc.sentenciaEqDetective();
        if (sentencia.isNotEmpty())
        {
            const auto rot = proc.eqEnApelacion() ? T ("APELACIÓN · ") : T ("SENTENCIA DEL DETECTIVE · ");
            g.setColour (proc.eqEnApelacion() ? color::gris : color::rojo);
            g.setFont (rotulo (9.5f));
            g.drawText (rot, t, juce::Justification::centredLeft, false);
            t.removeFromLeft ((float) juce::GlyphArrangement::getStringWidthInt (rotulo (9.5f), rot) + 2.0f);
            g.setColour (color::tiza);
            g.setFont (maquina (11.0f));
            g.drawFittedText (sentencia, t.toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);
        }
        else
        {
            g.setColour (color::gris);
            g.setFont (maquina (10.0f));
            g.drawFittedText (eq::nombrePersonalidad (a.personalidad).toUpperCase() + T (" · ") + eq::caracterPersonalidad (a.personalidad),
                              t.toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);
        }
    }

    // Cuánto calienta la saturación
    const float drive = a.personalidad == eq::consola ? a.con.mordida : a.lam.calor;
    if (a.encendido && drive > 0.05f)
    {
        g.setColour (col.withAlpha (0.9f));
        g.setFont (rotulo (9.0f));
        g.drawText ((a.personalidad == eq::consola ? T ("MORDIDA ") : T ("CALOR ")) + juce::String (drive, 1).replaceCharacter ('.', ','),
                    r.withTrimmedBottom (r.getHeight() - 12.0f), juce::Justification::topRight, false);
    }
    if (! a.encendido)
    {
        g.setColour (color::gris);
        g.setFont (rotulo (11.0f));
        g.drawText (T ("EQ APAGADO"), r, juce::Justification::centred, false);
    }
}

void EscenaEq::dibujarDinamica (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& inf = proc.dinamica();
    constexpr float maxEscala = 24.0f;

    auto pie = r.removeFromBottom (24.0f);
    const float ancho = r.getWidth() / (float) Dinamica::kBandas;
    bool alguna = false;
    for (int b = 0; b < Dinamica::kBandas; ++b)
    {
        const auto& l = inf.banda[(size_t) b];
        auto col = juce::Rectangle<float> (r.getX() + ancho * (float) b, r.getY(), ancho, r.getHeight()).reduced (ancho * 0.28f, 2.0f);
        auto yDe = [&] (float db) { return col.getBottom() - col.getHeight() * juce::jlimit (0.0f, 1.0f, db / maxEscala); };

        // Riel, zona esperada y lo medido
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (col, 3.0f);
        if (l.estado != Dinamica::Estado::sinDatos || l.maxDb > 0)
        {
            g.setColour (color::verde.withAlpha (0.13f));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (col.getX(), yDe (l.maxDb), col.getRight(), yDe (l.minDb)));
        }
        if (l.estado != Dinamica::Estado::sinDatos)
        {
            alguna = true;
            const auto c = colorEstado (l.estado);
            auto barra = juce::Rectangle<float>::leftTopRightBottom (col.getX() + 2.0f, yDe (l.rangoDb), col.getRight() - 2.0f, col.getBottom() - 1.0f);
            dibujarHalo (g, { barra.getCentreX(), barra.getY() }, ancho * 0.6f, c, 0.25f);
            g.setColour (c.withAlpha (0.75f));
            g.fillRoundedRectangle (barra, 2.0f);
            g.setColour (c.brighter (0.3f));
            g.fillRect (barra.withHeight (2.0f));
        }

        auto t = juce::Rectangle<float> (r.getX() + ancho * (float) b, pie.getY(), ancho, pie.getHeight());
        g.setColour (color::gris);
        g.setFont (rotulo (8.5f));
        g.drawText (juce::String (Dinamica::bandas()[(size_t) b].nombre).toUpperCase(), t.removeFromTop (11.0f), juce::Justification::centred, false);
        g.setColour (colorEstado (l.estado));
        g.setFont (maquina (9.0f, true));
        g.drawText (l.estado == Dinamica::Estado::sinDatos ? T ("—") : nombreEstado (l.estado), t, juce::Justification::centred, false);
    }
    if (! alguna)
    {
        g.setColour (color::gris);
        g.setFont (maquina (10.0f));
        g.drawFittedText (inf.texto.isNotEmpty() ? inf.texto : T ("Dale play: mido la dinámica de cada banda mientras canta."),
                          r.reduced (6.0f, 0.0f).withTrimmedBottom (r.getHeight() * 0.35f).toNearestInt(), juce::Justification::centred, 3);
    }
}

void EscenaEq::resized()
{
    auto r = getLocalBounds().reduced (14, 12);

    zonaCabecera = r.removeFromTop (28);
    {
        auto c = zonaCabecera;
        botonLampara.setBounds (c.removeFromLeft (100));
        c.removeFromLeft (4);
        botonConsola.setBounds (c.removeFromLeft (100));
        c.removeFromLeft (10);
        encendido.setBounds (c.removeFromLeft (56));
        medirDeNuevo.setBounds (c.removeFromRight (124));
    }
    r.removeFromTop (8);

    auto medio = r.removeFromTop (92);
    const int anchoDin = juce::jlimit (260, 340, getWidth() / 3);
    zonaDinamica = medio.removeFromRight (anchoDin);
    medio.removeFromRight (12);
    zonaCurva = medio;
    r.removeFromTop (8);
    zonaPerillas = r;

    // Perillas de la personalidad elegida, agrupadas en módulos.
    const int pers = juce::jlimit (0, 1, proc.ajustesEq().personalidad);
    for (int p = 0; p < eq::cantidadPersonalidades; ++p)
    {
        auto& gs = grupos[(size_t) p];
        int total = 0;
        for (auto& gr : gs)
            total += (int) gr.perillas.size();
        const int separacion = 8;
        const float celda = (float) (zonaPerillas.getWidth() - separacion * ((int) gs.size() - 1)) / (float) std::max (1, total);
        float x = (float) zonaPerillas.getX();
        for (auto& gr : gs)
        {
            const int w = juce::roundToInt (celda * (float) gr.perillas.size());
            gr.zona = juce::Rectangle<int> ((int) x, zonaPerillas.getY(), w, zonaPerillas.getHeight());
            auto adentro = gr.zona.withTrimmedTop (15).reduced (2, 2);
            const int wk = adentro.getWidth() / (int) gr.perillas.size();
            for (auto* k : gr.perillas)
            {
                k->setBounds (adentro.removeFromLeft (wk));
                k->setVisible (p == pers);
            }
            x += (float) (w + separacion);
        }
    }
}

} // namespace culpable
