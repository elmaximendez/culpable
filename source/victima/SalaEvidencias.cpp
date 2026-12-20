#include "SalaEvidencias.h"

namespace culpable
{

using namespace estilo;

namespace
{
constexpr int kAnchoBolsa = 104;
constexpr int kSeparacion = 10;
} // namespace

class SalaEvidencias::Bolsa : public juce::Component
{
public:
    Bolsa (SalaEvidencias& s, int i) : sala (s), indice (i)
    {
        const auto& e = sala.proc.evidencias()[(size_t) indice];
        fader.setSliderStyle (juce::Slider::LinearVertical);
        fader.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        fader.setRange (e.tipo == TipoEvidencia::aspereza ? -12.0 : -24.0, 0.0, 0.5);
        fader.setDoubleClickReturnValue (true, 0.0);
        fader.setValue (e.gananciaDb, juce::dontSendNotification);
        fader.setTooltip (e.tipo == TipoEvidencia::aspereza ? T ("EQ dinámico en la zona que raspa, sólo en esta vocal")
                          : e.tipo == TipoEvidencia::respiracion ? T ("Baja esta respiración sola, en toda la banda: el ataque de la frase queda intacto")
                                                                 : T ("Baja esta ese sola, en toda la banda: si no la tocás, el audio queda igual"));
        fader.onValueChange = [this] { sala.moverFader (indice, (float) fader.getValue()); };
        addAndMakeVisible (fader);

        sola.setButtonText ("Sola");
        contexto.setButtonText ("Contexto");
        sola.setTooltip (e.tipo == TipoEvidencia::respiracion ? T ("Escuchar sólo esta respiración (con el transporte parado)")
                                                              : T ("Escuchar sólo esta ese (con el transporte parado)"));
        contexto.setTooltip (T ("Escucharla con la frase alrededor"));
        sola.onClick = [this] { sala.proc.escuchar (indice, false); };
        contexto.onClick = [this] { sala.proc.escuchar (indice, true); };
        addAndMakeVisible (sola);
        addAndMakeVisible (contexto);
    }

