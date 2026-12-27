#include "VictimaEditor.h"

#include "../core/Ajustes.h"

namespace culpable
{

using namespace estilo;

namespace
{
constexpr int kMargen = 20;
constexpr int kCabecera = 64;
constexpr int kAltoCaso = 88;
constexpr int kAltoFicha = 56;
constexpr int kAltoSentencia = 64;
constexpr int kSeparacion = 14;

const char* const kComoSeUsa =
    "Cómo se usa:\n"
    "1. Abrí el caso y reproducí la toma entera.  2. Elegí eses en la línea y bajalas (o pedí la sentencia sugerida).  "
    "3. Ejecutá la sentencia y compará antes y después.";
} // namespace

// ============================================================================
VictimaEditor::VentanaPrevia::VentanaPrevia()
{
    abrir.onClick = [this]
    {
        if (noMostrar.getToggleState())
        {
            ajustes().setValue ("noMostrarVentanaPrevia", true);
            ajustes().saveIfNeeded();
        }
        if (alAbrir) alAbrir();
    };
    todavia.onClick = [this] { if (alCancelar) alCancelar(); };
    setTono (abrir, Tono::principal);
    setTono (todavia, Tono::suave);
    addAndMakeVisible (abrir);
    addAndMakeVisible (todavia);
    addAndMakeVisible (noMostrar);
}

juce::Rectangle<int> VictimaEditor::VentanaPrevia::tarjeta() const
{
    return getLocalBounds().withSizeKeepingCentre (520, 250);
}

void VictimaEditor::VentanaPrevia::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (temaOscuro() ? 0.55f : 0.35f));
    auto r = tarjeta().toFloat();
    dibujarTarjeta (g, r, kRadioPanel);
    auto t = r.reduced (28.0f, 26.0f);
    g.setColour (color::texto);
    g.setFont (fuente (20.0f, Peso::semi));
    g.drawText (T ("Antes de abrir el caso"), t.removeFromTop (30.0f), juce::Justification::centredLeft);
    t.removeFromTop (8.0f);
    g.setColour (color::suave);
    g.setFont (fuente (14.0f));
    g.drawFittedText (T ("Voy a estudiar esta toma ese por ese. Si después editás, movés o "
                         "reemplazás la voz, la evidencia deja de coincidir y vas a tener que reabrir el caso."),
                      t.removeFromTop (70.0f).toNearestInt(), juce::Justification::topLeft, 4, 1.0f);
}

void VictimaEditor::VentanaPrevia::resized()
{
    auto r = tarjeta().reduced (28, 26);
    auto abajo = r.removeFromBottom (40);
    abrir.setBounds (abajo.removeFromLeft (160));
    abajo.removeFromLeft (8);
    todavia.setBounds (abajo.removeFromLeft (120));
    noMostrar.setBounds (abajo.withTrimmedLeft (12));
}

