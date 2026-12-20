#include "VictimaEditor.h"

#include "../core/Ajustes.h"

namespace culpable
{

using namespace estilo;

namespace
{
constexpr int kMargen = 20;
constexpr int kCabecera = 66;
constexpr int kAnchoIzq = 330;
constexpr int kPad = 20;

/** Número de paso en un círculo, con su título (como los pasos de la web). */
void dibujarPaso (juce::Graphics& g, juce::Rectangle<float> r, int n, const juce::String& t, const juce::String& nota, bool hecho)
{
    auto c = r.removeFromLeft (22.0f).withSizeKeepingCentre (22.0f, 22.0f);
    g.setColour (hecho ? color::verde : color::cta);
    g.fillEllipse (c);
    g.setColour (hecho ? juce::Colours::white : color::sobreCta);
    g.setFont (fuente (12.0f, Peso::semi));
    g.drawText (hecho ? T ("✓") : juce::String (n), c, juce::Justification::centred);
    r.removeFromLeft (10.0f);
    const auto f = fuente (14.0f, Peso::semi);
    g.setColour (color::texto);
    g.setFont (f);
    g.drawText (t, r, juce::Justification::centredLeft, true);
    if (nota.isNotEmpty())
    {
        g.setColour (color::suave);
        g.setFont (fuente (12.0f));
        g.drawText (nota, r.withTrimmedLeft (juce::TextLayout::getStringWidth (f, t) + 8.0f), juce::Justification::centredLeft, true);
    }
}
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
    g.drawFittedText (T ("Voy a estudiar esta toma palabra por palabra. Si después editás, movés o "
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
    : AudioProcessorEditor (p), proc (p), sala (p)
{
    setLookAndFeel (&laf);
    versionTemaVista = versionTema();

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
    artista.setText (proc.artista, false);
    artista.onTextChange = [this] { proc.artista = artista.getText(); };
    artista.setTooltip (T ("El perfil de la voz (dónde están sus eses) se guarda por artista"));
    addAndMakeVisible (artista);

    for (int i = 0; i < 6; ++i)
        genero.addItem (nombreGenero (i), i + 1);
    genero.setSelectedId (proc.genero + 1, juce::dontSendNotification);
    genero.onChange = [this] { proc.cambiarGenero (genero.getSelectedId() - 1); sala.actualizar(); };
    genero.setTooltip (T ("Código penal: cuánta sibilancia y aspereza se tolera según el género"));
    addAndMakeVisible (genero);

    letra.setMultiLine (true, true);
    letra.setReturnKeyStartsNewLine (true);
    letra.setScrollbarsShown (true);
    letra.setFont (fuente (13.5f));
    letra.setIndents (12, 10);
    letra.setTextToShowWhenEmpty (T ("Pegá acá la letra del tema (español o inglés). Con la letra, cada ese sabe de qué palabra es."), color::suave);
    letra.setText (proc.letra, false);
    letra.onTextChange = [this] { proc.letra = letra.getText(); };
    addAndMakeVisible (letra);

    setTono (botonAbrir, Tono::principal);
    botonAbrir.onClick = [this] { botonCaso(); };
    addAndMakeVisible (botonAbrir);
    setTono (botonCancelar, Tono::suave);
    botonCancelar.onClick = [this] { proc.cancelarInvestigacion(); };
    addChildComponent (botonCancelar);

    informe.setAlto (13.0f);
    cadena.setAlto (12.5f);
    informe.setSobrio (proc.sobrio);
    cadena.setSobrio (proc.sobrio);
    addAndMakeVisible (informe);
    addAndMakeVisible (cadena);

    // Sala de evidencias
    filtros.setOpciones ({ "Todas", "Suaves", "Duras", "Asperezas" });
    filtros.setNotas ({ T ("Todas las evidencias"), T ("s, z, ce, ci"), T ("t, ch, k"), T ("Vocales largas que raspan entre 2 y 5 kHz") });
    filtros.alElegir = [this] (int i)
    {
        using F = SalaEvidencias::Filtro;
        sala.setFiltro (i == 1 ? F::suaves : i == 2 ? F::duras : i == 3 ? F::asperezas : F::todas);
    };
    addAndMakeVisible (filtros);

    orden.addItem (T ("Más peligrosas primero"), 1);
    orden.addItem (T ("En orden de aparición"), 2);
    orden.setSelectedId (1, juce::dontSendNotification);
    orden.onChange = [this] { sala.setOrden (orden.getSelectedId() == 1 ? SalaEvidencias::Orden::peligro : SalaEvidencias::Orden::tiempo); };
    addAndMakeVisible (orden);

    bajar.onClick = [this] { proc.moverGanancias (sala.seleccionadas(), -1.0f); };
    subir.onClick = [this] { proc.moverGanancias (sala.seleccionadas(), 1.0f); };
    todas.onClick = [this] { sala.seleccionarTodas(); };
    setTono (todas, Tono::suave);
    bajar.setTooltip (T ("Bajar 1 dB todas las seleccionadas (clic, Shift+clic o Cmd/Ctrl+clic en las bolsas)"));
    subir.setTooltip (T ("Subir 1 dB todas las seleccionadas"));
    for (auto* b : { &bajar, &subir, &todas })
        addAndMakeVisible (*b);
    etiquetaSeleccion.setFont (fuente (12.5f));
    etiquetaSeleccion.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (etiquetaSeleccion);
    sala.alCambiarSeleccion = [this]
    {
        const auto n = sala.seleccionadas().size();
        etiquetaSeleccion.setText (n == 0 ? T ("Clic para elegir varias") : juce::String ((int) n) + (n == 1 ? T (" elegida") : T (" elegidas")),
                                   juce::dontSendNotification);
        etiquetaSeleccion.setColour (juce::Label::textColourId, n == 0 ? color::suave : color::texto);
        bajar.setEnabled (n > 0);
        subir.setEnabled (n > 0);
    };
    sala.alCambiarSeleccion();
    addAndMakeVisible (sala);

    // Sentencia
    for (auto* b : { &sugerida, &ejecutar, &apelarAntes, &apelarDespues, &deshacer })
        b->getProperties().set ("enTinta", true);
    sugerida.setTooltip (T ("Pone cada fader según el código penal del género, sin pasar la constitución (que la palabra se siga entendiendo)"));
    ejecutar.setTooltip (T ("Aplica la sentencia: sólo actúa en las palabras marcadas, con la cantidad de cada fader"));
    apelarAntes.setTooltip (T ("Apelar: escuchar cómo estaba, con el mismo volumen"));
    apelarDespues.setTooltip (T ("Escuchar con la sentencia aplicada"));
    deshacer.setTooltip (T ("Vuelve los faders a como estaban y deja de aplicar la sentencia"));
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

    reabrir.onClick = [this] { botonCaso(); };
    setTono (reabrir, Tono::principal);
    addChildComponent (reabrir);

    proc.addChangeListener (this);
    setResizable (true, true);
    setResizeLimits (980, 640, 2000, 1200);
    setSize (1160, 720);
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
    cadena.setSobrio (s);
}

void VictimaEditor::temaCambiado()
{
    versionTemaVista = versionTema();
    laf.aplicarColores();
    sendLookAndFeelChange();
    artista.setTextToShowWhenEmpty (T ("Artista"), color::suave);
    letra.setTextToShowWhenEmpty (T ("Pegá acá la letra del tema (español o inglés). Con la letra, cada ese sabe de qué palabra es."), color::suave);
    artista.applyColourToAllText (color::texto);
    letra.applyColourToAllText (color::texto);
    if (sala.alCambiarSeleccion) sala.alCambiarSeleccion();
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
        sala.actualizar();
    }
    else
    {
        sala.refrescarValores();
    }
    estadoVisto = est;

    switch (est)
    {
        case E::sinCaso:      botonAbrir.setButtonText ("Abrir el caso"); break;
        case E::investigando: botonAbrir.setButtonText (T ("Listo, cerrar la investigación")); break;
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
        t << T ("\n\nEscuché ") << formatoTiempo (proc.segundosEscuchados()) << T (" de la toma")
          << (proc.estaSonando() ? T (" · grabando evidencia") : T (" · en pausa: dale play"));
    if (t.isEmpty())
        t = T ("Cuando abras el caso, reproducí la toma entera. Al parar, cada ese aparece a la derecha con su fader.");
    informe.escribir (t);
    cadena.escribir (proc.informeCadena().trim());

    const bool hayCaso = est == E::casoAbierto && ! proc.evidencias().empty();
    for (auto* b : { &sugerida, &ejecutar, &apelarAntes, &apelarDespues, &deshacer })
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
    repaint();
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
    proc.letra = letra.getText();
    proc.artista = artista.getText();
    proc.abrirCaso();
}

void VictimaEditor::timerCallback()
{
    if (++ticks % 30 == 0)
        aplicarTema();
    if (versionTema() != versionTemaVista)
        temaCambiado();

    if (proc.estado() == VictimaProcessor::Estado::investigando)
    {
        if (! proc.sobrio)
            barrido = std::fmod (barrido + 0.008f, 1.0f);
        if (ticks % 15 == 0)
            sincronizar();
        repaint (sala.getBounds());
    }
}

void VictimaEditor::paint (juce::Graphics& g)
{
    using E = VictimaProcessor::Estado;
    dibujarFondo (g, getLocalBounds().toFloat());
    dibujarMarca (g, juce::Rectangle<float> ((float) kMargen, 19.0f, 220.0f, 28.0f), T ("Víctima"));

    // Columna izquierda: el caso, paso por paso
    dibujarTarjeta (g, zonaCaso.toFloat());
    const auto est = proc.estado();
    dibujarPaso (g, zonaPaso1.toFloat(), 1, "Letra", T ("opcional"), letra.getText().trim().isNotEmpty());
    dibujarPaso (g, zonaPaso2.toFloat(), 2, T ("Artista y código penal"), {}, proc.artista.trim().isNotEmpty());
    dibujarPaso (g, zonaPaso3.toFloat(), 3, est == E::investigando ? T ("Reproducí la toma entera") : T ("Abrí el caso"),
                 est == E::investigando ? T ("y pará al final") : juce::String(), est == E::casoAbierto);
    g.setColour (color::linea);
    g.fillRect (juce::Rectangle<float> ((float) zonaExpediente.getX(), (float) zonaExpediente.getY() - 12.0f, (float) zonaExpediente.getWidth(), 1.0f));
    dibujarTituloTarjeta (g, zonaExpediente.toFloat().removeFromTop (20.0f), "Expediente");

    // Título de la sala
    const auto n = (int) proc.evidencias().size();
    dibujarTituloTarjeta (g, zonaTitulo.toFloat(), T ("Sala de evidencias"),
                          n == 0 ? T ("cada ese, con su fader") : juce::String (n) + (n == 1 ? T (" evidencia") : T (" evidencias")));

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

    // Barra de sentencia
    dibujarTarjetaTinta (g, zonaSentencia.toFloat());
}

void VictimaEditor::paintOverChildren (juce::Graphics& g)
{
    using E = VictimaProcessor::Estado;
    const auto s = sala.getBounds().toFloat();

    if (proc.estado() == E::investigando || proc.estado() == E::analizando)
    {
        // Un barrido de luz sobre la sala mientras escucho
        if (! proc.sobrio && proc.estado() == E::investigando)
        {
            g.saveState();
            juce::Path p;
            p.addRoundedRectangle (s, kRadioPanel);
            g.reduceClipRegion (p);
            const float x = s.getX() + s.getWidth() * barrido;
            g.setGradientFill (juce::ColourGradient (color::brilloA.withAlpha (0.0f), x - 140.0f, 0.0f, color::brilloA.withAlpha (0.55f), x, 0.0f, false));
            g.fillRect (juce::Rectangle<float> (x - 140.0f, s.getY(), 140.0f, s.getHeight()));
            g.restoreState();
        }
        const auto t = proc.estado() == E::analizando ? T ("Analizando la toma...")
                     : proc.estaSonando()            ? T ("Escuchando la toma · ") + formatoTiempo (proc.segundosEscuchados()).dropLastCharacters (2)
                                                     : T ("Dale play: reproducí la toma entera");
        const float w = juce::TextLayout::getStringWidth (fuente (14.0f, Peso::medio), t) + 56.0f;
        auto pil = juce::Rectangle<float> (w, 40.0f).withCentre (s.getCentre());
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
        const float x = (float) ejecutar.getRight() + 12.0f;
        if (x + anchoEtiqueta (t) < (float) apelarAntes.getX() - 8.0f)
            dibujarEtiqueta (g, { x, (float) ejecutar.getBounds().getCentreY() }, t, proc.escuchandoAntes() ? color::ambar : color::verde, true);
    }
}

void VictimaEditor::resized()
{
    auto r = getLocalBounds();
    auto cab = r.removeFromTop (kCabecera).reduced (kMargen, 0).withSizeKeepingCentre (getWidth() - 2 * kMargen, 34);
    ajustesBoton.setBounds (cab.removeFromRight (92));
    cab.removeFromLeft (230);
    plaquita.setBounds (cab.removeFromLeft (260).withSizeKeepingCentre (260, 30));

    r = r.reduced (kMargen, 0).withTrimmedBottom (kMargen);

    // Izquierda: el caso
    zonaCaso = r.removeFromLeft (kAnchoIzq);
    r.removeFromLeft (16);
    {
        auto c = zonaCaso.reduced (kPad, 18);
        zonaPaso1 = c.removeFromTop (22);
        c.removeFromTop (8);
        letra.setBounds (c.removeFromTop (juce::jlimit (90, 160, c.getHeight() / 4)));
        c.removeFromTop (16);
        zonaPaso2 = c.removeFromTop (22);
        c.removeFromTop (8);
        auto fila = c.removeFromTop (38);
        artista.setBounds (fila.removeFromLeft (fila.getWidth() / 2 - 4));
        fila.removeFromLeft (8);
        genero.setBounds (fila);
        c.removeFromTop (16);
        zonaPaso3 = c.removeFromTop (22);
        c.removeFromTop (8);
        auto botones = c.removeFromTop (40);
        if (botonCancelar.isVisible())
        {
            botonCancelar.setBounds (botones.removeFromRight (96));
            botones.removeFromRight (6);
        }
        botonAbrir.setBounds (botones);
        c.removeFromTop (26);
        zonaExpediente = c;
        auto e = c.withTrimmedTop (28);
        informe.setBounds (e.removeFromTop (e.getHeight() * 55 / 100));
        e.removeFromTop (8);
        cadena.setBounds (e);
    }

    // Derecha: la sala
    zonaTitulo = r.removeFromTop (38);
    {
        auto t = zonaTitulo;
        todas.setBounds (t.removeFromRight (150).withSizeKeepingCentre (150, 34));
        t.removeFromRight (6);
        subir.setBounds (t.removeFromRight (70).withSizeKeepingCentre (70, 34));
        t.removeFromRight (6);
        bajar.setBounds (t.removeFromRight (70).withSizeKeepingCentre (70, 34));
        t.removeFromRight (8);
        etiquetaSeleccion.setBounds (t.removeFromRight (150));
    }
    r.removeFromTop (8);
    auto barra = r.removeFromTop (38);
    filtros.setBounds (barra.removeFromLeft (juce::jmin (400, barra.getWidth() * 60 / 100)));
    barra.removeFromLeft (10);
    orden.setBounds (barra.removeFromLeft (220));
    r.removeFromTop (14);

    if (proc.evidenciaAlterada())
    {
        zonaAlerta = r.removeFromTop (46);
        reabrir.setBounds (zonaAlerta.reduced (7).removeFromRight (140));
        r.removeFromTop (12);
    }
    else
        zonaAlerta = {};

    zonaSentencia = r.removeFromBottom (68);
    r.removeFromBottom (16);
    sala.setBounds (r);

    {
        auto s = zonaSentencia.reduced (14, 13);
        const float k = juce::jmin (1.0f, (float) s.getWidth() / 760.0f);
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

    if (ventanaPrevia != nullptr)
        ventanaPrevia->setBounds (getLocalBounds());
}

} // namespace culpable
