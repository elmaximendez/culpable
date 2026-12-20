#include "DetectiveEditor.h"

namespace culpable
{

using namespace estilo;

namespace
{
// Línea de tiempo de la animación (segundos desde que se marca)
constexpr float kScanFin = 0.9f, kEnhanceFin = 1.5f, kRuedaFin = 2.3f, kSelloFin = 2.7f;

juce::String nombreCorto (const Sospechoso& s)
{
    return s.meta.nombre.isNotEmpty() ? s.meta.nombre : T ("Testigo #") + juce::String (s.lugar + 1);
}
} // namespace

DetectiveEditor::DetectiveEditor (DetectiveProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&laf);
    setWantsKeyboardFocus (true);

    alto.setColour (juce::TextButton::buttonColourId, color::rojo);
    alto.setColour (juce::TextButton::textColourOffId, color::tiza);
    alto.setTooltip (T ("También con la tecla M o Enter, o mapeando el parámetro \"Marcar\" a una tecla o nota MIDI en tu DAW"));
    alto.onClick = [this] { proc.marcar(); };
    addAndMakeVisible (alto);

    sintoma.addItem (T ("Síntoma: lo detecta solo"), 1);
    for (int i = 0; i < (int) Sintoma::cantidad; ++i)
        sintoma.addItem (infoSintoma ((Sintoma) i).nombre + T (" · ") + infoSintoma ((Sintoma) i).explicacion, i + 2);
    sintoma.setSelectedId (proc.sintoma + 2, juce::dontSendNotification);
    sintoma.onChange = [this] { proc.sintoma = sintoma.getSelectedId() - 2; };
    addAndMakeVisible (sintoma);

    for (int i = 0; i < 6; ++i)
        genero.addItem (T ("Código penal: ") + nombreGenero (i), i + 1);
    genero.setSelectedId (proc.genero + 1, juce::dontSendNotification);
    genero.onChange = [this] { proc.genero = genero.getSelectedId() - 1; };
    addAndMakeVisible (genero);

    sobrio.setToggleState (proc.sobrio, juce::dontSendNotification);
    sobrio.onClick = [this] { proc.sobrio = sobrio.getToggleState(); informe.setSobrio (proc.sobrio); };
    addAndMakeVisible (sobrio);

    informe.setSobrio (proc.sobrio);
    informe.setAlto (13.0f);
    addAndMakeVisible (informe);

    ejecutar.setColour (juce::TextButton::buttonColourId, color::rojo);
    ejecutar.setColour (juce::TextButton::textColourOffId, color::tiza);
    ejecutar.setTooltip (T ("Aplica cada sentencia en el Testigo de esa pista"));
    ejecutar.onClick = [this] { proc.ejecutarSentencia(); };
    apelarAntes.setClickingTogglesState (true);
    apelarDespues.setClickingTogglesState (true);
    apelarAntes.setRadioGroupId (5);
    apelarDespues.setRadioGroupId (5);
    apelarAntes.setTooltip (T ("Escuchar cómo estaba, con el mismo volumen (aproximado)"));
    apelarAntes.onClick = [this] { if (apelarAntes.getToggleState()) proc.apelar (true); };
    apelarDespues.onClick = [this] { if (apelarDespues.getToggleState()) proc.apelar (false); };
    deshacer.onClick = [this] { proc.deshacer(); };
    for (auto* b : { &ejecutar, &apelarAntes, &apelarDespues, &deshacer })
        addAndMakeVisible (*b);

    proc.addChangeListener (this);
    setResizable (true, true);
    setResizeLimits (900, 600, 1800, 1200);
    setSize (1040, 680);
    evidenciaVista = proc.numeroEvidencia();
    inicioAnimacion = juce::Time::getMillisecondCounterHiRes() / 1000.0 - 10.0;
    sincronizar();
    startTimerHz (30);
}