// ============================================================================
VictimaEditor::VictimaEditor (VictimaProcessor& p)
    : AudioProcessorEditor (p), proc (p), linea (p), escena (p)
{
    setLookAndFeel (&laf);
    versionTemaVista = versionTema();

    // --- Cabecera ---------------------------------------------------------------
    plaquita.setTooltip (T ("Modo investigación (sin ARA): escucho la toma mientras la reproducís"));
    addAndMakeVisible (plaquita);

    ajustesBoton.leerSobrio = [this] { return proc.sobrio; };
    ajustesBoton.alCambiarSobrio = [this] (bool s) { cambiarSobrio (s); };
    ajustesBoton.alCambiarTema = [this] { temaCambiado(); };
    setTono (ajustesBoton, Tono::suave);
    addAndMakeVisible (ajustesBoton);

    artista.setFont (fuente (13.5f));
    artista.setIndents (12, 0);
    artista.setJustification (juce::Justification::centredLeft);
    artista.setTextToShowWhenEmpty (T ("Artista"), color::suave);
    artista.onTextChange = [this] { proc.artista = artista.getText(); };
    artista.setTooltip (T ("El perfil de la voz (dónde están sus eses) se guarda por artista"));
    addAndMakeVisible (artista);
    artista.setText (proc.artista, false);
    artista.applyColourToAllText (color::texto);

    for (int i = 0; i < 6; ++i)
        genero.addItem (T ("Código penal: ") + nombreGenero (i), i + 1);
    genero.setSelectedId (proc.genero + 1, juce::dontSendNotification);
    genero.onChange = [this] { proc.cambiarGenero (genero.getSelectedId() - 1); linea.repaint(); };
    addAndMakeVisible (genero);

    // --- 1. Caso ----------------------------------------------------------------
    setTono (botonAbrir, Tono::principal);
    botonAbrir.onClick = [this] { botonCaso(); };
    addAndMakeVisible (botonAbrir);
    setTono (botonCancelar, Tono::suave);
    botonCancelar.onClick = [this] { proc.cancelarInvestigacion(); };
    addChildComponent (botonCancelar);

    informe.setAlto (13.0f);
    informe.setSobrio (proc.sobrio);
    addAndMakeVisible (informe);

    cadena.setFont (fuente (12.5f));
    cadena.setMinimumHorizontalScale (1.0f);
    cadena.setBorderSize ({});
    addAndMakeVisible (cadena);

    reabrir.onClick = [this] { botonCaso(); };
    setTono (reabrir, Tono::principal);
    addChildComponent (reabrir);

    // --- 2. Línea de eses ---------------------------------------------------------
    linea.alCambiarSeleccion = [this] { refrescarFicha(); };
    linea.alCambiarValores = [this] { refrescarFicha(); };
    addAndMakeVisible (linea);

    ajuste.setSliderStyle (juce::Slider::LinearHorizontal);
    ajuste.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    ajuste.setRange (-24.0, 0.0, 0.5);
    ajuste.setDoubleClickReturnValue (true, 0.0);
    ajuste.setTooltip (T ("Cuánto se baja lo elegido (doble clic: no tocar)"));
    ajuste.onDragStart = [this] { ajustePrevio = (float) ajuste.getValue(); };
    ajuste.onValueChange = [this]
    {
        const auto sel = objetivo();
        const float v = (float) ajuste.getValue();
        if (sel.size() == 1)
            proc.setGanancia (sel.front(), v);
        else
            proc.moverGanancias (sel, v - ajustePrevio);
        ajustePrevio = v;
        linea.repaint();
        repaint (zonaFicha);
    };
    addAndMakeVisible (ajuste);

    sola.setTooltip (T ("Escuchar sólo esta ese (con el transporte parado)"));
    contexto.setTooltip (T ("Escucharla con la frase alrededor (con el transporte parado)"));
    todas.setTooltip (T ("Elegir todas las eses, para bajarlas juntas"));
    sola.onClick = [this] { if (auto s = objetivo(); s.size() == 1) proc.escuchar (s.front(), false); };
    contexto.onClick = [this] { if (auto s = objetivo(); s.size() == 1) proc.escuchar (s.front(), true); };
    todas.onClick = [this] { linea.seleccionarTodas(); };
    setTono (todas, Tono::suave);
    for (auto* b : { &sola, &contexto, &todas })
        addAndMakeVisible (*b);

    // --- 3. Cadena ----------------------------------------------------------------
    addAndMakeVisible (escena);

    // --- 4. Sentencia -------------------------------------------------------------
    for (auto* b : { &sugerida, &ejecutar, &apelarAntes, &apelarDespues, &deshacer })
        b->getProperties().set ("enTinta", true);
    sugerida.setTooltip (T ("Pone cada ese según el código penal del género, sin que la palabra se deje de entender"));
    ejecutar.setTooltip (T ("Aplica la sentencia: sólo actúa sobre las eses, con lo que marca cada una"));
    apelarAntes.setTooltip (T ("Apelar: escuchar cómo estaba, con el mismo volumen"));
    apelarDespues.setTooltip (T ("Escuchar con la sentencia aplicada"));
    deshacer.setTooltip (T ("Vuelve las eses a como estaban y deja de aplicar la sentencia"));
    sugerida.onClick = [this] { proc.sentenciaSugerida(); };
    ejecutar.onClick = [this] { proc.ejecutarSentencia(); };
    setTono (ejecutar, Tono::principal);
    apelarAntes.setClickingTogglesState (true);
    apelarDespues.setClickingTogglesState (true);
    apelarAntes.setRadioGroupId (88);
    apelarDespues.setRadioGroupId (88);
    apelarAntes.onClick = [this] { if (apelarAntes.getToggleState()) proc.apelar (true); };
    apelarDespues.onClick = [this] { if (apelarDespues.getToggleState()) proc.apelar (false); };
    deshacer.onClick = [this] { proc.deshacer(); };
    for (auto* b : { &sugerida, &ejecutar, &apelarAntes, &apelarDespues, &deshacer })
        addAndMakeVisible (*b);

    addChildComponent (activacion);
    activacion.setAlwaysOnTop (true);
    proc.addChangeListener (this);
    setResizable (true, true);
    setResizeLimits (980, 800, 2400, 1500);
    setSize (1100, 900);
    temaCambiado();
    sincronizar();
    startTimerHz (30);
}

