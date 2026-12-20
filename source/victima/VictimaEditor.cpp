#include "VictimaEditor.h"

#include "../core/Ajustes.h"

namespace culpable
{

using namespace estilo;

namespace
{
constexpr int kCabecera = 64;
constexpr int kAnchoIzq = 310;
constexpr int kPie = 64;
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
    abrir.setColour (juce::TextButton::buttonColourId, color::rojo);
    abrir.setColour (juce::TextButton::textColourOffId, color::tiza);
    noMostrar.setColour (juce::ToggleButton::textColourId, color::tinta);
    noMostrar.setColour (juce::ToggleButton::tickColourId, color::rojo);
    noMostrar.setColour (juce::ToggleButton::tickDisabledColourId, color::tinta);
    addAndMakeVisible (abrir);
    addAndMakeVisible (todavia);
    addAndMakeVisible (noMostrar);
}

void VictimaEditor::VentanaPrevia::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.7f));
    auto r = getLocalBounds().toFloat().withSizeKeepingCentre (540.0f, 270.0f);
    dibujarExpediente (g, r, T ("EXPEDIENTE NUEVO"));
    auto t = r.reduced (28.0f).withTrimmedTop (22.0f);
    g.setColour (color::tinta);
    g.setFont (titulo (22.0f));
    g.drawText (T ("Antes de abrir el expediente"), t.removeFromTop (30.0f), juce::Justification::centredLeft);
    g.setFont (maquina (14.0f));
    g.drawFittedText (T ("Culpable va a estudiar esta toma palabra por palabra. Si después editás, movés o "
                         "reemplazás la voz, la evidencia deja de coincidir y vas a tener que reabrir el caso."),
                      t.removeFromTop (100.0f).toNearestInt(), juce::Justification::topLeft, 6);
}

void VictimaEditor::VentanaPrevia::resized()
{
    auto r = getLocalBounds().withSizeKeepingCentre (540, 270).reduced (28);
    auto abajo = r.removeFromBottom (34);
    abrir.setBounds (abajo.removeFromLeft (170));
    abajo.removeFromLeft (12);
    todavia.setBounds (abajo.removeFromLeft (140));
    noMostrar.setBounds (abajo.withTrimmedLeft (12));
}