DetectiveEditor::~DetectiveEditor()
{
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void DetectiveEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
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
    apelarAntes.setToggleState (proc.escuchandoAntes(), juce::dontSendNotification);
    apelarDespues.setToggleState (! proc.escuchandoAntes(), juce::dontSendNotification);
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
    const int n = proc.testigosConectados();
    if (n != testigos)
    {
        testigos = n;
        repaint();
    }

    const auto& v = proc.veredicto();
    if (proc.numeroEvidencia() > 0 && fase (kSelloFin, kSelloFin + 0.01f) < 1.0f)
        repaint();

    // El informe se tipea cuando la rueda de reconocimiento terminó.
    if (proc.numeroEvidencia() > 0 && fase (kRuedaFin, kRuedaFin + 0.01f) >= 1.0f)
    {
        juce::String t = v.ok ? v.informe : v.error;
        if (v.ok)
        {
            juce::StringArray sentencias;
            for (auto& s : v.sospechosos)
                if (s.sentencia.isNotEmpty())
                    sentencias.add (T ("  · ") + s.sentencia);
            if (! sentencias.isEmpty())
                t << T ("\n\nSENTENCIA SUGERIDA:\n") << sentencias.joinIntoString ("\n");
        }
        informe.escribir (t);
    }
}

bool DetectiveEditor::keyPressed (const juce::KeyPress& k)
{
    if (k.getTextCharacter() == 'm' || k.getTextCharacter() == 'M' || k == juce::KeyPress::returnKey)
    {
        proc.marcar();
        return true;
    }
    return false;
}

void DetectiveEditor::paint (juce::Graphics& g)
{
    ambiente.dibujar (g, getLocalBounds());

    auto cab = getLocalBounds().removeFromTop (60).toFloat();
    dibujarBarra (g, cab, true);
    g.setFont (titulo (30.0f));
    textoConHalo (g, "CULPABLE", cab.reduced (18.0f, 0.0f).removeFromLeft (180.0f), juce::Justification::centredLeft, color::rojo);
    g.setColour (color::tiza);
    g.setFont (maquina (15.0f, true));
    g.drawText (T ("DETECTIVE · master"), cab.reduced (18.0f, 0.0f).withTrimmedLeft (178.0f), juce::Justification::centredLeft);
    {
        // Lucecita de "testigos conectados"
        auto zona = cab.reduced (18.0f, 0.0f).withTrimmedLeft (420.0f).removeFromLeft (240.0f);
        auto led = zona.removeFromLeft (12.0f).withSizeKeepingCentre (8.0f, 8.0f);
        zona.removeFromLeft (8.0f);
        const auto c = testigos > 0 ? color::verde : color::gris;
        if (testigos > 0)
            charcoDeLuz (g, led.expanded (10.0f), led.getCentre(), 10.0f, c.brighter (0.4f), 0.5f);
        g.setColour (c.brighter (testigos > 0 ? 0.3f : 0.0f));
        g.fillEllipse (led);
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.fillEllipse (led.reduced (2.5f).translated (-0.8f, -0.8f));
        g.setColour (c);
        g.setFont (maquina (12.0f, true));
        g.drawText (juce::String (testigos) + (testigos == 1 ? T (" testigo conectado") : T (" testigos conectados")),
                    zona, juce::Justification::centredLeft);
    }

    dibujarEscena (g, zonaEscena.toFloat());
    dibujarForense (g, zonaForense.toFloat());
    dibujarRueda (g, zonaRueda.toFloat());

    dibujarExpediente (g, zonaInforme.toFloat(), proc.numeroEvidencia() > 0 ? T ("INFORME · EVIDENCIA #") + juce::String (proc.numeroEvidencia()).paddedLeft ('0', 2)
                                                                            : T ("INFORME"));

    auto pie = getLocalBounds().removeFromBottom (58).toFloat();
    dibujarBarra (g, pie, false);
}