VictimaEditor::~VictimaEditor()
{
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void VictimaEditor::cambiarSobrio (bool s)
{
    proc.sobrio = s;
    informe.setSobrio (s);
}

void VictimaEditor::temaCambiado()
{
    versionTemaVista = versionTema();
    laf.aplicarColores();
    sendLookAndFeelChange();
    artista.setTextToShowWhenEmpty (T ("Artista"), color::suave);
    artista.setColour (juce::TextEditor::backgroundColourId, color::superficie);
    artista.applyColourToAllText (color::texto);
    cadena.setColour (juce::Label::textColourId, color::suave);
    repaint();
}

void VictimaEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    sincronizar();
}

void VictimaEditor::sincronizar()
{
    using E = VictimaProcessor::Estado;
    const auto est = proc.estado();

    if (proc.versionCaso() != versionVista || est != estadoVisto)
    {
        versionVista = proc.versionCaso();
        linea.actualizar();
    }
    estadoVisto = est;

    // El código penal lo dicta el Detective del master cuando está en la sesión.
    if (genero.getSelectedId() != proc.genero + 1)
    {
        genero.setSelectedId (proc.genero + 1, juce::dontSendNotification);
        linea.repaint();
    }
    genero.setEnabled (! proc.codigoDelDetective());
    genero.setTooltip (proc.codigoDelDetective() ? T ("Lo dicta el Detective del master: cambialo ahí y cambia en todas las pistas")
                                                 : T ("Cuánta sibilancia y aspereza se tolera según el género"));

    switch (est)
    {
        case E::sinCaso:      botonAbrir.setButtonText ("Abrir el caso"); break;
        case E::investigando: botonAbrir.setButtonText (T ("Listo, cerrar")); break;
        case E::analizando:   botonAbrir.setButtonText (T ("Analizando...")); break;
        case E::casoAbierto:  botonAbrir.setButtonText ("Reabrir caso"); break;
    }
    setTono (botonAbrir, est == E::casoAbierto ? Tono::normal : Tono::principal);
    botonAbrir.setEnabled (est != E::analizando);
    if (botonCancelar.isVisible() != (est == E::investigando))
    {
        botonCancelar.setVisible (est == E::investigando);
        resized();
    }

    const auto nEv = (int) proc.evidencias().size();
    switch (est)
    {
        case E::sinCaso:      plaquita.setTexto (T ("Sin caso abierto"), color::suave); break;
        case E::investigando: plaquita.setTexto (T ("Escuchando la toma · ") + formatoTiempo (proc.segundosEscuchados()).dropLastCharacters (2),
                                                 proc.estaSonando() ? color::rojo : color::ambar); break;
        case E::analizando:   plaquita.setTexto (T ("Analizando la toma"), color::ambar); break;
        case E::casoAbierto:  plaquita.setTexto (T ("Caso abierto · ") + juce::String (nEv) + (nEv == 1 ? T (" evidencia") : T (" evidencias")),
                                                 proc.evidenciaAlterada() ? color::ambar : color::verde); break;
    }

    juce::String t = proc.informe().trim();
    if (est == E::investigando)
        t << (t.isEmpty() ? "" : "\n") << T ("Escuché ") << formatoTiempo (proc.segundosEscuchados()) << T (" de la toma")
          << (proc.estaSonando() ? T (" · grabando evidencia") : T (" · en pausa: dale play"));
    if (t.isEmpty())
        t = T (kComoSeUsa);
    informe.escribir (t);

    // La cadena de custodia en una línea: la conclusión; el detalle queda en el tooltip.
    const auto textoCadena = proc.informeCadena().trim();
    juce::StringArray lineas;
    lineas.addLines (textoCadena);
    lineas.trim();
    lineas.removeEmptyStrings();
    juce::String conclusion = lineas.isEmpty() ? juce::String() : lineas[lineas.size() - 1];
    if (conclusion.startsWithIgnoreCase (T ("CADENA DE CUSTODIA")))
        conclusion = conclusion.fromFirstOccurrenceOf (":", false, false).trim();
    cadena.setText (conclusion.isEmpty() ? juce::String() : T ("Cadena de custodia · ") + conclusion, juce::dontSendNotification);
    cadena.setTooltip (textoCadena);

    const bool hayCaso = est == E::casoAbierto && ! proc.evidencias().empty();
    for (auto* b : { &sugerida, &ejecutar, &apelarAntes, &apelarDespues, &deshacer, &todas })
        b->setEnabled (hayCaso);
    apelarAntes.setEnabled (hayCaso && proc.sentenciaEjecutada());
    apelarDespues.setEnabled (hayCaso && proc.sentenciaEjecutada());
    deshacer.setEnabled (hayCaso && (proc.sentenciaEjecutada() || proc.puedeDeshacer()));
    ejecutar.setButtonText (proc.sentenciaEjecutada() ? T ("Sentencia en ejecución") : T ("Ejecutar sentencia"));
    apelarAntes.setToggleState (proc.sentenciaEjecutada() && proc.escuchandoAntes(), juce::dontSendNotification);
    apelarDespues.setToggleState (proc.sentenciaEjecutada() && ! proc.escuchandoAntes(), juce::dontSendNotification);
    apelarAntes.setButtonText (proc.escuchandoAntes() ? T ("Antes (") + textoDb (proc.compensacionAntesDb()) + ")" : T ("Antes"));

    if (reabrir.isVisible() != proc.evidenciaAlterada())
    {
        reabrir.setVisible (proc.evidenciaAlterada());
        resized();
    }
    refrescarFicha();
    escena.sincronizar();
    linea.repaint();
    repaint();
}