// ============================================================================
VictimaEditor::VictimaEditor (VictimaProcessor& p)
    : AudioProcessorEditor (p), proc (p), sala (p)
{
    setLookAndFeel (&laf);

    plaquita.setTexto (T ("MODO INVESTIGACIÓN · SIN ARA"));
    addAndMakeVisible (plaquita);

    etiquetaArtista.setText ("Artista", juce::dontSendNotification);
    etiquetaGenero.setText (T ("Código penal"), juce::dontSendNotification);
    for (auto* l : { &etiquetaArtista, &etiquetaGenero })
    {
        l->setFont (maquina (11.0f, true));
        l->setColour (juce::Label::textColourId, color::gris);
        addAndMakeVisible (*l);
    }

    artista.setFont (maquina (14.0f));
    artista.setTextToShowWhenEmpty (T ("perfil por artista"), color::gris);
    artista.setText (proc.artista, false);
    artista.applyColourToAllText (color::tinta);
    artista.onTextChange = [this] { proc.artista = artista.getText(); };
    artista.setTooltip (T ("El perfil de la voz (dónde están sus eses) se guarda por artista"));
    addAndMakeVisible (artista);

    for (int i = 0; i < 6; ++i)
        genero.addItem (nombreGenero (i), i + 1);
    genero.setSelectedId (proc.genero + 1, juce::dontSendNotification);
    genero.onChange = [this] { proc.cambiarGenero (genero.getSelectedId() - 1); sala.actualizar(); };
    genero.setTooltip (T ("Cuánta sibilancia y aspereza se tolera según el género"));
    addAndMakeVisible (genero);

    sobrio.setToggleState (proc.sobrio, juce::dontSendNotification);
    sobrio.setTooltip (T ("Apaga las animaciones para sesiones largas"));
    sobrio.onClick = [this]
    {
        proc.sobrio = sobrio.getToggleState();
        informe.setSobrio (proc.sobrio);
        cadena.setSobrio (proc.sobrio);
    };
    addAndMakeVisible (sobrio);

    letra.setMultiLine (true, true);
    letra.setReturnKeyStartsNewLine (true);
    letra.setScrollbarsShown (true);
    letra.setFont (maquina (13.0f));
    letra.setTextToShowWhenEmpty (T ("Pegá acá la letra del tema (español o inglés).\nCon la letra, cada ese sabe de qué palabra es."), color::gris);
    letra.setText (proc.letra, false);
    letra.applyColourToAllText (color::tinta);
    letra.onTextChange = [this] { proc.letra = letra.getText(); };
    addAndMakeVisible (letra);

    botonAbrir.setColour (juce::TextButton::buttonColourId, color::rojo);
    botonAbrir.setColour (juce::TextButton::textColourOffId, color::tiza);
    botonAbrir.onClick = [this] { botonCaso(); };
    addAndMakeVisible (botonAbrir);
    botonCancelar.onClick = [this] { proc.cancelarInvestigacion(); };
    addChildComponent (botonCancelar);

    informe.setAlto (13.0f);
    cadena.setAlto (12.0f);
    informe.setSobrio (proc.sobrio);
    cadena.setSobrio (proc.sobrio);
    addAndMakeVisible (informe);
    addAndMakeVisible (cadena);

    // Sala de evidencias
    auto filtro = [this] (juce::TextButton& b, SalaEvidencias::Filtro f)
    {
        b.setClickingTogglesState (true);
        b.setRadioGroupId (77);
        b.onClick = [this, f, &b] { if (b.getToggleState()) sala.setFiltro (f); };
        addAndMakeVisible (b);
    };
    filtro (filtroTodas, SalaEvidencias::Filtro::todas);
    filtro (filtroSuaves, SalaEvidencias::Filtro::suaves);
    filtro (filtroDuras, SalaEvidencias::Filtro::duras);
    filtro (filtroAsp, SalaEvidencias::Filtro::asperezas);
    filtro (filtroResp, SalaEvidencias::Filtro::respiraciones);
    filtroTodas.setToggleState (true, juce::dontSendNotification);
    filtroSuaves.setTooltip (T ("s, z, ce, ci"));
    filtroDuras.setTooltip (T ("t, ch, k"));
    filtroAsp.setTooltip (T ("Vocales largas que raspan entre 2 y 5 kHz"));
    filtroResp.setTooltip (T ("Respiraciones antes de cada frase: si la voz está sobrecomprimida, suenan casi tan fuerte como el canto"));

    orden.addItem (T ("Más peligrosas primero"), 1);
    orden.addItem (T ("En orden de aparición"), 2);
    orden.setSelectedId (1, juce::dontSendNotification);
    orden.onChange = [this] { sala.setOrden (orden.getSelectedId() == 1 ? SalaEvidencias::Orden::peligro : SalaEvidencias::Orden::tiempo); };
    addAndMakeVisible (orden);

    bajar.onClick = [this] { proc.moverGanancias (sala.seleccionadas(), -1.0f); };
    subir.onClick = [this] { proc.moverGanancias (sala.seleccionadas(), 1.0f); };
    todas.onClick = [this] { sala.seleccionarTodas(); };
    bajar.setTooltip (T ("Bajar 1 dB todas las seleccionadas (clic, Shift+clic o Cmd/Ctrl+clic en las bolsas)"));
    for (auto* b : { &bajar, &subir, &todas })
        addAndMakeVisible (*b);
    etiquetaSeleccion.setFont (maquina (12.0f));
    etiquetaSeleccion.setColour (juce::Label::textColourId, color::gris);
    addAndMakeVisible (etiquetaSeleccion);
    sala.alCambiarSeleccion = [this]
    {
        const auto n = sala.seleccionadas().size();
        etiquetaSeleccion.setText (n == 0 ? juce::String() : juce::String ((int) n) + T (" seleccionadas"), juce::dontSendNotification);
        bajar.setEnabled (n > 0);
        subir.setEnabled (n > 0);
    };
    sala.alCambiarSeleccion();
    addAndMakeVisible (sala);

    // Sentencia
    sugerida.setTooltip (T ("Pone cada fader según el código penal del género, sin pasar la constitución (que la palabra se siga entendiendo)"));
    ejecutar.setTooltip (T ("Aplica la sentencia: sólo actúa en las palabras marcadas, con la cantidad de cada fader"));
    apelarAntes.setTooltip (T ("Escuchar cómo estaba, con el mismo volumen"));
    deshacer.setTooltip (T ("Vuelve los faders a como estaban y deja de aplicar la sentencia"));
    sugerida.onClick = [this] { proc.sentenciaSugerida(); };
    ejecutar.onClick = [this] { proc.ejecutarSentencia(); };
    ejecutar.setColour (juce::TextButton::buttonColourId, color::rojo);
    ejecutar.setColour (juce::TextButton::textColourOffId, color::tiza);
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
    reabrir.setColour (juce::TextButton::buttonColourId, color::cinta);
    addChildComponent (reabrir);

    proc.addChangeListener (this);
    setResizable (true, true);
    setResizeLimits (980, 620, 2000, 1200);
    setSize (1160, 700);
    sincronizar();
    startTimerHz (30);
}

