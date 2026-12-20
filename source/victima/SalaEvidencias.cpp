#include "SalaEvidencias.h"

namespace culpable
{

using namespace estilo;

namespace
{
constexpr int kAnchoBolsa = 118;
constexpr int kSeparacion = 8;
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
                                                           : T ("Baja esta ese sola, en toda la banda: si no la tocás, el audio queda igual"));
        fader.onValueChange = [this] { sala.moverFader (indice, (float) fader.getValue()); };
        addAndMakeVisible (fader);

        setTono (sola, Tono::normal);
        setTono (contexto, Tono::suave);
        sola.setButtonText ("Sola");
        contexto.setButtonText ("Contexto");
        sola.setTooltip (T ("Escuchar sólo esta ese (con el transporte parado)"));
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
        auto r = getLocalBounds().toFloat().reduced (2.0f, 4.0f);
        const bool sel = sala.seleccion.count (indice) > 0;

        // Tarjeta
        dibujarTarjeta (g, r, 14.0f);
        if (sel)
        {
            g.setColour (color::azul.withAlpha (temaOscuro() ? 0.14f : 0.06f));
            g.fillRoundedRectangle (r, 14.0f);
            g.setColour (color::azul);
            g.drawRoundedRectangle (r.reduced (1.0f), 13.0f, 2.0f);
        }

        auto t = r.reduced (10.0f, 12.0f);
        g.setColour (color::suave);
        g.setFont (fuente (11.5f, Peso::medio));
        g.drawText ("#" + juce::String (e.numero).paddedLeft ('0', 3), t.removeFromTop (15.0f), juce::Justification::centredLeft);
        g.drawText (formatoTiempo ((double) e.inicio / sala.proc.getSampleRate()), t.withHeight (15.0f).translated (0.0f, -15.0f), juce::Justification::centredRight);

        t.removeFromTop (4.0f);
        const bool conPalabra = e.palabra.isNotEmpty();
        const juce::String palabra = conPalabra ? e.palabra : e.tipo == TipoEvidencia::aspereza ? T ("vocal larga") : T ("sin letra");
        g.setColour (conPalabra ? color::texto : color::suave);
        g.setFont (fuente (conPalabra ? 17.0f : 13.5f, conPalabra ? Peso::semi : Peso::regular));
        g.drawFittedText (palabra, t.removeFromTop (24.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.6f);

        // Tipo
        t.removeFromTop (6.0f);
        const auto colorTipo = e.tipo == TipoEvidencia::suave ? color::azul : e.tipo == TipoEvidencia::dura ? color::violeta : color::naranja;
        const auto tipo = (e.tipo == TipoEvidencia::suave ? T ("Suave") : e.tipo == TipoEvidencia::dura ? T ("Dura") : T ("Aspereza"))
                        + (e.letraConsonante.isNotEmpty() ? T (" · ") + e.letraConsonante : juce::String());
        dibujarEtiqueta (g, { t.getX(), t.getY() + 10.0f }, tipo, colorTipo, false, 20.0f);
        t.removeFromTop (28.0f);

        // Peligrosidad
        const float peligro = juce::jlimit (0.0f, 1.0f, (e.peligroDb + 6.0f) / 18.0f);
        auto barra = t.removeFromTop (6.0f);
        g.setColour (color::superficie2);
        g.fillRoundedRectangle (barra, 3.0f);
        g.setColour (peligro > 0.66f ? color::rojo : peligro > 0.33f ? color::naranja : color::verde);
        g.fillRoundedRectangle (barra.withWidth (std::max (6.0f, barra.getWidth() * peligro)), 3.0f);
        t.removeFromTop (3.0f);
        g.setColour (color::suave);
        g.setFont (fuente (10.5f));
        g.drawText (T ("peligro"), t.removeFromTop (13.0f), juce::Justification::centredLeft);

        // Valor del fader
        g.setColour (e.gananciaDb < -0.05f ? color::rojo : color::suave);
        g.setFont (fuente (14.0f, Peso::semi));
        g.drawText (textoDb (e.gananciaDb), zonaValor.toFloat(), juce::Justification::centred);
        if (std::abs (e.sugeridaDb) > 0.05f)
        {
            g.setColour (color::suave);
            g.setFont (fuente (11.0f));
            g.drawText (T ("sugerida ") + textoDb (e.sugeridaDb), zonaValor.toFloat().translated (0.0f, -15.0f), juce::Justification::centred);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 14);
        r.removeFromTop (118);
        auto abajo = r.removeFromBottom (60);
        contexto.setBounds (abajo.removeFromBottom (26));
        abajo.removeFromBottom (6);
        sola.setBounds (abajo.removeFromBottom (26));
        zonaValor = r.removeFromBottom (20);
        r.removeFromBottom (18);
        fader.setBounds (r.withSizeKeepingCentre (40, r.getHeight()));
    }

    void mouseDown (const juce::MouseEvent& ev) override
    {
        sala.clicEnBolsa (indice, ev.mods);
    }

    SalaEvidencias& sala;
    const int indice;
    juce::Slider fader;
    juce::TextButton sola, contexto;
    juce::Rectangle<int> zonaValor;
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
                       || (filtro == Filtro::asperezas && t == TipoEvidencia::aspereza);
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
    // La mesa: un panel con luz difusa, como los de la web
    auto r = getLocalBounds().toFloat();
    dibujarAurora (g, r);

    if (bolsas.isEmpty())
    {
        g.setColour (color::suave);
        g.setFont (fuente (14.5f));
        g.drawFittedText (proc.estado() == VictimaProcessor::Estado::casoAbierto
                              ? T ("No hay evidencia de este tipo.")
                              : T ("La mesa está vacía.\nSeguí los pasos de la izquierda: abrí el caso y reproducí la toma entera."),
                          getLocalBounds().reduced (40), juce::Justification::centred, 4);
    }
}

void SalaEvidencias::resized()
{
    vista.setBounds (getLocalBounds().reduced (12, 10));
    const int alto = std::max (330, vista.getHeight() - vista.getScrollBarThickness() - 6);
    mesa.setSize (std::max (vista.getWidth(), bolsas.size() * (kAnchoBolsa + kSeparacion) + kSeparacion), alto);
    for (int k = 0; k < bolsas.size(); ++k)
        bolsas[k]->setBounds (kSeparacion + k * (kAnchoBolsa + kSeparacion), 4, kAnchoBolsa, alto - 8);
}

} // namespace culpable