std::vector<int> VictimaEditor::objetivo() const
{
    auto sel = linea.seleccionadas();
    if (sel.empty() && linea.eseActual() >= 0 && ! proc.estaSonando())
        sel.push_back (linea.eseActual());
    return sel;
}

void VictimaEditor::refrescarFicha()
{
    const auto sel = objetivo();
    const auto& caso = proc.evidencias();
    const bool hay = ! sel.empty() && proc.estado() == VictimaProcessor::Estado::casoAbierto;
    ajuste.setEnabled (hay);
    if (hay && ! ajuste.isMouseButtonDown())
    {
        const float v = caso[(size_t) sel.front()].gananciaDb;
        ajuste.setValue (v, juce::dontSendNotification);
        ajustePrevio = v;
    }
    else if (! hay)
    {
        ajuste.setValue (0.0, juce::dontSendNotification);
    }
    const bool una = hay && sel.size() == 1 && ! proc.estaSonando();
    sola.setEnabled (una);
    contexto.setEnabled (una);
    repaint (zonaFicha);
}

void VictimaEditor::botonCaso()
{
    using E = VictimaProcessor::Estado;
    if (proc.estado() == E::investigando)
    {
        proc.cerrarInvestigacion();
        return;
    }
    if (ajustes().getBoolValue ("noMostrarVentanaPrevia", false))
    {
        abrirDeVerdad();
        return;
    }
    ventanaPrevia = std::make_unique<VentanaPrevia>();
    ventanaPrevia->alAbrir = [this] { ventanaPrevia.reset(); abrirDeVerdad(); };
    ventanaPrevia->alCancelar = [this] { ventanaPrevia.reset(); };
    addAndMakeVisible (*ventanaPrevia);
    ventanaPrevia->setBounds (getLocalBounds());
}

void VictimaEditor::abrirDeVerdad()
{
    // Sin letra: las eses se detectan sólo desde el audio, todas juntas en la línea.
    proc.letra.clear();
    proc.artista = artista.getText();
    proc.abrirCaso();
}

