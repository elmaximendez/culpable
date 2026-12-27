#include "DetectiveEditor.h"

namespace culpable
{

using namespace estilo;

namespace
{
// Línea de tiempo de la animación (segundos desde que se marca)
constexpr float kScanFin = 0.9f, kEnhanceFin = 1.5f, kRuedaFin = 2.3f, kSelloFin = 2.7f;

constexpr int kMargen = 20;
constexpr int kCabecera = 66;
constexpr int kFilaPestanas = 50;
constexpr int kAnchoVeredicto = 340;

juce::String nombreCorto (const Sospechoso& s)
{
    return s.meta.nombre.isNotEmpty() ? s.meta.nombre : T ("Testigo #") + juce::String (s.lugar + 1);
}

juce::Colour colorPapel (Papel p)
{
    switch (p)
    {
        case Papel::culpable:   return color::rojo;
        case Papel::complice:   return color::ambar;
        case Papel::cancela:    return color::azul;
        case Papel::coartada:   return color::verde;
        case Papel::victima:    return color::violeta;
        case Papel::desaparece: return color::naranja;
        case Papel::inocente:   break;
    }
    return color::suave;
}

juce::String etiquetaPapel (Papel p)
{
    switch (p)
    {
        case Papel::culpable:   return "Culpable";
        case Papel::complice:   return T ("Cómplice");
        case Papel::cancela:    return "Se cancela";
        case Papel::coartada:   return "Coartada";
        case Papel::victima:    return T ("Víctima");
        case Papel::desaparece: return "Desaparece";
        case Papel::inocente:   return "Inocente";
    }
    return {};
}

const char* kNotasPestanas[] = {
    "Cuando algo suene mal, apretá ¡ALTO! y te digo quién fue.",
    "Mientras suena el tema, anoto cada problema que encuentro.",
    "Sacá una foto de la mezcla y después preguntá qué cambió.",
    "Qué pistas chocan entre sí, y en qué frecuencia.",
};
} // namespace

DetectiveEditor::DetectiveEditor (DetectiveProcessor& p)
    : AudioProcessorEditor (p), proc (p), vistaPatrulla (p), vistaReconstruccion (p), vistaTablero (p)
{
    setLookAndFeel (&laf);
    setWantsKeyboardFocus (true);
    versionTemaVista = versionTema();

    setTono (alto, Tono::principal);
    alto.setTooltip (T ("También con la tecla M o Enter, o mapeando el parámetro \"Marcar\" a una tecla o nota MIDI en tu DAW"));
    alto.onClick = [this] { proc.marcar(); };
    addAndMakeVisible (alto);

    sintoma.addItem (T ("Qué investigar: lo detecto solo"), 1);
    sintoma.addSectionHeading (T ("Síntomas de la mezcla"));
    for (int i = 0; i < (int) Sintoma::cantidad; ++i)
    {
        if (i == kPrimerDelito)
            sintoma.addSectionHeading (T ("Delitos contra la voz"));
        sintoma.addItem (infoSintoma ((Sintoma) i).nombre + T (" · ") + infoSintoma ((Sintoma) i).explicacion, i + 2);
    }
    sintoma.setSelectedId (proc.sintoma + 2, juce::dontSendNotification);
    sintoma.setTooltip (T ("Qué buscar cuando apretás ¡ALTO!. En automático elijo el síntoma que más se pasa."));
    sintoma.onChange = [this] { proc.sintoma = sintoma.getSelectedId() - 2; };
    addAndMakeVisible (sintoma);

    for (int i = 0; i < 6; ++i)
        genero.addItem (T ("Código penal: ") + nombreGenero (i), i + 1);
    genero.setSelectedId (proc.genero + 1, juce::dontSendNotification);
    genero.setTooltip (T ("El género de la canción: cuánto de cada problema se tolera"));
    genero.onChange = [this] { proc.genero = genero.getSelectedId() - 1; };
    addAndMakeVisible (genero);

    ajustesBoton.leerSobrio = [this] { return proc.sobrio; };
    ajustesBoton.alCambiarSobrio = [this] (bool s) { cambiarSobrio (s); };
    ajustesBoton.alCambiarTema = [this] { temaCambiado(); };
    setTono (ajustesBoton, Tono::suave);
    addAndMakeVisible (ajustesBoton);
    addAndMakeVisible (estadoTestigos);

    pestanas.setOpciones ({ T ("¡ALTO!"), "Patrulla", T ("Reconstrucción"), "Tablero" });
    pestanas.setNotas ({ T ("Interrogatorio: los últimos 2 segundos"), T ("Expediente: lo que encontré mientras sonaba"),
                         T ("Reconstrucción de los hechos: qué cambió desde la foto"), T ("Tablero de corcho: quién choca con quién") });
    pestanas.alElegir = [this] (int i) { mostrarVista (i); };
    addAndMakeVisible (pestanas);

    informe.setSobrio (proc.sobrio);
    informe.setSobreTinta (true);
    informe.setAlto (13.5f);
    addAndMakeVisible (informe);

    for (auto* b : { &ejecutar, &apelarAntes, &apelarDespues, &deshacer })
        b->getProperties().set ("enTinta", true);
    setTono (ejecutar, Tono::principal);
    ejecutar.setTooltip (T ("Aplica cada sentencia en el Testigo de esa pista"));
    ejecutar.onClick = [this] { proc.ejecutarSentencia(); };
    apelarAntes.setClickingTogglesState (true);
    apelarDespues.setClickingTogglesState (true);
    apelarAntes.setRadioGroupId (5);
    apelarDespues.setRadioGroupId (5);
    apelarAntes.setTooltip (T ("Apelar: escuchar cómo estaba, con el mismo volumen (aproximado)"));
    apelarDespues.setTooltip (T ("Escuchar con la sentencia aplicada"));
    apelarAntes.onClick = [this] { if (apelarAntes.getToggleState()) proc.apelar (true); };
    apelarDespues.onClick = [this] { if (apelarDespues.getToggleState()) proc.apelar (false); };
    deshacer.setTooltip (T ("Vuelve cada pista a como estaba"));
    deshacer.onClick = [this] { proc.deshacer(); };
    for (auto* b : { &ejecutar, &apelarAntes, &apelarDespues, &deshacer })
        addAndMakeVisible (*b);

    vistaPatrulla.setSobrio (proc.sobrio);
    vistaReconstruccion.setSobrio (proc.sobrio);
    addChildComponent (vistaPatrulla);
    addChildComponent (vistaReconstruccion);
    addChildComponent (vistaTablero);

    addChildComponent (activacion);
    activacion.setAlwaysOnTop (true);
    proc.addChangeListener (this);
    setResizable (true, true);
    setResizeLimits (960, 640, 1800, 1200);
    setSize (1080, 720);
    mostrarVista (proc.vista);
    evidenciaVista = proc.numeroEvidencia();
    inicioAnimacion = juce::Time::getMillisecondCounterHiRes() / 1000.0 - 10.0;
    sincronizar();
    timerCallback();
    startTimerHz (30);
}

DetectiveEditor::~DetectiveEditor()
{
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void DetectiveEditor::cambiarSobrio (bool s)
{
    proc.sobrio = s;
    informe.setSobrio (s);
    vistaPatrulla.setSobrio (s);
    vistaReconstruccion.setSobrio (s);
}

void DetectiveEditor::temaCambiado()
{
    versionTemaVista = versionTema();
    laf.aplicarColores();
    sendLookAndFeelChange();
    repaint();
}

void DetectiveEditor::mostrarVista (int v)
{
    proc.vista = juce::jlimit (0, 3, v);
    pestanas.setElegida (proc.vista);
    const bool alto0 = proc.vista == 0;
    for (auto* c : std::initializer_list<juce::Component*> { &alto, &sintoma, &informe, &ejecutar, &apelarAntes, &apelarDespues, &deshacer })
        c->setVisible (alto0);
    vistaPatrulla.setVisible (proc.vista == 1);
    vistaReconstruccion.setVisible (proc.vista == 2);
    vistaTablero.setVisible (proc.vista == 3);
    repaint();
}

void DetectiveEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (pestanas.getElegida() != juce::jlimit (0, 3, proc.vista))
        mostrarVista (proc.vista);
    if (proc.numeroEvidencia() != evidenciaVista)
    {
        evidenciaVista = proc.numeroEvidencia();
        inicioAnimacion = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        informe.escribir ({});
    }
    sincronizar();
}

void DetectiveEditor::sincronizar()
{
    const auto& v = proc.veredicto();
    const bool hay = v.ok && proc.numeroEvidencia() > 0;
    bool haySentencias = false;
    for (auto& s : v.sospechosos)
        haySentencias = haySentencias || s.datos.activa;

    ejecutar.setEnabled (hay && haySentencias);
    ejecutar.setButtonText (proc.sentenciaEjecutada() ? T ("Sentencia en ejecución") : T ("Ejecutar sentencia"));
    apelarAntes.setEnabled (proc.sentenciaEjecutada());
    apelarDespues.setEnabled (proc.sentenciaEjecutada());
    deshacer.setEnabled (proc.sentenciaEjecutada());
    apelarAntes.setToggleState (proc.sentenciaEjecutada() && proc.escuchandoAntes(), juce::dontSendNotification);
    apelarDespues.setToggleState (proc.sentenciaEjecutada() && ! proc.escuchandoAntes(), juce::dontSendNotification);
    apelarAntes.setButtonText (proc.escuchandoAntes() ? T ("Antes (") + textoDb (proc.compensacionAntesDb()) + ")" : T ("Antes"));
    repaint();
}

float DetectiveEditor::fase (float desde, float hasta) const
{
    if (proc.sobrio)
        return 1.0f;
    const float t = (float) (juce::Time::getMillisecondCounterHiRes() / 1000.0 - inicioAnimacion);
    return juce::jlimit (0.0f, 1.0f, (t - desde) / (hasta - desde));
}

void DetectiveEditor::timerCallback()
{
    // Tema: si cambió en otra ventana o en el sistema, repintar con los colores nuevos.
    if (++ticks % 30 == 0)
        aplicarTema();
    if (versionTema() != versionTemaVista)
        temaCambiado();

    const int n = proc.testigosConectados();
    if (n != testigos)
    {
        testigos = n;
        estadoTestigos.setTexto (n == 0 ? T ("Sin testigos conectados")
                                        : juce::String (n) + (n == 1 ? T (" testigo conectado") : T (" testigos conectados")),
                                 n > 0 ? color::verde : color::ambar);
        estadoTestigos.setTooltip (n == 0 ? T ("Poné un Culpable Testigo último en cada pista para que pueda señalar culpables") : juce::String());
    }

    const auto& v = proc.veredicto();
    if (proc.numeroEvidencia() > 0 && fase (kSelloFin, kSelloFin + 0.01f) < 1.0f)
        repaint();

    if (proc.numeroEvidencia() == 0)
    {
        informe.escribir (T ("CÓMO SE USA\n"
                             "· Poné un Testigo último en cada pista y en los retornos de efectos.\n"
                             "· Dale play. Cuando algo suene mal, apretá ¡ALTO! (o la tecla M).\n"
                             "· Te digo quién tiene la culpa, en qué porcentaje, y cómo arreglarlo.\n"
                             "· Si te convence, ejecutá la sentencia. Siempre podés deshacer."));
    }
    // El informe aparece cuando la rueda de reconocimiento terminó.
    else if (fase (kRuedaFin, kRuedaFin + 0.01f) >= 1.0f)
    {
        juce::String t = v.ok ? v.informe : v.error;
        if (v.ok)
        {
            juce::StringArray sentencias;
            for (auto& s : v.sospechosos)
                if (s.sentencia.isNotEmpty())
                    sentencias.add (T ("· ") + s.sentencia);
            if (! sentencias.isEmpty())
                t << T ("\n\nSENTENCIA SUGERIDA\n") << sentencias.joinIntoString ("\n");
        }
        informe.escribir (t.trim());
    }
}

bool DetectiveEditor::keyPressed (const juce::KeyPress& k)
{
    if (activacion.isVisible())
        return false;
    if (k.getTextCharacter() == 'm' || k.getTextCharacter() == 'M' || k == juce::KeyPress::returnKey)
    {
        proc.marcar();
        return true;
    }
    return false;
}

void DetectiveEditor::paint (juce::Graphics& g)
{
    dibujarFondo (g, getLocalBounds().toFloat());

    dibujarMarca (g, juce::Rectangle<float> ((float) kMargen, 19.0f, 220.0f, 28.0f), "Detective");

    // Qué hace la pestaña elegida
    g.setColour (color::suave);
    g.setFont (fuente (13.0f));
    g.drawFittedText (T (kNotasPestanas[juce::jlimit (0, 3, proc.vista)]),
                      zonaPestanas.withLeft (pestanas.getRight() + 16).withRight (getWidth() - kMargen), juce::Justification::centredLeft, 1, 0.9f);

    if (proc.vista != 0)
        return;

    dibujarAurora (g, zonaAccion.toFloat());
    dibujarEscena (g, zonaEscena.toFloat());
    dibujarForense (g, zonaForense.toFloat());
    dibujarRueda (g, zonaRueda.toFloat());
    dibujarVeredicto (g, zonaVeredicto.toFloat());
}

void DetectiveEditor::dibujarEscena (juce::Graphics& g, juce::Rectangle<float> r)
{
    dibujarVidrio (g, r, kRadioTarjeta);
    auto c = r.reduced (16.0f, 12.0f);
    auto cab = c.removeFromTop (22.0f);

    const auto picos = proc.escena();
    const auto& v = proc.veredicto();
    dibujarTituloTarjeta (g, cab, T ("Escena del crimen"), T ("últimos 2 s"));
    if (proc.numeroEvidencia() == 0)
    {
        g.setColour (color::suave);
        g.setFont (fuente (13.5f));
        g.drawFittedText (T ("Escuchá la mezcla. Cuando algo suene raro, apretá ¡ALTO!:\ncongelo los últimos 2 segundos y busco al culpable."),
                          c.reduced (10.0f).toNearestInt(), juce::Justification::centred, 3);
        return;
    }

    const auto etiqueta = T ("Evidencia #") + juce::String (proc.numeroEvidencia()).paddedLeft ('0', 2)
                        + (v.ok ? T (" · ") + formatoTiempoMs ((double) v.posFin / v.sampleRate) : juce::String());
    auto fila = c.removeFromTop (30.0f);
    dibujarEtiqueta (g, { fila.getX(), fila.getCentreY() + 2.0f }, etiqueta, color::texto);

    auto onda = c.withTrimmedTop (4.0f);
    if (! picos.empty())
    {
        const float ancho = onda.getWidth() / (float) picos.size();
        float maximo = 1.0e-4f;
        for (auto p : picos) maximo = std::max (maximo, p);
        g.setColour (color::texto.withAlpha (0.75f));
        for (size_t i = 0; i < picos.size(); ++i)
        {
            const float h = std::max (0.75f, picos[i] / maximo * onda.getHeight() * 0.48f);
            g.fillRect (onda.getX() + (float) i * ancho, onda.getCentreY() - h, std::max (1.0f, ancho - 0.6f), 2.0f * h);
        }
    }
}

void DetectiveEditor::dibujarForense (juce::Graphics& g, juce::Rectangle<float> r)
{
    dibujarVidrio (g, r, kRadioTarjeta);
    auto c = r.reduced (16.0f, 12.0f);
    auto cab = c.removeFromTop (22.0f);
    const auto& v = proc.veredicto();
    dibujarTituloTarjeta (g, cab, T ("Análisis forense"));

    if (! v.ok || v.espectroDb.empty() || proc.numeroEvidencia() == 0)
    {
        g.setColour (color::suave);
        g.setFont (fuente (13.0f));
        g.drawFittedText (T ("El espectro y la banda del problema."), c.toNearestInt(), juce::Justification::centred, 2);
        return;
    }

    const float fScan = fase (0.0f, kScanFin);
    const float fZoom = fase (kScanFin, kEnhanceFin);
    auto fila = c.removeFromTop (30.0f);
    auto area = c.withTrimmedTop (4.0f);

    // Rango visible: de todo el espectro (20 Hz–20 kHz) al zoom sobre la banda.
    const float lo0 = std::log10 (20.0f), hi0 = std::log10 ((float) std::min (20000.0, v.sampleRate * 0.45));
    const float bandaLo = std::log10 (std::max (20.0f, v.info.loHz / 1.6f));
    const float bandaHi = std::log10 (std::min (std::pow (10.0f, hi0), v.info.hiHz * 1.6f));
    const float suaveZoom = fZoom * fZoom * (3.0f - 2.0f * fZoom);
    const float lo = juce::jmap (suaveZoom, lo0, bandaLo), hi = juce::jmap (suaveZoom, hi0, bandaHi);

    auto xDe = [&] (float hz) { return juce::jmap ((std::log10 (hz) - lo) / (hi - lo), area.getX(), area.getRight()); };

    float maxDb = -200.0f;
    for (auto d : v.espectroDb) maxDb = std::max (maxDb, d);
    auto yDe = [&] (float db) { return juce::jmap (juce::jlimit (-70.0f, 0.0f, db - maxDb), -70.0f, 0.0f, area.getBottom(), area.getY() + 4.0f); };

    // Banda del síntoma
    auto banda = juce::Rectangle<float>::leftTopRightBottom (std::max (area.getX(), xDe (v.info.loHz)), area.getY(),
                                                             std::min (area.getRight(), xDe (v.info.hiHz)), area.getBottom());
    g.setColour (color::rojo.withAlpha (0.08f + 0.1f * suaveZoom));
    g.fillRoundedRectangle (banda, 8.0f);

    juce::Path p;
    bool primero = true;
    const float limiteScan = area.getX() + area.getWidth() * fScan;
    for (int k = 1; k < (int) v.espectroDb.size(); ++k)
    {
        const float hz = (float) (k * v.sampleRate / bus::kTamFft);
        const float x = xDe (hz);
        if (x < area.getX() - 2 || x > area.getRight() + 2 || x > limiteScan)
            continue;
        const float y = yDe (v.espectroDb[(size_t) k]);
        if (primero) { p.startNewSubPath (x, y); primero = false; }
        else p.lineTo (x, y);
    }
    g.setColour (color::azul);
    g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (fScan < 1.0f)
    {
        g.setColour (color::azul.withAlpha (0.6f));
        g.drawVerticalLine ((int) limiteScan, area.getY(), area.getBottom());
    }
    if (fZoom >= 1.0f)
    {
        const auto t = v.info.nombre + T (" · ") + textoHz (v.info.loHz) + T ("–") + textoHz (v.info.hiHz);
        dibujarEtiqueta (g, { fila.getX(), fila.getCentreY() + 2.0f }, t, color::rojo);
    }
}

void DetectiveEditor::dibujarRueda (juce::Graphics& g, juce::Rectangle<float> r)
{
    dibujarTarjeta (g, r);
    auto c = r.reduced (20.0f, 16.0f);
    dibujarTituloTarjeta (g, c.removeFromTop (22.0f), T ("Rueda de reconocimiento"), T ("cuánto aporta cada pista al problema"));
    c.removeFromTop (8.0f);

    const auto& v = proc.veredicto();
    if (! v.ok || v.sospechosos.empty() || proc.numeroEvidencia() == 0)
    {
        g.setColour (color::suave);
        g.setFont (fuente (13.5f));
        g.drawFittedText (testigos > 0 ? T ("Acá aparecen las pistas, de la más culpable a la menos.")
                                       : T ("Acá aparecen las pistas, de la más culpable a la menos.\nPara eso cada pista necesita un Testigo."),
                          c.toNearestInt(), juce::Justification::centred, 3);
        return;
    }

    const float fRueda = fase (kEnhanceFin, kRuedaFin);
    const float fSello = fase (kRuedaFin, kSelloFin);
    const int n = std::min (8, (int) v.sospechosos.size());
    const float altoFila = std::min (44.0f, c.getHeight() / (float) n);

    float maximo = 1.0f;
    for (int i = 0; i < n; ++i)
        maximo = std::max (maximo, std::abs (v.sospechosos[(size_t) i].porcentaje));

    for (int i = 0; i < n; ++i)
    {
        const auto& s = v.sospechosos[(size_t) i];
        const float aparece = juce::jlimit (0.0f, 1.0f, fRueda * (float) n - (float) i);
        if (aparece <= 0.0f)
            continue;

        const bool culpable = s.papel == Papel::culpable;
        const auto col = colorPapel (s.papel);
        auto f = juce::Rectangle<float> (c.getX(), c.getY() + altoFila * (float) i, c.getWidth(), altoFila - 4.0f);
        g.setOpacity (aparece);
        if (culpable && fSello > 0.0f)
        {
            g.setColour (color::rojo.withAlpha ((temaOscuro() ? 0.16f : 0.07f) * fSello));
            g.fillRoundedRectangle (f.expanded (6.0f, 0.0f), kRadioCampo);
        }

        // Inicial en un círculo
        auto avatar = f.removeFromLeft (f.getHeight()).withSizeKeepingCentre (28.0f, 28.0f);
        const auto colAvatar = fSello > 0.0f && s.papel != Papel::inocente ? col : color::suave;
        g.setColour (colAvatar.withAlpha (temaOscuro() ? 0.25f : 0.14f));
        g.fillEllipse (avatar);
        g.setColour (temaOscuro() ? colAvatar.brighter (0.3f) : colAvatar.darker (0.1f));
        g.setFont (fuente (13.0f, Peso::semi));
        g.drawText (nombreCorto (s).substring (0, 1).toUpperCase(), avatar, juce::Justification::centred);

        f.removeFromLeft (10.0f);
        auto nombre = f.removeFromLeft (juce::jmin (170.0f, f.getWidth() * 0.3f));
        g.setColour (color::texto);
        g.setFont (fuente (13.5f, culpable ? Peso::semi : Peso::medio));
        g.drawFittedText (nombreCorto (s), nombre.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);

        // Porcentaje y huella a la derecha
        auto derecha = f.removeFromRight (120.0f);
        const bool coartada = s.papel == Papel::coartada;
        g.setColour (coartada ? color::suave : color::texto);
        g.setFont (fuente (15.0f, Peso::semi));
        g.drawText (juce::String (juce::roundToInt (s.porcentaje)) + "%", derecha.removeFromRight (52.0f), juce::Justification::centredRight);
        g.setColour (color::suave);
        g.setFont (fuente (11.5f));
        g.drawText (T ("huella ") + juce::String (juce::roundToInt (s.coincidencia * 100.0f)) + "%", derecha, juce::Justification::centredRight);

        // Etiqueta del papel
        auto zonaEtiqueta = f.removeFromLeft (104.0f);
        if (fSello > 0.0f && s.papel != Papel::inocente)
        {
            g.setOpacity (aparece * fSello);
            dibujarEtiqueta (g, { zonaEtiqueta.getX(), zonaEtiqueta.getCentreY() }, etiquetaPapel (s.papel), col, culpable);
            g.setOpacity (aparece);
        }

        // Barra
        auto barra = f.reduced (0.0f, (f.getHeight() - 8.0f) * 0.5f).withTrimmedRight (12.0f);
        g.setColour (color::superficie2);
        g.fillRoundedRectangle (barra, 4.0f);
        const float k = std::abs (s.porcentaje) / maximo * aparece;
        g.setColour (s.porcentaje < 0 ? color::azul : culpable ? color::rojo : col.interpolatedWith (color::suave, 0.35f));
        g.fillRoundedRectangle (barra.withWidth (std::max (barra.getHeight(), barra.getWidth() * k)), 4.0f);
    }
    g.setOpacity (1.0f);
}

void DetectiveEditor::dibujarVeredicto (juce::Graphics& g, juce::Rectangle<float> r)
{
    dibujarTarjetaTinta (g, r);
    auto c = r.reduced (20.0f, 18.0f);
    const bool hay = proc.numeroEvidencia() > 0;
    dibujarTituloTarjeta (g, c.removeFromTop (22.0f), hay ? T ("Veredicto") : T ("El Detective"),
                          hay ? T ("evidencia #") + juce::String (proc.numeroEvidencia()).paddedLeft ('0', 2) : T ("en el master"), color::sobreTinta);

    if (hay && proc.sentenciaEjecutada())
    {
        const auto t = proc.escuchandoAntes() ? T ("Apelación: escuchando antes") : T ("Sentencia en ejecución");
        dibujarEtiqueta (g, { c.getX(), c.getY() + 18.0f }, t, proc.escuchandoAntes() ? color::ambar : color::verde, true);
    }

    // Separador sobre los botones
    g.setColour (color::sobreTinta.withAlpha (0.12f));
    g.fillRect (juce::Rectangle<float> (c.getX(), (float) ejecutar.getY() - 16.0f, c.getWidth(), 1.0f));
}

void DetectiveEditor::resized()
{
    activacion.setBounds (getLocalBounds());
    auto r = getLocalBounds();
    auto cab = r.removeFromTop (kCabecera).reduced (kMargen, 0).withSizeKeepingCentre (getWidth() - 2 * kMargen, 34);
    ajustesBoton.setBounds (cab.removeFromRight (92));
    cab.removeFromRight (8);
    genero.setBounds (cab.removeFromRight (200));
    cab.removeFromLeft (250);
    estadoTestigos.setBounds (cab.removeFromLeft (200).withSizeKeepingCentre (200, 30));

    zonaPestanas = r.removeFromTop (kFilaPestanas).reduced (kMargen, 0);
    pestanas.setBounds (zonaPestanas.withWidth (470).withSizeKeepingCentre (470, 40).withX (zonaPestanas.getX()));

    auto contenido = r.reduced (kMargen, 0).withTrimmedTop (8).withTrimmedBottom (kMargen);
    vistaPatrulla.setBounds (contenido);
    vistaReconstruccion.setBounds (contenido);
    vistaTablero.setBounds (contenido);

    // ¡ALTO!: a la derecha el veredicto; a la izquierda la acción, la escena y la rueda.
    auto izq = contenido;
    zonaVeredicto = izq.removeFromRight (kAnchoVeredicto);
    izq.removeFromRight (16);

    {
        auto v = zonaVeredicto.reduced (20, 18);
        auto botones = v.removeFromBottom (88);
        ejecutar.setBounds (botones.removeFromTop (42));
        botones.removeFromTop (10);
        const int w = (botones.getWidth() - 16) / 3;
        apelarAntes.setBounds (botones.removeFromLeft (w + 10));
        botones.removeFromLeft (6);
        apelarDespues.setBounds (botones.removeFromLeft (w - 4));
        botones.removeFromLeft (10);
        deshacer.setBounds (botones);
        v.removeFromTop (56);
        informe.setBounds (v.withTrimmedBottom (28));
    }

    zonaAccion = izq.removeFromTop (juce::jmax (236, izq.getHeight() * 45 / 100));
    izq.removeFromTop (16);
    zonaRueda = izq;

    auto a = zonaAccion.reduced (16);
    auto fila = a.removeFromTop (42);
    alto.setBounds (fila.removeFromLeft (juce::jmin (330, fila.getWidth() / 2)));
    fila.removeFromLeft (10);
    sintoma.setBounds (fila.withSizeKeepingCentre (fila.getWidth(), 38));
    a.removeFromTop (14);
    zonaEscena = a.removeFromLeft (a.getWidth() * 56 / 100);
    a.removeFromLeft (12);
    zonaForense = a;
}

} // namespace culpable
