#include "EscenaEq.h"

namespace culpable
{

using namespace estilo;

namespace
{
juce::Colour acentoDe (int personalidad)
{
    switch (personalidad)
    {
        case eq::consola:  return color::rojo;
        case eq::grafico:  return juce::Colour (0xffe07b39);
        case eq::digital:  return juce::Colour (0xff5fb8d6);
        case eq::dinamico: return juce::Colour (0xffb58be6);
        case eq::claseA:   return juce::Colour (0xff6fbf73);
        case eq::aire:     return juce::Colour (0xffe6d28a);
        default: break;
    }
    return color::cinta;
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

const juce::Colour kAzul { 0xff5f9fd6 };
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
    g.drawFittedText (mayus (nombre), r.removeFromTop (12.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
    g.setColour (color::tiza);
    g.setFont (maquina (10.5f));
    g.drawFittedText (param != nullptr ? param->getCurrentValueAsText() : juce::String(), r.toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

// ============================================================================
EscenaEq::Solapa::Solapa (EscenaEq& e, int m) : juce::Button ({}), modulo (m), escena (e)
{
    setTooltip (T ("Clic: abrir la solapa · Clic en la luz: prender o apagar ") + cadena::nombreModulo (m));
}

void EscenaEq::Solapa::mouseUp (const juce::MouseEvent& e)
{
    juce::Button::mouseUp (e);
    if (! getLocalBounds().contains (e.getPosition()))
        return;
    if (e.x < 26)
        escena.alternar (modulo);
    else
        escena.elegirSolapa (modulo);
}

void EscenaEq::Solapa::paintButton (juce::Graphics& g, bool resaltado, bool)
{
    const bool elegida = escena.elegida == modulo;
    const bool on = escena.encendido (modulo);
    const auto acento = escena.acentoModulo (modulo);
    auto r = getLocalBounds().toFloat().reduced (1.0f);

    if (elegida)
        dibujarSombra (g, r, 7.0f, 0.8f);
    auto fondo = elegida ? color::manila.brighter (0.08f) : color::hundido;
    if (resaltado && ! elegida)
        fondo = fondo.brighter (0.1f);
    g.setColour (fondo);
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (r, 7.0f, 1.0f);
    if (elegida)
    {
        g.setColour (acento);
        g.fillRoundedRectangle (r.withHeight (2.5f).reduced (8.0f, 0.0f), 1.0f);
    }

    // Luz de encendido
    const juce::Point<float> c (r.getX() + 14.0f, r.getCentreY());
    if (on)
        dibujarHalo (g, c, 10.0f, acento, 0.5f);
    g.setColour (on ? acento : juce::Colour (0xff2a2d33));
    g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (c));
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (c), 1.0f);

    // Número en la cadena y nombre
    const auto orden = escena.proc.orden();
    int pos = 0;
    for (int i = 0; i < cadena::cantidadModulos; ++i)
        if (orden[(size_t) i] == modulo)
            pos = i;
    auto t = r.withTrimmedLeft (26.0f);
    g.setColour (color::gris);
    g.setFont (maquina (9.0f));
    g.drawText (juce::String (pos + 1), t.removeFromLeft (12.0f), juce::Justification::centredLeft, false);
    g.setColour (elegida ? color::tiza : (on ? color::tinta : color::gris));
    g.setFont (rotulo (10.5f));
    g.drawFittedText (mayus (cadena::nombreModulo (modulo)), t.toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
}

// ============================================================================
EscenaEq::EscenaEq (VictimaProcessor& p) : proc (p)
{
    for (int m = 0; m < cadena::cantidadModulos; ++m)
    {
        solapas.push_back (std::make_unique<Solapa> (*this, m));
        addAndMakeVisible (*solapas.back());
    }

    izquierda.setTooltip (T ("Mover la solapa elegida un lugar antes en la cadena"));
    derecha.setTooltip (T ("Mover la solapa elegida un lugar después en la cadena"));
    izquierda.onClick = [this] { mover (-1); };
    derecha.onClick = [this] { mover (1); };
    addAndMakeVisible (izquierda);
    addAndMakeVisible (derecha);

    antes.setTooltip (T ("Escuchar sin la cadena, con el mismo volumen (para que no te engañe que suene más fuerte)"));
    despues.setTooltip (T ("Escuchar con la cadena"));
    for (auto* b : { &antes, &despues })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (4711);
        addAndMakeVisible (*b);
    }
    antes.onClick = [this] { if (antes.getToggleState()) proc.setAntesCadena (true); };
    despues.onClick = [this] { if (despues.getToggleState()) proc.setAntesCadena (false); };

    proponer.setTooltip (T ("Culpable arma la cadena entera según cómo se mueve la voz antes de la cadena"));
    proponer.setColour (juce::TextButton::buttonColourId, color::rojo);
    proponer.setColour (juce::TextButton::textColourOffId, color::tiza);
    proponer.onClick = [this] { proc.proponerCadena(); };
    addAndMakeVisible (proponer);
    volver.setTooltip (T ("Deja la cadena como estaba antes de la propuesta"));
    volver.onClick = [this] { proc.deshacerPropuesta(); };
    addChildComponent (volver);

    medirDeNuevo.setTooltip (T ("Olvida lo medido y vuelve a medir la dinámica desde ahora"));
    medirDeNuevo.onClick = [this] { proc.medirDinamicaDeNuevo(); };
    addAndMakeVisible (medirDeNuevo);

    // Tipos de cada solapa
    auto sumarTipos = [this] (int m, int cuantos, juce::String (*nombre) (int))
    {
        for (int i = 0; i < cuantos; ++i)
        {
            auto b = std::make_unique<juce::TextButton> (mayus (nombre (i)));
            b->setColour (juce::TextButton::buttonOnColourId, color::manilaOscuro);
            b->onClick = [this, m, i] { eq::escribir (proc.parametros, idTipo (m), (float) i); sincronizar(); };
            addChildComponent (*b);
            tipos[(size_t) m].push_back (std::move (b));
        }
    };
    sumarTipos (cadena::modEq, eq::cantidadPersonalidades, eq::nombrePersonalidad);
    sumarTipos (cadena::modCompresor, cadena::cantidadModelos, cadena::nombreModelo);
    sumarTipos (cadena::modSaturacion, cadena::cantidadCaracteres, cadena::nombreCaracter);
    sumarTipos (cadena::modLimitador, cadena::cantidadTiposLim, cadena::nombreTipoLimitador);
    for (int i = 0; i < eq::cantidadPersonalidades; ++i)
        tipos[cadena::modEq][(size_t) i]->setTooltip (eq::nombrePersonalidad (i) + ": " + eq::caracterPersonalidad (i));
    for (int i = 0; i < cadena::cantidadModelos; ++i)
        tipos[cadena::modCompresor][(size_t) i]->setTooltip (cadena::nombreModelo (i) + ": " + cadena::caracterModelo (i));
    for (int i = 0; i < cadena::cantidadCaracteres; ++i)
        tipos[cadena::modSaturacion][(size_t) i]->setTooltip (cadena::nombreCaracter (i) + ": " + cadena::caracterCaracter (i));

    auto& v = proc.parametros;
    auto nueva = [&] (const juce::String& id, const juce::String& nombre, bool bipolar = false) -> Perilla*
    {
        perillas.push_back (std::make_unique<Perilla> (v, id, nombre, bipolar));
        addChildComponent (*perillas.back());
        return perillas.back().get();
    };

    {
        auto& gs = grupos[eq::lampara];
        gs.push_back ({ T ("GRAVES"), { nueva ("lam_gr_hz", "Hz"), nueva ("lam_gr_realce", "Realce"), nueva ("lam_gr_atenuar", "Atenuar") }, {} });
        gs.push_back ({ T ("MEDIOS"), { nueva ("lam_me_hz", "Hz"), nueva ("lam_me_db", "Medios", true) }, {} });
        gs.push_back ({ T ("AIRE"), { nueva ("lam_ai_hz", "Hz"), nueva ("lam_ai_realce", "Aire"), nueva ("lam_suavizar", "Suavizar") }, {} });
        gs.push_back ({ T ("VÁLVULA"), { nueva ("lam_calor", "Calor"), nueva ("lam_salida", "Salida", true) }, {} });
    }
    {
        auto& gs = grupos[eq::consola];
        gs.push_back ({ T ("PASA ALTOS"), { nueva ("con_pa_hz", "Hz") }, {} });
        gs.push_back ({ T ("GRAVES"), { nueva ("con_gr_hz", "Hz"), nueva ("con_gr_db", "dB", true) }, {} });
        gs.push_back ({ T ("MEDIOS GRAVES"), { nueva ("con_mg_hz", "Hz"), nueva ("con_mg_db", "dB", true), nueva ("con_mg_q", "Q") }, {} });
        gs.push_back ({ T ("MEDIOS AGUDOS"), { nueva ("con_ma_hz", "Hz"), nueva ("con_ma_db", "dB", true), nueva ("con_ma_q", "Q") }, {} });
        gs.push_back ({ T ("AGUDOS"), { nueva ("con_ag_hz", "Hz"), nueva ("con_ag_db", "dB", true) }, {} });
        gs.push_back ({ T ("TRANSFORMADOR"), { nueva ("con_mordida", "Mordida"), nueva ("con_salida", "Salida", true) }, {} });
    }
    {
        auto& gs = grupos[eq::grafico];
        Grupo bandas { T ("BANDAS · Q PROPORCIONAL"), {}, {} };
        const char* ids[] = { "gra_31", "gra_63", "gra_125", "gra_250", "gra_500", "gra_1k", "gra_2k", "gra_4k", "gra_8k", "gra_16k" };
        for (int i = 0; i < eq::kBandasGrafico; ++i)
            bandas.perillas.push_back (nueva (ids[i], textoHz (eq::frecuenciasGrafico()[(size_t) i]).replace (",25", "").replace (",5", ""), true));
        gs.push_back (bandas);
        gs.push_back ({ T ("SALIDA"), { nueva ("gra_salida", "Salida", true) }, {} });
    }
    {
        auto& gs = grupos[eq::digital];
        gs.push_back ({ T ("FILTROS"), { nueva ("dig_pa_hz", "Pasa altos"), nueva ("dig_pb_hz", "Pasa bajos") }, {} });
        for (int i = 1; i <= 3; ++i)
        {
            const auto n = juce::String (i);
            gs.push_back ({ T ("CAMPANA ") + n, { nueva ("dig_" + n + "_hz", "Hz"), nueva ("dig_" + n + "_db", "dB", true), nueva ("dig_" + n + "_q", "Q") }, {} });
        }
    }
    {
        auto& gs = grupos[eq::dinamico];
        for (int i = 1; i <= 2; ++i)
        {
            const auto n = juce::String (i);
            gs.push_back ({ T ("BANDA ") + n, { nueva ("din_" + n + "_hz", "Hz"), nueva ("din_" + n + "_q", "Q"),
                                                 nueva ("din_" + n + "_umbral", "Umbral"), nueva ("din_" + n + "_rango", "Rango", true) }, {} });
        }
        gs.push_back ({ T ("TIEMPOS"), { nueva ("din_ataque", "Ataque"), nueva ("din_relajo", "Relajo") }, {} });
    }
    {
        auto& gs = grupos[eq::claseA];
        gs.push_back ({ T ("PASA ALTOS"), { nueva ("ca_pa", "Hz") }, {} });
        gs.push_back ({ T ("GRAVES"), { nueva ("ca_gr_hz", "Hz"), nueva ("ca_gr_db", "dB", true) }, {} });
        gs.push_back ({ T ("MEDIOS"), { nueva ("ca_me_hz", "Hz"), nueva ("ca_me_db", "dB", true) }, {} });
        gs.push_back ({ T ("AGUDOS 12K"), { nueva ("ca_ag_db", "dB", true) }, {} });
        gs.push_back ({ T ("TRANSFORMADOR"), { nueva ("ca_hierro", "Hierro"), nueva ("ca_salida", "Salida", true) }, {} });
    }
    {
        auto& gs = grupos[eq::aire];
        gs.push_back ({ T ("BANDAS ANCHAS"), { nueva ("ai_sub", "Sub", true), nueva ("ai_40", "40", true), nueva ("ai_160", "160", true),
                                                nueva ("ai_650", "650", true), nueva ("ai_2k5", "2,5k", true) }, {} });
        gs.push_back ({ T ("AIRE"), { nueva ("ai_hz", "Hz"), nueva ("ai_db", "Aire") }, {} });
        gs.push_back ({ T ("SALIDA"), { nueva ("ai_salida", "Salida", true) }, {} });
    }
    {
        auto& gs = grupos[vistaComp];
        gs.push_back ({ T ("FOCO"), { nueva ("comp_foco", "Zona") }, {} });
        gs.push_back ({ T ("COMPRESIÓN"), { nueva ("comp_umbral", "Umbral"), nueva ("comp_ratio", "Ratio") }, {} });
        gs.push_back ({ T ("TIEMPOS"), { nueva ("comp_ataque", "Ataque"), nueva ("comp_relajo", "Relajo") }, {} });
        gs.push_back ({ T ("SALIDA"), { nueva ("comp_ganancia", "Ganancia", true), nueva ("comp_mezcla", "Mezcla") }, {} });
    }
    {
        auto& gs = grupos[vistaSat];
        gs.push_back ({ T ("SATURACIÓN"), { nueva ("sat_drive", "Drive"), nueva ("sat_tono", "Tono", true) }, {} });
        gs.push_back ({ T ("SALIDA"), { nueva ("sat_mezcla", "Mezcla"), nueva ("sat_salida", "Salida", true) }, {} });
    }
    {
        auto& gs = grupos[vistaLim];
        gs.push_back ({ T ("LIMITADOR"), { nueva ("lim_entrada", "Entrada"), nueva ("lim_techo", "Techo"), nueva ("lim_relajo", "Relajo") }, {} });
    }

    for (int vista = 0; vista < cantidadVistas; ++vista)
    {
        const auto acento = vista < vistaComp ? acentoDe (vista)
                          : vista == vistaComp ? color::rojo : (vista == vistaSat ? color::cinta : kAzul);
        for (auto& gr : grupos[(size_t) vista])
            for (auto* k : gr.perillas)
                k->setAcento (acento);
    }

    sincronizar();
}

EscenaEq::~EscenaEq() = default;

const char* EscenaEq::idEncendido (int m)
{
    static const char* ids[] = { "eq_on", "comp_on", "sat_on", "lim_on" };
    return ids[juce::jlimit (0, 3, m)];
}

const char* EscenaEq::idTipo (int m)
{
    static const char* ids[] = { "eq_tipo", "comp_modelo", "sat_caracter", "lim_tipo" };
    return ids[juce::jlimit (0, 3, m)];
}

bool EscenaEq::encendido (int m) const
{
    if (auto* p = proc.parametros.getRawParameterValue (idEncendido (m)))
        return p->load() > 0.5f;
    return false;
}

void EscenaEq::alternar (int m)
{
    eq::escribir (proc.parametros, idEncendido (m), encendido (m) ? 0.0f : 1.0f);
    elegirSolapa (m);
}

void EscenaEq::mover (int delta)
{
    auto o = proc.orden();
    for (int i = 0; i < cadena::cantidadModulos; ++i)
        if (o[(size_t) i] == elegida)
        {
            const int j = i + delta;
            if (j >= 0 && j < cadena::cantidadModulos)
            {
                std::swap (o[(size_t) i], o[(size_t) j]);
                proc.setOrden (o);
            }
            break;
        }
    resized();
    repaint();
}

int EscenaEq::vistaActual() const
{
    switch (elegida)
    {
        case cadena::modCompresor:  return vistaComp;
        case cadena::modSaturacion: return vistaSat;
        case cadena::modLimitador:  return vistaLim;
        default: break;
    }
    return proc.ajustesEq().personalidad;
}

juce::Colour EscenaEq::acentoModulo (int m) const
{
    switch (m)
    {
        case cadena::modCompresor:  return color::rojo;
        case cadena::modSaturacion: return color::cinta;
        case cadena::modLimitador:  return kAzul;
        default: break;
    }
    return acentoDe (proc.ajustesEq().personalidad);
}

void EscenaEq::elegirSolapa (int m)
{
    elegida = juce::jlimit (0, (int) cadena::cantidadModulos - 1, m);
    vistaVista = -1;
    sincronizar();
}

void EscenaEq::sincronizar()
{
    const int vista = vistaActual();
    if (vista != vistaVista)
    {
        vistaVista = vista;
        for (int m = 0; m < cadena::cantidadModulos; ++m)
            for (auto& b : tipos[(size_t) m])
                b->setVisible (m == elegida);
        resized();
    }
    // Qué tipo está elegido en cada solapa
    for (int m = 0; m < cadena::cantidadModulos; ++m)
    {
        int actual = 0;
        if (auto* p = proc.parametros.getRawParameterValue (idTipo (m)))
            actual = juce::roundToInt (p->load());
        for (int i = 0; i < (int) tipos[(size_t) m].size(); ++i)
        {
            auto& b = *tipos[(size_t) m][(size_t) i];
            b.setToggleState (i == actual, juce::dontSendNotification);
            b.setColour (juce::TextButton::textColourOnId, acentoModulo (m));
        }
    }
    antes.setToggleState (proc.antesDeLaCadena(), juce::dontSendNotification);
    despues.setToggleState (! proc.antesDeLaCadena(), juce::dontSendNotification);
    antes.setButtonText (proc.antesDeLaCadena() ? T ("ANTES ") + textoDb (-proc.compensacionCadenaDb(), 1, true) : T ("ANTES"));
    if (volver.isVisible() != proc.puedeDeshacerPropuesta())
    {
        volver.setVisible (proc.puedeDeshacerPropuesta());
        resized();
    }
    for (auto& s : solapas)
        s->repaint();
    repaint();
}

void EscenaEq::tick()
{
    const auto a = proc.ajustesEq();
    const auto c = proc.ajustesCadena();
    if (! hayVistos || ! (a == vistos) || ! (c == vistosCadena))
    {
        vistos = a;
        vistosCadena = c;
        hayVistos = true;
        sincronizar();
    }
    // Medidores y el Dinámico se mueven solos.
    const float red = elegida == cadena::modCompresor ? proc.reduccionCompresorDb()
                    : elegida == cadena::modLimitador ? proc.reduccionLimitadorDb() : 0.0f;
    const bool dinamico = elegida == cadena::modEq && a.personalidad == eq::dinamico;
    if (std::abs (red - reduccionVista) > 0.05f || dinamico)
    {
        reduccionVista = red;
        repaint (zonaPantalla);
    }
}

// ----------------------------------------------------------------------------
void EscenaEq::paint (juce::Graphics& g)
{
    dibujarChasis (g, getLocalBounds().toFloat());

    // Línea que une las solapas con el panel
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawHorizontalLine (zonaSolapas.getBottom() + 4, (float) zonaSolapas.getX(), (float) getWidth() - 14.0f);

    g.setColour (color::tinta);
    g.setFont (rotulo (10.0f));
    g.drawText (T ("DINÁMICA POR BANDA"), zonaTituloDin.toFloat(), juce::Justification::centredLeft, false);

    const auto acento = acentoModulo (elegida);
    const bool on = encendido (elegida);
    dibujarPantalla (g, zonaPantalla.toFloat(), on ? acento.withAlpha (0.22f) : juce::Colours::transparentBlack, 10.0f);
    auto pant = zonaPantalla.toFloat().reduced (8.0f, 6.0f);
    switch (elegida)
    {
        case cadena::modCompresor:  dibujarCompresor (g, pant); break;
        case cadena::modSaturacion: dibujarSaturacion (g, pant); break;
        case cadena::modLimitador:  dibujarLimitador (g, pant); break;
        default:                    dibujarCurva (g, pant); break;
    }
    if (! on)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (zonaPantalla.toFloat().reduced (2.0f), 9.0f);
        g.setColour (color::gris);
        g.setFont (rotulo (11.0f));
        g.drawText (mayus (cadena::nombreModulo (elegida)) + T (" APAGADO · prendelo con la luz de la solapa"),
                    zonaPantalla.toFloat(), juce::Justification::centred, false);
    }

    dibujarPantalla (g, zonaDinamica.toFloat(), juce::Colours::transparentBlack, 10.0f);
    dibujarDinamica (g, zonaDinamica.toFloat().reduced (10.0f, 6.0f));

    for (auto& gr : grupos[(size_t) vistaActual()])
    {
        dibujarModulo (g, gr.zona.toFloat(), 8.0f);
        g.setColour (color::gris);
        g.setFont (rotulo (9.0f));
        g.drawText (gr.titulo, gr.zona.toFloat().removeFromTop (16.0f).withTrimmedTop (3.0f), juce::Justification::centred, false);
    }
}

void EscenaEq::dibujarLeyenda (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& rot, const juce::String& texto, juce::Colour c)
{
    auto t = r.withHeight (14.0f).withTrimmedRight (90.0f);
    if (rot.isNotEmpty())
    {
        g.setColour (c);
        g.setFont (rotulo (9.5f));
        g.drawText (rot, t, juce::Justification::centredLeft, false);
        t.removeFromLeft ((float) juce::GlyphArrangement::getStringWidthInt (rotulo (9.5f), rot) + 2.0f);
        g.setColour (color::tiza);
        g.setFont (maquina (11.0f));
    }
    else
    {
        g.setColour (color::gris);
        g.setFont (maquina (10.0f));
    }
    g.drawFittedText (texto, t.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

void EscenaEq::dibujarMedidor (juce::Graphics& g, juce::Rectangle<float> r, float red, juce::Colour c)
{
    constexpr float escala = 20.0f;
    auto riel = r.removeFromTop (r.getHeight() - 14.0f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (riel, 3.0f);
    const float h = riel.getHeight() * juce::jlimit (0.0f, 1.0f, red / escala);
    if (h > 0.5f)
    {
        auto barra = riel.withHeight (h).reduced (2.0f, 0.0f);
        dibujarHalo (g, { barra.getCentreX(), barra.getBottom() }, riel.getWidth(), c, 0.3f);
        g.setColour (c.withAlpha (0.85f));
        g.fillRoundedRectangle (barra, 2.0f);
    }
    g.setColour (color::gris);
    g.setFont (maquina (9.0f));
    for (float db : { 6.0f, 12.0f, 18.0f })
        g.fillRect (juce::Rectangle<float> (riel.getX(), riel.getY() + riel.getHeight() * db / escala, 3.0f, 1.0f));
    g.setColour (color::tiza);
    g.setFont (maquina (10.0f, true));
    g.drawText (red > 0.05f ? textoDb (-red) : T ("0 dB"), r.expanded (20.0f, 0.0f), juce::Justification::centredBottom, false);
}

void EscenaEq::dibujarCompresor (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto c = proc.ajustesCadena().comp;
    dibujarLeyenda (g, r, proc.textoPropuesta().isNotEmpty() ? T ("PROPUESTA · ") : juce::String(),
                    proc.textoPropuesta().isNotEmpty() ? proc.textoPropuesta()
                                                       : mayus (cadena::nombreModelo (c.modelo)) + T (" · ") + cadena::caracterModelo (c.modelo),
                    color::rojo);
    r.removeFromTop (16.0f);
    auto medidor = r.removeFromRight (36.0f);
    dibujarMedidor (g, medidor.reduced (6.0f, 0.0f), proc.reduccionCompresorDb(), color::rojo);
    r.removeFromRight (8.0f);

    // Curva de transferencia: entrada → salida, de −60 a 0 dB
    auto cuadro = r.withSizeKeepingCentre (std::min (r.getWidth() * 0.45f, r.getHeight() * 1.8f), r.getHeight()).withX (r.getX());
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    for (float db : { -48.0f, -36.0f, -24.0f, -12.0f })
    {
        const float x = cuadro.getX() + cuadro.getWidth() * (db + 60.0f) / 60.0f;
        const float y = cuadro.getBottom() - cuadro.getHeight() * (db + 60.0f) / 60.0f;
        g.drawVerticalLine ((int) x, cuadro.getY(), cuadro.getBottom());
        g.drawHorizontalLine ((int) y, cuadro.getX(), cuadro.getRight());
    }
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawLine (cuadro.getX(), cuadro.getBottom(), cuadro.getRight(), cuadro.getY(), 1.0f);
    juce::Path p;
    for (int i = 0; i <= 60; ++i)
    {
        const float in = -60.0f + (float) i;
        const float out = juce::jlimit (-60.0f, 6.0f, cadena::curvaCompresor (c, in));
        const juce::Point<float> pt (cuadro.getX() + cuadro.getWidth() * (float) i / 60.0f, cuadro.getBottom() - cuadro.getHeight() * (out + 60.0f) / 60.0f);
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    g.setColour (color::rojo.withAlpha (0.25f));
    g.strokePath (p, juce::PathStrokeType (5.0f));
    g.setColour (color::rojo);
    g.strokePath (p, juce::PathStrokeType (1.8f));

    // Datos a máquina al costado
    auto t = r.withTrimmedLeft (cuadro.getWidth() + 16.0f);
    juce::StringArray lineas;
    lineas.add (T ("Foco: ") + cadena::nombreFoco (c.foco));
    lineas.add (T ("Umbral ") + textoDb (c.umbralDb) + T ("  ·  ") + (c.ratio >= 19.95f && c.modelo == cadena::fet ? T ("todos los botones") : juce::String (c.ratio, 1).replaceCharacter ('.', ',') + ":1"));
    lineas.add (T ("Ataque ") + juce::String (c.ataqueMs, 1).replaceCharacter ('.', ',') + T (" ms  ·  relajo ") + juce::String (juce::roundToInt (c.relajoMs)) + " ms");
    g.setColour (color::tinta);
    g.setFont (maquina (10.5f));
    g.drawFittedText (lineas.joinIntoString ("\n"), t.toNearestInt(), juce::Justification::centredLeft, 3, 0.8f);
}

void EscenaEq::dibujarSaturacion (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto s = proc.ajustesCadena().sat;
    dibujarLeyenda (g, r, {}, mayus (cadena::nombreCaracter (s.caracter)) + T (" · ") + cadena::caracterCaracter (s.caracter), color::cinta);
    r.removeFromTop (16.0f);
    auto cuadro = r.withWidth (std::min (r.getWidth() * 0.4f, r.getHeight() * 1.6f));
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawHorizontalLine ((int) cuadro.getCentreY(), cuadro.getX(), cuadro.getRight());
    g.drawVerticalLine ((int) cuadro.getCentreX(), cuadro.getY(), cuadro.getBottom());
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawLine (cuadro.getX(), cuadro.getBottom(), cuadro.getRight(), cuadro.getY(), 1.0f);
    juce::Path p;
    for (int i = 0; i <= 80; ++i)
    {
        const float x = -1.5f + 3.0f * (float) i / 80.0f;
        const float y = juce::jlimit (-1.5f, 1.5f, cadena::curvaSaturacion (s, x));
        const juce::Point<float> pt (cuadro.getX() + cuadro.getWidth() * (float) i / 80.0f, cuadro.getCentreY() - cuadro.getHeight() * 0.5f * y / 1.5f);
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    g.setColour (color::cinta.withAlpha (0.25f));
    g.strokePath (p, juce::PathStrokeType (5.0f));
    g.setColour (color::cinta);
    g.strokePath (p, juce::PathStrokeType (1.8f));

    auto t = r.withTrimmedLeft (cuadro.getWidth() + 16.0f);
    g.setColour (color::tinta);
    g.setFont (maquina (10.5f));
    g.drawFittedText (T ("Drive ") + juce::String (s.drive, 1).replaceCharacter ('.', ',') + T ("  ·  mezcla ") + juce::String (juce::roundToInt (s.mezcla)) + " %\n"
                      + T ("Tono ") + textoDb (s.tonoDb, 1, true) + T (" arriba de 5 kHz\nSin latencia (anti-aliasing por antiderivada)"),
                      t.toNearestInt(), juce::Justification::centredLeft, 3, 0.8f);
}

void EscenaEq::dibujarLimitador (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto l = proc.ajustesCadena().lim;
    dibujarLeyenda (g, r, {}, l.tipo == cadena::limClip ? T ("CLIP · lineal hasta el 70 % del techo y después redondea: nunca lo pasa")
                                                         : T ("SUAVE · codo ancho: agarra los picos al instante y suelta despacio"), kAzul);
    r.removeFromTop (16.0f);
    auto medidor = r.removeFromRight (36.0f);
    dibujarMedidor (g, medidor.reduced (6.0f, 0.0f), proc.reduccionLimitadorDb(), kAzul);
    g.setColour (color::tinta);
    g.setFont (maquina (10.5f));
    g.drawFittedText (T ("Techo ") + textoDb (l.techoDb) + T ("  ·  entra ") + textoDb (l.entradaDb, 1, true) + "\n"
                      + T ("Relajo ") + juce::String (juce::roundToInt (l.relajoMs)) + T (" ms  ·  sin anticipación: no agrega latencia"),
                      r.reduced (4.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 3, 0.8f);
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

    const float gd[2] = { proc.gananciaDinamicaEq (0), proc.gananciaDinamicaEq (1) };
    const bool esDinamico = a.personalidad == eq::dinamico;
    const auto f = eq::armarFiltros (a, sr, esDinamico ? gd : nullptr);
    const float salida = a.personalidad == eq::consola ? a.con.salidaDb
                       : a.personalidad == eq::lampara ? a.lam.salidaDb
                       : a.personalidad == eq::grafico ? a.gra.salidaDb
                       : a.personalidad == eq::claseA ? a.ca.salidaDb
                       : a.personalidad == eq::aire ? a.ai.salidaDb : 0.0f;
    if (esDinamico)
    {
        // Hasta dónde puede llegar cada banda, punteado
        const auto tope = eq::armarFiltros (a, sr);
        juce::Path fantasma;
        const int pts = std::max (2, (int) r.getWidth() / 3);
        for (int i = 0; i <= pts; ++i)
        {
            const float x = r.getX() + r.getWidth() * (float) i / (float) pts;
            const float hz = lo * std::pow (hi / lo, (float) i / (float) pts);
            const float y = yDe (eq::respuestaDb (tope, sr, std::min (hz, (float) sr * 0.49f)));
            if (i == 0) fantasma.startNewSubPath (x, y); else fantasma.lineTo (x, y);
        }
        juce::Path punteado;
        const float rayas[] = { 3.0f, 4.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (punteado, fantasma, rayas, 2);
        g.setColour (acentoDe (a.personalidad).withAlpha (0.45f));
        g.fillPath (punteado);
    }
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

    // Arriba a la izquierda: lo que dictó el Detective, o el carácter del tipo de EQ.
    const auto sentencia = proc.sentenciaEqDetective();
    if (sentencia.isNotEmpty())
        dibujarLeyenda (g, r, proc.eqEnApelacion() ? T ("APELACIÓN · ") : T ("SENTENCIA DEL DETECTIVE · "), sentencia,
                        proc.eqEnApelacion() ? color::gris : color::rojo);
    else
        dibujarLeyenda (g, r, {}, mayus (eq::nombrePersonalidad (a.personalidad)) + T (" · ") + eq::caracterPersonalidad (a.personalidad), color::gris);

    // Cuánto calienta la saturación
    const float drive = a.personalidad == eq::consola ? a.con.mordida
                      : a.personalidad == eq::lampara ? a.lam.calor
                      : a.personalidad == eq::claseA ? a.ca.hierro : 0.0f;
    if (a.encendido && drive > 0.05f)
    {
        g.setColour (col.withAlpha (0.9f));
        g.setFont (rotulo (9.0f));
        g.drawText ((a.personalidad == eq::consola ? T ("MORDIDA ") : a.personalidad == eq::claseA ? T ("HIERRO ") : T ("CALOR ")) + juce::String (drive, 1).replaceCharacter ('.', ','),
                    r.withTrimmedBottom (r.getHeight() - 12.0f), juce::Justification::topRight, false);
    }
}

void EscenaEq::dibujarDinamica (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& inf = proc.dinamica();
    const auto& ent = proc.dinamicaEntrada();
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

        // Cómo llegaba antes de la cadena: una marca fina, para ver qué cambió.
        if (const auto& e = ent.banda[(size_t) b]; e.estado != Dinamica::Estado::sinDatos)
        {
            g.setColour (color::tiza.withAlpha (0.7f));
            g.fillRect (juce::Rectangle<float> (col.getX() - 3.0f, yDe (e.rangoDb) - 0.5f, col.getWidth() + 6.0f, 1.5f));
        }

        auto t = juce::Rectangle<float> (r.getX() + ancho * (float) b, pie.getY(), ancho, pie.getHeight());
        g.setColour (color::gris);
        g.setFont (rotulo (8.5f));
        g.drawText (mayus (T (Dinamica::bandas()[(size_t) b].nombre)), t.removeFromTop (11.0f), juce::Justification::centred, false);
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

    // Fila 1: solapas en el orden de la cadena, flechas, apelar y proponer
    auto f1 = r.removeFromTop (30);
    {
        auto derechaFila = f1.removeFromRight (std::min (440, f1.getWidth() / 2));
        proponer.setBounds (derechaFila.removeFromRight (150));
        if (volver.isVisible())
        {
            derechaFila.removeFromRight (6);
            volver.setBounds (derechaFila.removeFromRight (74));
        }
        derechaFila.removeFromRight (12);
        despues.setBounds (derechaFila.removeFromRight (84));
        derechaFila.removeFromRight (4);
        antes.setBounds (derechaFila.removeFromRight (proc.antesDeLaCadena() ? 120 : 84));

        zonaSolapas = f1;
        const auto orden = proc.orden();
        const int ancho = std::min (112, (f1.getWidth() - 70) / cadena::cantidadModulos);
        for (int i = 0; i < cadena::cantidadModulos; ++i)
        {
            const int m = orden[(size_t) i];
            solapas[(size_t) m]->setBounds (f1.removeFromLeft (ancho - 4));
            f1.removeFromLeft (4);
        }
        f1.removeFromLeft (4);
        izquierda.setBounds (f1.removeFromLeft (30));
        f1.removeFromLeft (2);
        derecha.setBounds (f1.removeFromLeft (30));
    }
    r.removeFromTop (10);

    const int anchoDin = juce::jlimit (260, 340, getWidth() / 3);

    // Fila 2: tipos de la solapa elegida | título de la dinámica
    auto f2 = r.removeFromTop (26);
    {
        auto der = f2.removeFromRight (anchoDin);
        medirDeNuevo.setBounds (der.removeFromRight (124));
        zonaTituloDin = der;
        f2.removeFromRight (12);
        auto& ts = tipos[(size_t) elegida];
        const int w = std::min (104, f2.getWidth() / std::max (1, (int) ts.size()));
        for (auto& b : ts)
        {
            b->setBounds (f2.removeFromLeft (w - 4));
            f2.removeFromLeft (4);
        }
    }
    r.removeFromTop (6);

    // Fila 3: pantalla | dinámica
    auto medio = r.removeFromTop (96);
    zonaDinamica = medio.removeFromRight (anchoDin);
    medio.removeFromRight (12);
    zonaPantalla = medio;
    r.removeFromTop (8);
    zonaPerillas = r;

    // Fila 4: perillas de la vista actual, agrupadas en módulos
    const int vista = vistaActual();
    for (int v = 0; v < cantidadVistas; ++v)
    {
        auto& gs = grupos[(size_t) v];
        int total = 0;
        for (auto& gr : gs)
            total += (int) gr.perillas.size();
        const int separacion = 8;
        const float maxCelda = 92.0f;
        const float celda = std::min (maxCelda, (float) (zonaPerillas.getWidth() - separacion * ((int) gs.size() - 1)) / (float) std::max (1, total));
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
                k->setVisible (v == vista);
            }
            x += (float) (w + separacion);
        }
    }
}

} // namespace culpable