void VictimaEditor::timerCallback()
{
    if (++ticks % 30 == 0)
        aplicarTema();
    if (versionTema() != versionTemaVista)
        temaCambiado();

    linea.tick();
    escena.tick();
    if (proc.estaSonando() && linea.seleccionadas().empty())
        refrescarFicha();
    if (proc.estado() == VictimaProcessor::Estado::investigando)
    {
        if (! proc.sobrio)
            barrido = std::fmod (barrido + 0.008f, 1.0f);
        if (ticks % 15 == 0)
            sincronizar();
        repaint (zonaPanel);
    }
}

// ----------------------------------------------------------------------------
void VictimaEditor::paint (juce::Graphics& g)
{
    dibujarFondo (g, getLocalBounds().toFloat());
    dibujarMarca (g, juce::Rectangle<float> ((float) kMargen, 18.0f, 220.0f, 28.0f), T ("Víctima"));

    // 1. Caso
    dibujarTarjeta (g, zonaCaso.toFloat());
    dibujarTituloTarjeta (g, zonaTituloCaso.toFloat(), "Caso");

    if (proc.evidenciaAlterada())
    {
        auto banda = zonaAlerta.toFloat();
        g.setColour (color::ambar.withAlpha (temaOscuro() ? 0.2f : 0.14f));
        g.fillRoundedRectangle (banda, kRadioCampo);
        dibujarLed (g, { banda.getX() + 20.0f, banda.getCentreY() }, color::ambar, 9.0f);
        g.setColour (color::texto);
        g.setFont (fuente (13.5f, Peso::semi));
        g.drawText (T ("Evidencia alterada."), banda.withTrimmedLeft (36.0f), juce::Justification::centredLeft);
        g.setFont (fuente (13.5f));
        g.drawText (T ("La voz cambió desde el análisis: reabrí el caso para que las eses vuelvan a coincidir."),
                    banda.withTrimmedLeft (36.0f + juce::TextLayout::getStringWidth (fuente (13.5f, Peso::semi), T ("Evidencia alterada.")) + 6.0f)
                        .withTrimmedRight ((float) reabrir.getWidth() + 16.0f),
                    juce::Justification::centredLeft, true);
    }

    // 2. Línea de eses, sobre el panel con luz difusa, y la ficha de lo elegido
    dibujarAurora (g, zonaPanel.toFloat());
    dibujarFicha (g);

    // 4. Sentencia
    dibujarTarjetaTinta (g, zonaSentencia.toFloat());
    g.setColour (color::sobreTintaSuave);
    g.setFont (fuente (12.5f));
    g.drawText (T ("Apelar"), juce::Rectangle<int> (apelarAntes.getX() - 64, zonaSentencia.getY(), 56, zonaSentencia.getHeight()),
                juce::Justification::centredRight);
}

void VictimaEditor::dibujarFicha (juce::Graphics& g)
{
    dibujarVidrio (g, zonaFicha.toFloat(), kRadioCampo + 2.0f);

    const auto& caso = proc.evidencias();
    const auto elegidas = linea.seleccionadas();
    const auto sel = objetivo();
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    auto t = zonaTextoFicha.toFloat();
    juce::String arriba, abajo;
    juce::Colour punto = color::suave;
    if (proc.estado() != VictimaProcessor::Estado::casoAbierto || caso.empty())
    {
        arriba = T ("Nada elegido");
        abajo = T ("Cuando haya caso, elegí eses en la línea para bajarlas.");
    }
    else if (sel.size() == 1)
    {
        const auto& e = caso[(size_t) sel.front()];
        punto = LineaDeEses::colorDe (e.tipo);
        arriba << (e.tipo == TipoEvidencia::aspereza ? T ("Aspereza #") : T ("Ese #")) << juce::String (e.numero).paddedLeft ('0', 3)
               << T (" · ") << formatoTiempoMs ((double) e.inicio / sr);
        if (elegidas.empty())
            arriba << (proc.estaSonando() ? T (" · sonando") : T (" · donde está el cabezal"));
        abajo << nombreTipo (e.tipo) << (e.letraConsonante.isNotEmpty() ? " (" + e.letraConsonante + ")" : juce::String())
              << T (" · ") << textoHz (e.frecuenciaHz)
              << (e.peligroDb > 0 ? T (" · se pasa ") + textoDb (e.peligroDb) : T (" · dentro de lo tolerado"))
              << (std::abs (e.sugeridaDb) > 0.05f ? T (" · sugerida ") + textoDb (e.sugeridaDb) : juce::String());
    }
    else if (! sel.empty())
    {
        punto = color::texto;
        arriba << (int) sel.size() << T (" eses elegidas");
        abajo = T ("Arrastrá cualquiera en la línea, o mové el control, y bajan todas juntas.");
    }
    else
    {
        arriba = T ("Nada elegido");
        abajo = T ("Clic en una ese, o arrastrá en la línea para elegir varias.");
    }
    dibujarLed (g, { t.getX() + 5.0f, t.getY() + 13.0f }, punto, 8.0f);
    t.removeFromLeft (18.0f);
    g.setColour (color::texto);
    g.setFont (fuente (13.5f, Peso::semi));
    g.drawText (arriba, t.removeFromTop (24.0f), juce::Justification::bottomLeft, true);
    g.setColour (color::suave);
    g.setFont (fuente (12.0f));
    g.drawText (abajo, t.removeFromTop (20.0f), juce::Justification::topLeft, true);

    // Valor del control
    const auto valor = ajuste.getBounds().translated (ajuste.getWidth() + 8, 0).withWidth (64);
    g.setColour (ajuste.isEnabled() && ajuste.getValue() < -0.05 ? color::rojo : color::suave);
    g.setFont (fuente (13.5f, Peso::semi));
    g.drawText (ajuste.isEnabled() ? textoDb ((float) ajuste.getValue()) : T ("—"), valor, juce::Justification::centredLeft);
}