void DetectiveEditor::dibujarEscena (juce::Graphics& g, juce::Rectangle<float> r)
{
    sombraSuave (g, r, 12.0f, 0.5f, 5.0f);
    g.setColour (juce::Colour (0xff101114));
    g.fillRect (r);
    // Luz fría de linterna sobre la escena
    charcoDeLuz (g, r, { r.getX() + r.getWidth() * 0.4f, r.getY() + r.getHeight() * 0.35f }, r.getWidth() * 0.6f,
                 luz::fria, 0.08f);

    const auto picos = proc.escena();
    const auto& v = proc.veredicto();
    if (proc.numeroEvidencia() == 0)
    {
        g.setColour (color::gris);
        g.setFont (maquina (14.0f));
        g.drawFittedText (T ("Escuchá la mezcla. Cuando algo suene raro, apretá ¡ALTO! (o la tecla M):\n"
                             "congelo los últimos 2 segundos y busco al culpable."),
                          r.reduced (40.0f).toNearestInt(), juce::Justification::centred, 3);
        return;
    }

    auto onda = r.reduced (26.0f);
    if (! picos.empty())
    {
        const float ancho = onda.getWidth() / (float) picos.size();
        float maximo = 1.0e-4f;
        for (auto p : picos) maximo = std::max (maximo, p);
        // Primero un halo tenue, después la onda: parece iluminada desde adentro.
        g.setColour (luz::fria.withAlpha (0.10f));
        for (size_t i = 0; i < picos.size(); ++i)
        {
            const float h = picos[i] / maximo * onda.getHeight() * 0.48f + 3.0f;
            g.fillRect (onda.getX() + (float) i * ancho - 1.5f, onda.getCentreY() - h, ancho + 3.0f, 2.0f * h);
        }
        juce::ColourGradient tono (color::tiza, 0.0f, onda.getY(), color::tiza.withAlpha (0.75f), 0.0f, onda.getCentreY(), true);
        g.setGradientFill (tono);
        for (size_t i = 0; i < picos.size(); ++i)
        {
            const float h = picos[i] / maximo * onda.getHeight() * 0.48f;
            g.fillRect (onda.getX() + (float) i * ancho, onda.getCentreY() - h, std::max (1.0f, ancho - 0.5f), 2.0f * h);
        }

        // "Pega en el limitador": los golpes que llegan arriba, en rojo, y la línea del pico.
        if (v.ok && v.sintoma == Sintoma::limitador)
        {
            const float umbral = maximo * 0.79f; // 2 dB debajo del pico
            const float yPico = onda.getCentreY() - onda.getHeight() * 0.48f;
            for (size_t i = 0; i < picos.size(); ++i)
            {
                if (picos[i] < umbral)
                    continue;
                const float h = picos[i] / maximo * onda.getHeight() * 0.48f;
                const auto barra = juce::Rectangle<float> (onda.getX() + (float) i * ancho, onda.getCentreY() - h, std::max (1.0f, ancho - 0.5f), 2.0f * h);
                g.setColour (color::rojo.withAlpha (0.25f));
                g.fillRect (barra.expanded (2.0f, 0.0f));
                g.setColour (color::rojo.brighter (0.2f));
                g.fillRect (barra);
            }
            g.setColour (color::rojo.withAlpha (0.7f));
            const float guiones[] = { 6.0f, 4.0f };
            g.drawDashedLine ({ onda.getX(), yPico, onda.getRight(), yPico }, guiones, 2, 1.0f);
            g.drawDashedLine ({ onda.getX(), 2.0f * onda.getCentreY() - yPico, onda.getRight(), 2.0f * onda.getCentreY() - yPico }, guiones, 2, 1.0f);
            g.setFont (maquina (11.0f, true));
            g.drawText (juce::String (v.picoDb, 1).replaceCharacter ('.', ',').replace ("-", T ("−")) + " dBFS",
                        juce::Rectangle<float> (onda.getX() + 4.0f, yPico - 15.0f, 120.0f, 14.0f), juce::Justification::centredLeft);
        }
    }
    dibujarCinta (g, r, T ("ESCENA DEL CRIMEN · NO PASAR"), 16.0f);

    // Etiqueta de evidencia
    const auto etiqueta = T ("Evidencia #") + juce::String (proc.numeroEvidencia()).paddedLeft ('0', 2)
                        + (v.ok ? T (" · ") + formatoTiempoMs ((double) v.posFin / v.sampleRate) : juce::String());
    auto e = juce::Rectangle<float> (r.getRight() - 250.0f, r.getY() + 24.0f, 220.0f, 24.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRect (e.translated (0.0f, 3.0f).expanded (1.0f));
    g.setColour (juce::Colours::white);
    g.fillRect (e);
    sombrear (g, e, 0.0f, 0.7f);
    g.setColour (color::tinta);
    g.setFont (maquina (12.0f, true));
    g.drawText (etiqueta, e, juce::Justification::centred);
}

void DetectiveEditor::dibujarForense (juce::Graphics& g, juce::Rectangle<float> r)
{
    sombraSuave (g, r, 12.0f, 0.5f, 5.0f);
    g.setColour (juce::Colour (0xff0c1a14));
    g.fillRect (r);
    // Pantalla de fósforo: brilla en el centro, se apaga en los bordes, con líneas de barrido
    charcoDeLuz (g, r, r.getCentre(), r.getWidth() * 0.6f, color::verde, 0.10f);
    g.setColour (juce::Colours::black.withAlpha (0.16f));
    for (float y = r.getY() + 1.0f; y < r.getBottom(); y += 3.0f)
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
    g.setColour (color::verde.withAlpha (0.25f));
    g.drawRect (r, 1.0f);

    g.setColour (color::verde.withAlpha (0.8f));
    g.setFont (maquina (11.0f, true));
    g.drawText (T ("ANÁLISIS FORENSE"), r.reduced (8.0f, 4.0f).removeFromTop (14.0f), juce::Justification::centredLeft);

    const auto& v = proc.veredicto();
    if (! v.ok || v.espectroDb.empty())
        return;

    const float fScan = fase (0.0f, kScanFin);
    const float fZoom = fase (kScanFin, kEnhanceFin);
    auto area = r.reduced (10.0f).withTrimmedTop (14.0f);

    // Rango visible: de todo el espectro (20 Hz–20 kHz) al zoom "ENHANCE" sobre la banda.
    const float lo0 = std::log10 (20.0f), hi0 = std::log10 ((float) std::min (20000.0, v.sampleRate * 0.45));
    // "Pega en el limitador" no es de una banda: se ve el espectro entero, sin zoom.
    const bool sinBanda = v.sintoma == Sintoma::limitador;
    const float bandaLo = sinBanda ? lo0 : std::log10 (std::max (20.0f, v.info.loHz / 1.6f));
    const float bandaHi = sinBanda ? hi0 : std::log10 (std::min (std::pow (10.0f, hi0), v.info.hiHz * 1.6f));
    const float suave = fZoom * fZoom * (3.0f - 2.0f * fZoom);
    const float lo = juce::jmap (suave, lo0, bandaLo), hi = juce::jmap (suave, hi0, bandaHi);

    auto xDe = [&] (float hz) { return juce::jmap ((std::log10 (hz) - lo) / (hi - lo), area.getX(), area.getRight()); };

    float maxDb = -200.0f;
    for (auto d : v.espectroDb) maxDb = std::max (maxDb, d);
    auto yDe = [&] (float db) { return juce::jmap (juce::jlimit (-70.0f, 0.0f, db - maxDb), -70.0f, 0.0f, area.getBottom(), area.getY() + 4.0f); };

    // Banda del síntoma
    if (! sinBanda)
    {
        g.setColour (color::rojo.withAlpha (0.18f + 0.2f * suave));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (std::max (area.getX(), xDe (v.info.loHz)), area.getY(),
                                                                 std::min (area.getRight(), xDe (v.info.hiHz)), area.getBottom()));
    }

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
    // Fósforo: trazos anchos y tenues debajo del trazo fino
    g.setColour (color::verde.withAlpha (0.08f));
    g.strokePath (p, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (color::verde.withAlpha (0.18f));
    g.strokePath (p, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (color::verde.brighter (0.35f));
    g.strokePath (p, juce::PathStrokeType (1.4f));

    // "Se cae en mono": el mismo master sumado a mono, en rojo. Donde se separa de
    // la curva verde es lo que se pierde.
    if (! v.espectroMonoDb.empty())
    {
        juce::Path pm;
        bool primeroMono = true;
        for (int k = 1; k < (int) v.espectroMonoDb.size(); ++k)
        {
            const float hz = (float) (k * v.sampleRate / bus::kTamFft);
            const float x = xDe (hz);
            if (x < area.getX() - 2 || x > area.getRight() + 2 || x > limiteScan)
                continue;
            const float y = yDe (v.espectroMonoDb[(size_t) k]);
            if (primeroMono) { pm.startNewSubPath (x, y); primeroMono = false; }
            else pm.lineTo (x, y);
        }
        g.setColour (color::rojo.withAlpha (0.15f));
        g.strokePath (pm, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (color::rojo.brighter (0.3f));
        g.strokePath (pm, juce::PathStrokeType (1.2f));
        if (fZoom >= 1.0f)
        {
            g.setFont (maquina (11.0f, true));
            g.setColour (color::verde.brighter (0.35f));
            g.drawText (T ("ESTÉREO"), area.reduced (6.0f).withTrimmedTop (18.0f), juce::Justification::topRight);
            g.setColour (color::rojo.brighter (0.3f));
            g.drawText (T ("MONO"), area.reduced (6.0f).withTrimmedTop (32.0f), juce::Justification::topRight);
        }
    }

    if (fScan < 1.0f)
    {
        g.setColour (color::verde.withAlpha (0.9f));
        g.drawVerticalLine ((int) limiteScan, area.getY(), area.getBottom());
    }
    else if (! sinBanda && fZoom > 0.0f && fZoom < 1.0f)
    {
        g.setFont (maquina (18.0f, true));
        textoConHalo (g, "ENHANCE", area, juce::Justification::centred, color::verde.brighter (0.3f), 0.2f);
    }
    if (fZoom >= 1.0f)
    {
        g.setColour (color::tiza);
        g.setFont (maquina (12.0f, true));
        g.drawText (v.info.nombre.toUpperCase(), area.reduced (6.0f), juce::Justification::topRight);
    }
}

void DetectiveEditor::dibujarRueda (juce::Graphics& g, juce::Rectangle<float> r)
{
    // Pared de alturas, en penumbra
    sombraSuave (g, r, 12.0f, 0.5f, 5.0f);
    g.setGradientFill (juce::ColourGradient (color::pared.darker (0.25f), 0.0f, r.getY(),
                                             color::pared.darker (0.05f), 0.0f, r.getBottom(), false));
    g.fillRect (r);
    g.setColour (color::tiza.withAlpha (0.12f));
    g.setFont (maquina (10.0f));
    for (int i = 0; i <= 6; ++i)
    {
        const float y = r.getBottom() - 30.0f - (float) i * (r.getHeight() - 50.0f) / 6.0f;
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.drawText (juce::String (150 + i * 10), juce::Rectangle<float> (r.getX() + 4.0f, y - 12.0f, 30.0f, 12.0f), juce::Justification::left);
    }
    g.setColour (color::tiza.withAlpha (0.5f));
    g.setFont (maquina (11.0f, true));
    g.drawText (T ("RUEDA DE RECONOCIMIENTO"), r.reduced (8.0f, 4.0f).removeFromTop (14.0f), juce::Justification::centredLeft);

    const auto& v = proc.veredicto();
    if (! v.ok || v.sospechosos.empty())
        return;

    const float fRueda = fase (kEnhanceFin, kRuedaFin);
    const float fSello = fase (kRuedaFin, kSelloFin);
    const int n = std::min (8, (int) v.sospechosos.size());
    const float ancho = (r.getWidth() - 40.0f) / (float) n;

    for (int i = 0; i < n; ++i)
    {
        const auto& s = v.sospechosos[(size_t) i];
        const bool culpable = s.papel == Papel::culpable;
        const bool coartada = s.papel == Papel::coartada;
        const float aparece = juce::jlimit (0.0f, 1.0f, fRueda * (float) n - (float) i);
        if (aparece <= 0.0f)
            continue;

        auto celda = juce::Rectangle<float> (r.getX() + 20.0f + ancho * (float) i, r.getY() + 20.0f, ancho, r.getHeight() - 30.0f).reduced (6.0f, 0.0f);
        const float paso = culpable ? 16.0f * fSello : 0.0f; // el culpable da un paso al frente
        auto figura = celda.withTrimmedTop (34.0f - paso).withTrimmedBottom (40.0f - paso).withSizeKeepingCentre (std::min (70.0f, celda.getWidth() * 0.7f), celda.getHeight() - 74.0f);

        // Cono de luz desde el techo: el culpable queda bajo el foco más fuerte.
        {
            const float fuerza = (coartada ? 0.35f : culpable ? 0.6f + 0.6f * fSello : 0.6f) * aparece;
            const float arriba = r.getY() + 2.0f;
            const float piso = celda.getBottom() - 18.0f;
            const float anchoArriba = 14.0f, anchoAbajo = celda.getWidth() * 0.95f;
            juce::Path cono;
            cono.startNewSubPath (celda.getCentreX() - anchoArriba * 0.5f, arriba);
            cono.lineTo (celda.getCentreX() + anchoArriba * 0.5f, arriba);
            cono.lineTo (celda.getCentreX() + anchoAbajo * 0.5f, piso);
            cono.lineTo (celda.getCentreX() - anchoAbajo * 0.5f, piso);
            cono.closeSubPath();
            g.setGradientFill (juce::ColourGradient (luz::calida.withAlpha (0.20f * fuerza), celda.getCentreX(), arriba,
                                                     luz::calida.withAlpha (0.03f * fuerza), celda.getCentreX(), piso, false));
            g.fillPath (cono);
            // Charco en el piso
            auto charco = juce::Rectangle<float> (anchoAbajo, 22.0f).withCentre ({ celda.getCentreX(), piso });
            g.setGradientFill (juce::ColourGradient (luz::calida.withAlpha (0.22f * fuerza), charco.getCentre(),
                                                     luz::calida.withAlpha (0.0f), { charco.getRight(), charco.getCentreY() }, true));
            g.fillEllipse (charco);
            // Lamparita
            g.setColour (luz::calida.withAlpha (0.8f * fuerza));
            g.fillRoundedRectangle (juce::Rectangle<float> (anchoArriba + 6.0f, 4.0f).withCentre ({ celda.getCentreX(), arriba + 1.0f }), 2.0f);
        }

        const auto col = coartada ? color::gris.withAlpha (0.35f)
                       : culpable ? color::tiza
                                  : color::tiza.withAlpha (0.65f);
        const float cabeza = figura.getWidth() * 0.42f;
        // Iluminada desde arriba: hombros claros, piernas en sombra
        g.setGradientFill (juce::ColourGradient (col.withMultipliedAlpha (aparece), 0.0f, figura.getY(),
                                                 col.darker (0.55f).withMultipliedAlpha (aparece), 0.0f, figura.getBottom(), false));
        g.fillEllipse (figura.getCentreX() - cabeza / 2, figura.getY(), cabeza, cabeza);
        g.fillRoundedRectangle (figura.withTrimmedTop (cabeza + 4.0f), 10.0f);

        // Cartel con nombre y porcentaje
        auto cartel = juce::Rectangle<float> (celda.getX(), figura.getBottom() - 34.0f, celda.getWidth(), 30.0f).reduced (2.0f, 0.0f);
        g.setColour (juce::Colours::black.withAlpha (0.85f * aparece));
        g.fillRect (cartel);
        g.setColour (juce::Colours::white.withAlpha (aparece));
        g.setFont (maquina (11.0f, true));
        g.drawFittedText (nombreCorto (s), cartel.removeFromTop (15.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
        g.setFont (maquina (11.0f));
        g.drawText (coartada ? T ("coartada") : juce::String (juce::roundToInt (s.porcentaje)) + "%", cartel, juce::Justification::centred);

        // Huella
        g.setColour (color::tiza.withAlpha (0.6f * aparece));
        g.setFont (maquina (10.0f));
        g.drawText (T ("Coincidencia: ") + juce::String (juce::roundToInt (s.coincidencia * 100.0f)) + "%",
                    juce::Rectangle<float> (celda.getX(), celda.getBottom() - 16.0f, celda.getWidth(), 14.0f), juce::Justification::centred);

        // Sellos
        if (fSello > 0.0f)
        {
            auto zona = juce::Rectangle<float> (celda.getWidth() * 0.95f, 30.0f).withCentre ({ celda.getCentreX(), figura.getCentreY() });
            if (culpable)
                dibujarSello (g, zona.expanded (6.0f, 6.0f), T ("CULPABLE ") + juce::String (juce::roundToInt (s.porcentaje)) + "%", color::rojo, -0.2f, 0.95f * fSello);
            else if (s.papel == Papel::complice)
                dibujarSello (g, zona, T ("CÓMPLICE"), color::cinta, -0.12f, 0.8f * fSello);
            else if (coartada)
                dibujarSello (g, zona, T ("COARTADA"), color::verde, 0.1f, 0.7f * fSello);
            else if (s.papel == Papel::cancela)
                dibujarSello (g, zona, T ("SE CANCELA"), juce::Colour (0xff5d8fd6), 0.08f, 0.75f * fSello);
            else if (s.papel == Papel::victima)
                dibujarSello (g, zona, T ("VÍCTIMA"), juce::Colour (0xff5d8fd6), 0.0f, 0.75f * fSello);
        }
    }
}

void DetectiveEditor::resized()
{
    auto r = getLocalBounds();
    auto cab = r.removeFromTop (60).reduced (14, 15);
    sobrio.setBounds (cab.removeFromRight (120));
    cab.removeFromRight (8);
    genero.setBounds (cab.removeFromRight (210));

    auto pie = r.removeFromBottom (58).reduced (14, 12);
    ejecutar.setBounds (pie.removeFromLeft (230));
    deshacer.setBounds (pie.removeFromRight (120));
    pie.removeFromRight (10);
    apelarDespues.setBounds (pie.removeFromRight (110));
    apelarAntes.setBounds (pie.removeFromRight (150));

    r.reduce (14, 10);
    auto fila = r.removeFromTop (38);
    alto.setBounds (fila.removeFromLeft (400));
    fila.removeFromLeft (12);
    sintoma.setBounds (fila.withSizeKeepingCentre (fila.getWidth(), 28));
    r.removeFromTop (10);

    auto arriba = r.removeFromTop (juce::jmax (150, r.getHeight() * 32 / 100));
    zonaEscena = arriba.removeFromLeft (arriba.getWidth() * 55 / 100);
    arriba.removeFromLeft (10);
    zonaForense = arriba;
    r.removeFromTop (10);
    zonaInforme = r.removeFromRight (360);
    r.removeFromRight (10);
    zonaRueda = r;
    informe.setBounds (zonaInforme.reduced (16).withTrimmedTop (24));
}

} // namespace culpable