    void refrescar()
    {
        const auto& e = sala.proc.evidencias()[(size_t) indice];
        fader.setValue (e.gananciaDb, juce::dontSendNotification);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto& e = sala.proc.evidencias()[(size_t) indice];
        auto r = getLocalBounds().toFloat().reduced (5.0f, 3.0f).withTrimmedBottom (4.0f);
        const bool sel = sala.seleccion.count (indice) > 0;

        // Sombra difusa sobre la mesa (o halo amarillo si está seleccionada)
        if (sel)
            resplandor (g, r, color::cinta, 7.0f, 0.55f);
        else
            sombraSuave (g, r.reduced (2.0f, 0.0f), 7.0f, 0.55f, 3.0f);

        // Bolsa de plástico con cierre rojo
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff7f8f9), r.getX(), r.getY(),
                                                 juce::Colour (0xffd9dce0), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (color::rojo);
        g.fillRect (r.getX(), r.getY() + 6.0f, r.getWidth(), 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawHorizontalLine ((int) r.getY() + 6, r.getX(), r.getRight());

        // Brillo del plástico: un reflejo en diagonal desde la lámpara
        {
            juce::Path reflejo;
            reflejo.startNewSubPath (r.getX() + 4.0f, r.getY() + 14.0f);
            reflejo.lineTo (r.getX() + r.getWidth() * 0.55f, r.getY() + 14.0f);
            reflejo.lineTo (r.getX() + 4.0f, r.getY() + r.getHeight() * 0.42f);
            reflejo.closeSubPath();
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.55f), r.getX(), r.getY() + 14.0f,
                                                     juce::Colours::white.withAlpha (0.0f), r.getX() + r.getWidth() * 0.3f,
                                                     r.getY() + r.getHeight() * 0.25f, false));
            g.fillPath (reflejo);
        }

        g.setColour (sel ? color::cinta : juce::Colours::black.withAlpha (0.22f));
        g.drawRoundedRectangle (r, 4.0f, sel ? 2.0f : 1.0f);

        auto t = r.reduced (6.0f).withTrimmedTop (10.0f);
        g.setColour (color::tinta);
        g.setFont (maquina (11.0f, true));
        g.drawText (T ("EVIDENCIA"), t.removeFromTop (13), juce::Justification::centred);
        g.setFont (maquina (17.0f, true));
        g.drawText ("#" + juce::String (e.numero).paddedLeft ('0', 3), t.removeFromTop (20), juce::Justification::centred);

        g.setFont (maquina (12.0f));
        juce::String palabra = e.palabra.isNotEmpty() ? T ("'") + e.palabra + T ("'")
                             : e.tipo == TipoEvidencia::aspereza ? T ("vocal larga")
                             : e.tipo == TipoEvidencia::respiracion ? T ("antes de cantar") : T ("sin letra");
        g.drawFittedText (palabra, t.removeFromTop (16).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        g.setFont (maquina (11.0f));
        g.drawText (formatoTiempo ((double) e.inicio / sala.proc.getSampleRate()), t.removeFromTop (14), juce::Justification::centred);

        // Tipo
        auto etiqueta = t.removeFromTop (16).reduced (8.0f, 1.0f);
        const auto colorTipo = e.tipo == TipoEvidencia::suave ? juce::Colour (0xff2f6fa3)
                             : e.tipo == TipoEvidencia::dura ? juce::Colour (0xff7a3fa0)
                             : e.tipo == TipoEvidencia::aspereza ? juce::Colour (0xffb5651d)
                                                                 : juce::Colour (0xff3d7f73);
        g.setGradientFill (juce::ColourGradient (colorTipo.brighter (0.2f), 0.0f, etiqueta.getY(),
                                                 colorTipo.darker (0.1f), 0.0f, etiqueta.getBottom(), false));
        g.fillRoundedRectangle (etiqueta, 3.0f);
        g.setColour (juce::Colours::white);
        g.setFont (maquina (10.0f, true));
        g.drawText (nombreTipo (e.tipo).toUpperCase() + (e.letraConsonante.isNotEmpty() ? " (" + e.letraConsonante + ")" : juce::String()),
                    etiqueta, juce::Justification::centred);

        // Peligrosidad
        t.removeFromTop (4);
        auto barra = t.removeFromTop (8).reduced (6.0f, 0.0f);
        g.setColour (juce::Colours::black.withAlpha (0.15f));
        g.fillRect (barra);
        const float peligro = juce::jlimit (0.0f, 1.0f, (e.peligroDb + 6.0f) / 18.0f);
        const auto colorPeligro = juce::Colour::fromHSV (juce::jmap (peligro, 0.33f, 0.0f), 0.8f, 0.85f, 1.0f);
        g.setGradientFill (juce::ColourGradient (colorPeligro.brighter (0.3f), 0.0f, barra.getY(),
                                                 colorPeligro.darker (0.1f), 0.0f, barra.getBottom(), false));
        g.fillRect (barra.withWidth (barra.getWidth() * peligro));

        // Valor del fader
        const auto zonaValor = getLocalBounds().toFloat().reduced (8.0f).removeFromBottom (58.0f).removeFromTop (14.0f);
        g.setColour (e.gananciaDb < -0.05f ? color::rojo : color::gris);
        g.setFont (maquina (12.0f, true));
        g.drawText (textoDb (e.gananciaDb), zonaValor, juce::Justification::centred);
        if (std::abs (e.sugeridaDb) > 0.05f)
        {
            g.setColour (color::tinta.withAlpha (0.55f));
            g.setFont (maquina (10.0f));
            g.drawText (T ("sug. ") + textoDb (e.sugeridaDb), zonaValor.translated (0, -14), juce::Justification::centred);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10);
        r.removeFromTop (128);
        auto abajo = r.removeFromBottom (44);
        contexto.setBounds (abajo.removeFromBottom (20));
        abajo.removeFromBottom (2);
        sola.setBounds (abajo.removeFromBottom (20));
        r.removeFromBottom (32);
        fader.setBounds (r.withSizeKeepingCentre (36, r.getHeight()));
    }

    void mouseDown (const juce::MouseEvent& ev) override
    {
        sala.clicEnBolsa (indice, ev.mods);
    }

    SalaEvidencias& sala;
    const int indice;
    juce::Slider fader;
    juce::TextButton sola, contexto;
};

// ============================================================================
SalaEvidencias::SalaEvidencias (VictimaProcessor& p) : proc (p)
{
    vista.setViewedComponent (&mesa, false);
    vista.setScrollBarsShown (false, true);
    vista.setScrollBarThickness (10);
    addAndMakeVisible (vista);
}

SalaEvidencias::~SalaEvidencias()
{
    bolsas.clear();
}

void SalaEvidencias::actualizar()
{
    bolsas.clear();
    const auto& caso = proc.evidencias();

    std::vector<int> idx;
    for (int i = 0; i < (int) caso.size(); ++i)
    {
        const auto t = caso[(size_t) i].tipo;
        const bool pasa = filtro == Filtro::todas
                       || (filtro == Filtro::suaves && t == TipoEvidencia::suave)
                       || (filtro == Filtro::duras && t == TipoEvidencia::dura)
                       || (filtro == Filtro::asperezas && t == TipoEvidencia::aspereza)
                       || (filtro == Filtro::respiraciones && t == TipoEvidencia::respiracion);
        if (pasa)
            idx.push_back (i);
    }
    if (orden == Orden::peligro)
        std::stable_sort (idx.begin(), idx.end(), [&] (int a, int b) { return caso[(size_t) a].peligroDb > caso[(size_t) b].peligroDb; });

    // La selección se mantiene sólo para lo que sigue a la vista.
    std::set<int> nueva;
    for (auto i : idx)
        if (seleccion.count (i))
            nueva.insert (i);
    seleccion = nueva;

    for (auto i : idx)
        mesa.addAndMakeVisible (bolsas.add (new Bolsa (*this, i)));
    resized();
    repaint();
}