void VictimaEditor::paintOverChildren (juce::Graphics& g)
{
    if (activacion.isVisible())
        return;
    using E = VictimaProcessor::Estado;
    const auto s = zonaPanel.toFloat();

    if (proc.estado() == E::investigando || proc.estado() == E::analizando)
    {
        // Un barrido de luz sobre la línea mientras escucho
        if (! proc.sobrio && proc.estado() == E::investigando)
        {
            g.saveState();
            juce::Path p;
            p.addRoundedRectangle (s, kRadioPanel);
            g.reduceClipRegion (p);
            const float x = s.getX() + s.getWidth() * barrido;
            g.setGradientFill (juce::ColourGradient (color::brilloA.withAlpha (0.0f), x - 140.0f, 0.0f, color::brilloA.withAlpha (0.45f), x, 0.0f, false));
            g.fillRect (juce::Rectangle<float> (x - 140.0f, s.getY(), 140.0f, s.getHeight()));
            g.restoreState();
        }
        const auto t = proc.estado() == E::analizando ? T ("Analizando la toma...")
                     : proc.estaSonando()            ? T ("Escuchando la toma · ") + formatoTiempo (proc.segundosEscuchados()).dropLastCharacters (2)
                                                     : T ("Dale play: reproducí la toma entera");
        const float w = juce::TextLayout::getStringWidth (fuente (14.0f, Peso::medio), t) + 56.0f;
        auto pil = juce::Rectangle<float> (w, 40.0f).withCentre (zonaLinea.toFloat().getCentre());
        dibujarVidrio (g, pil, 20.0f);
        const bool latido = proc.estaSonando() && (proc.sobrio || std::fmod (juce::Time::getMillisecondCounterHiRes() / 1000.0, 1.2) < 0.8);
        dibujarLed (g, { pil.getX() + 22.0f, pil.getCentreY() }, proc.estaSonando() ? color::rojo.withAlpha (latido ? 1.0f : 0.35f) : color::ambar, 9.0f);
        g.setColour (color::texto);
        g.setFont (fuente (14.0f, Peso::medio));
        g.drawText (t, pil.withTrimmedLeft (38.0f), juce::Justification::centredLeft);
    }

    // Estado de la sentencia, entre los botones
    if (proc.estado() == E::casoAbierto && proc.sentenciaEjecutada())
    {
        const auto t = proc.escuchandoAntes() ? T ("Escuchando antes") : T ("Sentencia aplicada");
        const float x = (float) ejecutar.getRight() + 14.0f;
        if (x + anchoEtiqueta (t) < (float) apelarAntes.getX() - 72.0f)
            dibujarEtiqueta (g, { x, (float) ejecutar.getBounds().getCentreY() }, t, proc.escuchandoAntes() ? color::ambar : color::verde, true);
    }
}