VictimaEditor::~VictimaEditor()
{
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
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
        case E::investigando: botonAbrir.setButtonText (T ("Cerrar investigación")); break;
        case E::analizando:   botonAbrir.setButtonText (T ("Analizando...")); break;
        case E::casoAbierto:  botonAbrir.setButtonText ("Reabrir caso"); break;
    }
    botonAbrir.setEnabled (est != E::analizando);
    botonCancelar.setVisible (est == E::investigando);

    juce::String t = proc.informe();
    if (est == E::investigando)
        t << T ("\n\nEscuché ") << formatoTiempo (proc.segundosEscuchados()) << T (" de la toma")
          << (proc.estaSonando() ? T (" · grabando evidencia") : T (" · en pausa"));
    informe.escribir (t);
    cadena.escribir (proc.informeCadena());

    const bool hayCaso = est == E::casoAbierto && ! proc.evidencias().empty();
    for (auto* b : { &sugerida, &ejecutar, &apelarAntes, &apelarDespues, &deshacer })
        b->setEnabled (hayCaso);
    apelarAntes.setEnabled (hayCaso && proc.sentenciaEjecutada());
    apelarDespues.setEnabled (hayCaso && proc.sentenciaEjecutada());
    deshacer.setEnabled (hayCaso && (proc.sentenciaEjecutada() || proc.puedeDeshacer()));
    ejecutar.setButtonText (proc.sentenciaEjecutada() ? T ("Sentencia en ejecución") : T ("Ejecutar sentencia"));
    apelarAntes.setToggleState (proc.escuchandoAntes(), juce::dontSendNotification);
    apelarDespues.setToggleState (! proc.escuchandoAntes(), juce::dontSendNotification);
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
    if (proc.estado() == VictimaProcessor::Estado::investigando && ! proc.sobrio)
    {
        barrido = std::fmod (barrido + 0.012f, 1.0f);
        repaint (sala.getBounds());
    }
}

void VictimaEditor::paint (juce::Graphics& g)
{
    ambiente.dibujar (g, getLocalBounds());

    // Cabecera
    auto cab = getLocalBounds().removeFromTop (kCabecera).toFloat();
    dibujarBarra (g, cab, true);
    g.setFont (titulo (30.0f));
    textoConHalo (g, "CULPABLE", cab.reduced (18.0f, 0.0f).removeFromLeft (180.0f), juce::Justification::centredLeft, color::rojo);
    g.setColour (color::tiza);
    g.setFont (maquina (15.0f, true));
    g.drawText (T ("VÍCTIMA · voz principal"), cab.reduced (18.0f, 0.0f).withTrimmedLeft (178.0f).removeFromLeft (230.0f),
                juce::Justification::centredLeft);

    // Columna izquierda: expediente
    auto izq = getLocalBounds().withTrimmedTop (kCabecera + 12).withTrimmedBottom (kPie).removeFromLeft (kAnchoIzq).reduced (12, 0).toFloat();
    dibujarExpediente (g, izq, T ("EXPEDIENTE · LETRA"));

    // Título de la sala
    auto der = getLocalBounds().withTrimmedTop (kCabecera + 12).withTrimmedLeft (kAnchoIzq).withTrimmedBottom (kPie).reduced (12, 0);
    g.setColour (color::tiza);
    g.setFont (maquina (14.0f, true));
    g.drawText (T ("SALA DE EVIDENCIAS") + (proc.evidencias().empty() ? juce::String()
                                                                       : T (" · ") + juce::String ((int) proc.evidencias().size()) + T (" bolsas")),
                der.removeFromTop (28), juce::Justification::centredLeft);

    if (proc.evidenciaAlterada())
    {
        auto banda = juce::Rectangle<float> ((float) sala.getX(), (float) sala.getY() - 46.0f, (float) sala.getWidth(), 38.0f);
        resplandor (g, banda, color::cinta, 14.0f, 0.22f);
        g.setColour (color::cinta);
        g.fillRect (banda);
        sombrear (g, banda, 0.0f, 0.8f);
        g.setColour (color::tinta);
        g.setFont (maquina (14.0f, true));
        g.drawText (T ("EVIDENCIA ALTERADA. La voz cambió desde el análisis."), banda.reduced (14.0f, 0.0f), juce::Justification::centredLeft);
    }

    // Pie
    auto pie = getLocalBounds().removeFromBottom (kPie).toFloat();
    dibujarBarra (g, pie, false);
    g.setColour (color::gris);
    g.setFont (maquina (11.0f, true));
    g.drawText (T ("APELAR"), pie.withTrimmedLeft ((float) apelarAntes.getX() - 60.0f).removeFromLeft (56.0f), juce::Justification::centredRight);
}