void SalaEvidencias::refrescarValores()
{
    for (auto* b : bolsas)
        b->refrescar();
}

void SalaEvidencias::setFiltro (Filtro f)
{
    filtro = f;
    actualizar();
}

void SalaEvidencias::setOrden (Orden o)
{
    orden = o;
    actualizar();
}

void SalaEvidencias::seleccionarTodas()
{
    for (auto* b : bolsas)
        seleccion.insert (b->indice);
    for (auto* b : bolsas)
        b->repaint();
    if (alCambiarSeleccion) alCambiarSeleccion();
}

void SalaEvidencias::limpiarSeleccion()
{
    seleccion.clear();
    for (auto* b : bolsas)
        b->repaint();
    if (alCambiarSeleccion) alCambiarSeleccion();
}

void SalaEvidencias::clicEnBolsa (int indice, const juce::ModifierKeys& mods)
{
    if (mods.isShiftDown() && ultimoClic >= 0)
    {
        // Rango en el orden visible
        int a = -1, b = -1;
        for (int k = 0; k < bolsas.size(); ++k)
        {
            if (bolsas[k]->indice == ultimoClic) a = k;
            if (bolsas[k]->indice == indice) b = k;
        }
        if (a >= 0 && b >= 0)
            for (int k = std::min (a, b); k <= std::max (a, b); ++k)
                seleccion.insert (bolsas[k]->indice);
    }
    else if (mods.isCommandDown() || mods.isCtrlDown())
    {
        if (seleccion.count (indice)) seleccion.erase (indice);
        else seleccion.insert (indice);
    }
    else
    {
        const bool yaSola = seleccion.size() == 1 && seleccion.count (indice);
        seleccion.clear();
        if (! yaSola)
            seleccion.insert (indice);
    }
    ultimoClic = indice;
    for (auto* b : bolsas)
        b->repaint();
    if (alCambiarSeleccion) alCambiarSeleccion();
}

void SalaEvidencias::moverFader (int indice, float nuevoDb)
{
    const float anterior = proc.evidencias()[(size_t) indice].gananciaDb;
    proc.setGanancia (indice, nuevoDb);

    // Si la bolsa está seleccionada junto con otras, se bajan todas juntas.
    if (seleccion.count (indice) && seleccion.size() > 1)
    {
        std::vector<int> otras;
        for (auto i : seleccion)
            if (i != indice)
                otras.push_back (i);
        proc.moverGanancias (otras, nuevoDb - anterior);
        refrescarValores();
    }
    for (auto* b : bolsas)
        if (b->indice == indice)
            b->repaint();
}

void SalaEvidencias::paint (juce::Graphics& g)
{
    // Mesa de evidencias
    auto r = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff34363b), r.getX(), r.getY(),
                                             juce::Colour (0xff222327), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (juce::Colours::black.withAlpha (0.22f));
    for (float y = r.getY() + 12; y < r.getBottom(); y += 22)
        g.drawHorizontalLine ((int) y, r.getX() + 4, r.getRight() - 4);

    // La lámpara cuelga sobre la mesa
    g.saveState();
    g.reduceClipRegion (r.toNearestInt());
    charcoDeLuz (g, r, { r.getCentreX(), r.getY() + r.getHeight() * 0.15f }, std::max (r.getWidth(), r.getHeight()) * 0.65f,
                 luz::calida, 0.10f);
    // Bordes hundidos: la mesa está un escalón más abajo que el resto
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.35f), 0.0f, r.getY(),
                                             juce::Colours::black.withAlpha (0.0f), 0.0f, r.getY() + 12.0f, false));
    g.fillRect (r.withHeight (12.0f));
    g.restoreState();
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);

    if (bolsas.isEmpty())
    {
        g.setColour (color::gris);
        g.setFont (maquina (15.0f));
        g.drawFittedText (proc.estado() == VictimaProcessor::Estado::casoAbierto
                              ? T ("No hay evidencia de este tipo.")
                              : T ("La mesa está vacía.\nAbrí el caso y reproducí la toma entera para juntar la evidencia."),
                          getLocalBounds().reduced (30), juce::Justification::centred, 4);
    }
}

void SalaEvidencias::resized()
{
    vista.setBounds (getLocalBounds().reduced (6));
    const int alto = std::max (300, vista.getHeight() - vista.getScrollBarThickness() - 4);
    mesa.setSize (std::max (vista.getWidth(), bolsas.size() * (kAnchoBolsa + kSeparacion) + kSeparacion), alto);
    for (int k = 0; k < bolsas.size(); ++k)
        bolsas[k]->setBounds (kSeparacion + k * (kAnchoBolsa + kSeparacion), 6, kAnchoBolsa, alto - 12);
}

} // namespace culpable