void VictimaEditor::resized()
{
    activacion.setBounds (getLocalBounds());
    auto r = getLocalBounds();

    // Cabecera: marca, estado | artista, código penal, ajustes
    {
        auto cab = r.removeFromTop (kCabecera).reduced (kMargen, 0).withSizeKeepingCentre (getWidth() - 2 * kMargen, 34);
        ajustesBoton.setBounds (cab.removeFromRight (92));
        cab.removeFromRight (8);
        genero.setBounds (cab.removeFromRight (220));
        cab.removeFromRight (8);
        artista.setBounds (cab.removeFromRight (170));
        cab.removeFromRight (12);
        cab.removeFromLeft (210);
        plaquita.setVisible (cab.getWidth() >= 180);
        const int anchoPlaquita = std::min (280, cab.getWidth());
        plaquita.setBounds (cab.removeFromLeft (anchoPlaquita).withSizeKeepingCentre (anchoPlaquita, 30));
    }

    r = r.reduced (kMargen, 0).withTrimmedBottom (kMargen);

    // 1. Caso
    zonaCaso = r.removeFromTop (kAltoCaso);
    {
        auto c = zonaCaso.reduced (20, 16);
        auto izq = c.removeFromLeft (220);
        zonaTituloCaso = izq.removeFromTop (20);
        izq.removeFromTop (6);
        auto fila = izq.removeFromTop (34);
        if (botonCancelar.isVisible())
        {
            botonCancelar.setBounds (fila.removeFromRight (88));
            fila.removeFromRight (6);
        }
        botonAbrir.setBounds (fila);
        c.removeFromLeft (24);
        cadena.setBounds (c.removeFromBottom (18));
        c.removeFromBottom (2);
        informe.setBounds (c);
    }
    r.removeFromTop (kSeparacion);

    if (proc.evidenciaAlterada())
    {
        zonaAlerta = r.removeFromTop (46);
        reabrir.setBounds (zonaAlerta.reduced (7).removeFromRight (140));
        r.removeFromTop (kSeparacion);
    }
    else
        zonaAlerta = {};

    // 4. Sentencia (abajo de todo)
    zonaSentencia = r.removeFromBottom (kAltoSentencia);
    r.removeFromBottom (kSeparacion);
    {
        auto s = zonaSentencia.reduced (14, 13);
        const float k = juce::jmin (1.0f, (float) s.getWidth() / 860.0f);
        auto ancho = [k] (int w) { return juce::roundToInt ((float) w * k); };
        sugerida.setBounds (s.removeFromLeft (ancho (170)));
        s.removeFromLeft (8);
        ejecutar.setBounds (s.removeFromLeft (ancho (190)));
        deshacer.setBounds (s.removeFromRight (ancho (110)));
        s.removeFromRight (8);
        apelarDespues.setBounds (s.removeFromRight (ancho (104)));
        s.removeFromRight (6);
        apelarAntes.setBounds (s.removeFromRight (ancho (130)));
    }

    // 3. Cadena
    escena.setBounds (r.removeFromBottom (EscenaEq::kAlto));
    r.removeFromBottom (kSeparacion);

    // 2. Línea de eses con la ficha adentro del panel
    zonaPanel = r;
    {
        auto p = zonaPanel.reduced (12);
        zonaFicha = p.removeFromBottom (kAltoFicha);
        p.removeFromBottom (4);
        zonaLinea = p;
        linea.setBounds (zonaLinea);

        auto f = zonaFicha.reduced (16, 0);
        todas.setBounds (f.removeFromRight (116).withSizeKeepingCentre (116, 32));
        f.removeFromRight (8);
        contexto.setBounds (f.removeFromRight (96).withSizeKeepingCentre (96, 32));
        f.removeFromRight (6);
        sola.setBounds (f.removeFromRight (70).withSizeKeepingCentre (70, 32));
        f.removeFromRight (16);
        f.removeFromRight (64); // valor en dB
        const int w = std::min (220, f.getWidth() / 3);
        ajuste.setBounds (f.removeFromRight (w).withSizeKeepingCentre (w, 24));
        f.removeFromRight (16);
        zonaTextoFicha = f.withSizeKeepingCentre (f.getWidth(), 44);
    }

    if (ventanaPrevia != nullptr)
        ventanaPrevia->setBounds (getLocalBounds());
}

} // namespace culpable