void VictimaEditor::paintOverChildren (juce::Graphics& g)
{
    using E = VictimaProcessor::Estado;
    const auto s = sala.getBounds().toFloat();

    if (proc.estado() == E::investigando || proc.estado() == E::analizando)
    {
        dibujarCinta (g, s.expanded (6.0f), T ("ESCENA DEL CRIMEN · NO PASAR"), 18.0f);
        if (! proc.sobrio && proc.estado() == E::investigando)
        {
            const float x = s.getX() + s.getWidth() * barrido;
            g.setGradientFill (juce::ColourGradient (color::cinta.withAlpha (0.0f), x - 60.0f, 0.0f,
                                                     color::cinta.withAlpha (0.35f), x, 0.0f, false));
            g.fillRect (juce::Rectangle<float> (x - 60.0f, s.getY() + 20.0f, 60.0f, s.getHeight() - 40.0f));
        }
    }

    if (proc.estado() == E::casoAbierto && proc.sentenciaEjecutada())
        dibujarSello (g, juce::Rectangle<float> (200.0f, 56.0f).withCentre ({ (float) kAnchoIzq * 0.5f, (float) informe.getBottom() - 34.0f }),
                      proc.escuchandoAntes() ? T ("APELACIÓN") : T ("SENTENCIADA"), color::rojo, -0.15f, 0.75f);

}

void VictimaEditor::resized()
{
    auto r = getLocalBounds();
    auto cab = r.removeFromTop (kCabecera).reduced (14, 14);
    sobrio.setBounds (cab.removeFromRight (120));
    cab.removeFromRight (10);
    genero.setBounds (cab.removeFromRight (160).withTrimmedTop (14));
    etiquetaGenero.setBounds (genero.getBounds().withY (cab.getY() - 4).withHeight (16));
    cab.removeFromRight (10);
    artista.setBounds (cab.removeFromRight (170).withTrimmedTop (14));
    etiquetaArtista.setBounds (artista.getBounds().withY (cab.getY() - 4).withHeight (16));
    cab.removeFromRight (14);
    plaquita.setBounds (cab.removeFromRight (230).withSizeKeepingCentre (230, 24));

    auto pie = r.removeFromBottom (kPie).reduced (14, 14);
    sugerida.setBounds (pie.removeFromLeft (190));
    pie.removeFromLeft (10);
    ejecutar.setBounds (pie.removeFromLeft (210));
    deshacer.setBounds (pie.removeFromRight (120));
    pie.removeFromRight (14);
    apelarDespues.setBounds (pie.removeFromRight (110));
    apelarAntes.setBounds (pie.removeFromRight (150));

    r.removeFromTop (12);
    auto izq = r.removeFromLeft (kAnchoIzq).reduced (12, 0).withTrimmedTop (20).reduced (12, 12);
    auto botones = izq.removeFromTop (34);
    botonCancelar.setBounds (botones.removeFromRight (90));
    botones.removeFromRight (6);
    botonAbrir.setBounds (botones);
    izq.removeFromTop (10);
    letra.setBounds (izq.removeFromTop (juce::jmax (120, izq.getHeight() / 3)));
    izq.removeFromTop (10);
    informe.setBounds (izq.removeFromTop (izq.getHeight() / 2));
    izq.removeFromTop (6);
    cadena.setBounds (izq);

    auto der = r.reduced (12, 0).withTrimmedBottom (12);
    auto filaTitulo = der.removeFromTop (28);
    todas.setBounds (filaTitulo.removeFromRight (160));
    filaTitulo.removeFromRight (6);
    subir.setBounds (filaTitulo.removeFromRight (64));
    filaTitulo.removeFromRight (4);
    bajar.setBounds (filaTitulo.removeFromRight (64));
    filaTitulo.removeFromRight (6);
    etiquetaSeleccion.setBounds (filaTitulo.removeFromRight (130));
    der.removeFromTop (6);
    auto barra = der.removeFromTop (30);
    for (auto* b : { &filtroTodas, &filtroSuaves, &filtroDuras, &filtroAsp, &filtroResp })
    {
        b->setBounds (barra.removeFromLeft (b == &filtroAsp ? 96 : b == &filtroResp ? 118 : 72));
        barra.removeFromLeft (4);
    }
    barra.removeFromLeft (8);
    orden.setBounds (barra.removeFromLeft (juce::jmin (210, barra.getWidth())));
    der.removeFromTop (12);
    if (proc.evidenciaAlterada())
    {
        auto banda = der.removeFromTop (38);
        reabrir.setBounds (banda.removeFromRight (150).reduced (5));
        der.removeFromTop (8);
    }
    sala.setBounds (der);

    if (ventanaPrevia != nullptr)
        ventanaPrevia->setBounds (getLocalBounds());
}

} // namespace culpable
