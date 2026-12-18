#include "DetectiveEditor.h"

namespace culpable
{

using namespace estilo;

namespace
{
// Animación del veredicto (segundos desde que aparece)
constexpr float kRuedaFin = 0.8f, kSelloFin = 1.2f;
constexpr int kCabecera = 52;
constexpr int kMargen = 16;

juce::String nombreCorto (const Sospechoso& s)
{
    return s.meta.nombre.isNotEmpty() ? s.meta.nombre : T ("Testigo #") + juce::String (s.lugar + 1);
}

juce::Colour colorPapel (Papel p)
{
    switch (p)
    {
        case Papel::culpable: return color::rojo;
        case Papel::complice: return color::cinta;
        case Papel::cancela:
        case Papel::victima:  return juce::Colour (0xff5f9fd6);
        case Papel::coartada: return color::verde;
        case Papel::inocente: break;
    }
    return color::tinta;
}

juce::String subtitulo (const Sospechoso& s)
{
    if (s.meta.rol == bus::rolVictima)
        return T ("VOZ PRINCIPAL");
    juce::String t;
    if (s.meta.posicion == bus::posBus) t = T ("BUS");
    else if (s.meta.posicion == bus::posRetorno) t = T ("RETORNO");
    else t = T ("PISTA");
    if (s.meta.tipo > bus::tipoOtro)
        t << T (" · ") << bus::nombreTipoCanal (s.meta.tipo).toUpperCase();
    return t;
}
} // namespace

DetectiveEditor::DetectiveEditor (DetectiveProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&laf);
    setWantsKeyboardFocus (true);

    analizar.setTooltip (T ("Apretá, dale play y dejá sonar: el ranking se arma mientras escucha. Volvé a apretar para el veredicto.\n"
                            "También con la tecla M o Enter, o mapeando el parámetro \"Analizar\" a una tecla o nota MIDI en tu DAW."));
    analizar.onClick = [this] { proc.alternarAnalisis(); };
    addAndMakeVisible (analizar);

    sintoma.addItem (T ("Síntoma: lo detecta solo"), 1);
    for (int i = 0; i < (int) Sintoma::cantidad; ++i)
        sintoma.addItem (infoSintoma ((Sintoma) i).nombre, i + 2);
    sintoma.setSelectedId (proc.sintoma + 2, juce::dontSendNotification);
    sintoma.onChange = [this] { proc.sintoma = sintoma.getSelectedId() - 2; sincronizar(); };
    sintoma.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (sintoma);

    for (int i = 0; i < 6; ++i)
        genero.addItem (T ("Código penal: ") + nombreGenero (i), i + 1);
    genero.setSelectedId (proc.genero + 1, juce::dontSendNotification);
    genero.onChange = [this] { proc.genero = genero.getSelectedId() - 1; };
    genero.setTooltip (T ("El código penal del master manda: todas las Víctimas de la sesión lo siguen"));
    addAndMakeVisible (genero);

    sobrio.setToggleState (proc.sobrio, juce::dontSendNotification);
    sobrio.setTooltip (T ("Modo sobrio: sin animaciones, para sesiones largas"));
    sobrio.onClick = [this] { proc.sobrio = sobrio.getToggleState(); informe.setSobrio (proc.sobrio); sincronizar(); };
    addAndMakeVisible (sobrio);

    informe.setSobrio (proc.sobrio);
    informe.setAlto (12.5f);
    informe.setColorTinta (color::tinta);
    addAndMakeVisible (informe);

    ejecutar.setColour (juce::TextButton::buttonColourId, color::rojo);
    ejecutar.setColour (juce::TextButton::textColourOffId, color::tiza);
    ejecutar.setTooltip (T ("Aplica cada sentencia en el Testigo de esa pista o bus, y el EQ de la voz en la Víctima"));
    ejecutar.onClick = [this] { proc.ejecutarSentencia(); };
    apelarAntes.setClickingTogglesState (true);
    apelarDespues.setClickingTogglesState (true);
    apelarAntes.setRadioGroupId (5);
    apelarDespues.setRadioGroupId (5);
    apelarAntes.setTooltip (T ("Apelar: escuchar cómo estaba, con el mismo volumen (aproximado)"));
    apelarAntes.onClick = [this] { if (apelarAntes.getToggleState()) proc.apelar (true); };
    apelarDespues.onClick = [this] { if (apelarDespues.getToggleState()) proc.apelar (false); };
    deshacer.onClick = [this] { proc.deshacer(); };
    for (auto* b : { &ejecutar, &apelarAntes, &apelarDespues, &deshacer })
        addAndMakeVisible (*b);

    proc.addChangeListener (this);
    setResizable (true, true);
    setResizeLimits (900, 600, 1800, 1200);
    setSize (1040, 660);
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
        mostrado.clear();
        informe.escribir ({});
    }
    sincronizar();
}

void DetectiveEditor::sincronizar()
{
    const auto& v = proc.veredicto();
    const bool hay = v.ok && proc.numeroEvidencia() > 0 && ! proc.analizando();
    bool haySentencias = false;
    for (auto& s : v.sospechosos)
        haySentencias = haySentencias || s.datos.activa || s.eq.activa;

    analizar.setEncendido (proc.analizando(), ! proc.sobrio);
    analizar.setTextos (proc.analizando() ? T ("TERMINAR") : T ("ANALIZAR"),
                        proc.analizando() ? T ("escuchando") : (proc.numeroEvidencia() > 0 ? T ("de nuevo") : T ("y dale play")));

    ejecutar.setEnabled (hay && haySentencias);
    ejecutar.setButtonText (proc.sentenciaEjecutada() ? T ("Sentencia en ejecución") : T ("Ejecutar sentencia"));
    apelarAntes.setEnabled (proc.sentenciaEjecutada());
    apelarDespues.setEnabled (proc.sentenciaEjecutada());
    deshacer.setEnabled (proc.sentenciaEjecutada());
    apelarAntes.setToggleState (proc.escuchandoAntes(), juce::dontSendNotification);
    apelarDespues.setToggleState (! proc.escuchandoAntes(), juce::dontSendNotification);
    apelarAntes.setButtonText (proc.escuchandoAntes() ? T ("Antes (") + textoDb (proc.compensacionAntesDb()) + ")" : T ("Antes"));

    // Informe: mientras escucha, una indicación fija; al terminar, el veredicto a máquina.
    if (proc.analizando())
    {
        juce::String t = T ("ESCUCHANDO.\nDale play y dejá sonar la parte que molesta, o el tema entero. "
                            "El ranking se va armando mientras suena.\n\nCuando quieras el veredicto, apretá TERMINAR.");
        if (v.ok && ! v.dentroDeBus.isEmpty())
            t << T ("\n\nNo cuento aparte ") << v.dentroDeBus.joinIntoString (", ") << T (": ya entran por su bus.");
        informe.escribir (t);
    }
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
    bool repintar = n != testigos;
    testigos = n;

    // Las perillas se acercan de a poco al porcentaje real.
    const auto& v = proc.veredicto();
    if (v.ok)
        for (auto& s : v.sospechosos)
        {
            auto& m = mostrado[s.lugar];
            const float objetivo = s.porcentaje;
            const float nuevo = proc.sobrio ? objetivo : m + (objetivo - m) * 0.18f;
            repintar = repintar || std::abs (nuevo - m) > 0.05f;
            m = std::abs (nuevo - objetivo) < 0.05f ? objetivo : nuevo;
        }

    if (proc.numeroEvidencia() > 0 && fase (kSelloFin, kSelloFin + 0.01f) < 1.0f)
        repintar = true;
    if (proc.analizando())
        repintar = true; // reloj

    if (! proc.analizando() && proc.numeroEvidencia() > 0 && fase (kRuedaFin, kRuedaFin + 0.01f) >= 1.0f)
    {
        juce::String t = v.ok ? v.informe : v.error;
        if (v.ok)
        {
            t = T ("VEREDICTO · ") + formatoTiempo (v.segundosEscuchados) + T (" escuchados\n\n") + t;
            juce::StringArray sentencias;
            for (auto& s : v.sospechosos)
                if (s.sentencia.isNotEmpty())
                    sentencias.add (T ("  · ") + s.sentencia);
            if (! sentencias.isEmpty())
                t << T ("\n\nSENTENCIA SUGERIDA:\n") << sentencias.joinIntoString ("\n");
        }
        informe.escribir (t);
    }
    if (repintar)
        repaint();
}

bool DetectiveEditor::keyPressed (const juce::KeyPress& k)
{
    if (k.getTextCharacter() == 'm' || k.getTextCharacter() == 'M' || k == juce::KeyPress::returnKey)
    {
        proc.alternarAnalisis();
        return true;
    }
    return false;
}

// ----------------------------------------------------------------------------
void DetectiveEditor::paint (juce::Graphics& g)
{
    g.fillAll (color::fondo);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.035f), (float) getWidth() * 0.5f, (float) kCabecera,
                                             juce::Colours::transparentWhite, (float) getWidth() * 0.5f, (float) getHeight() * 0.8f, true));
    g.fillRect (getLocalBounds().withTrimmedTop (kCabecera));

    // Cabecera
    auto cab = getLocalBounds().removeFromTop (kCabecera).toFloat();
    g.setColour (color::pared);
    g.fillRect (cab);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawHorizontalLine (kCabecera - 1, 0.0f, (float) getWidth());
    auto marca = cab.reduced ((float) kMargen + 2.0f, 0.0f);
    g.setColour (color::rojo);
    g.setFont (titulo (22.0f).withExtraKerningFactor (0.08f));
    g.drawText ("CULPABLE", marca.removeFromLeft (140.0f), juce::Justification::centredLeft);
    g.setColour (color::manilaOscuro);
    g.fillRect (marca.removeFromLeft (1.0f).reduced (0.0f, 17.0f));
    marca.removeFromLeft (12.0f);
    g.setColour (color::tinta);
    g.setFont (rotulo (12.0f));
    g.drawText (T ("DETECTIVE"), marca.removeFromLeft (100.0f), juce::Justification::centredLeft);

    // Pantalla de arriba
    dibujarPantalla (g, zonaPantalla.toFloat(), proc.analizando() ? color::rojo : juce::Colours::transparentBlack);
    dibujarRotuloVertical (g, zonaPantalla.toFloat().removeFromLeft (26.0f), T ("ESCENA"));
    dibujarRotuloVertical (g, zonaPantalla.toFloat().removeFromRight (26.0f), T ("FORENSE"));
    dibujarEscena (g, zonaEscena.toFloat());
    dibujarForense (g, zonaForense.toFloat());

    // Lecturas a los costados del botón
    {
        auto c = zonaCentro.toFloat();
        const auto boton = analizar.getBounds().toFloat().reduced (22.0f); // el aro visible, sin el margen del halo
        auto izq = juce::Rectangle<float> (c.getX(), boton.getCentreY() - 30.0f, boton.getX() - c.getX(), 60.0f);
        auto der = juce::Rectangle<float> (boton.getRight(), boton.getCentreY() - 30.0f, c.getRight() - boton.getRight(), 60.0f);
        const auto& v = proc.veredicto();
        const double seg = proc.analizando() ? proc.segundosAnalizados() : v.segundosEscuchados;
        dibujarLectura (g, izq, formatoTiempo (seg), T ("ESCUCHADO"));
        dibujarLectura (g, der, juce::String (testigos), testigos == 1 ? T ("TESTIGO") : T ("TESTIGOS"));
    }

    // Chasis de abajo
    dibujarChasis (g, zonaChasis.toFloat());
    dibujarModulo (g, zonaRueda.toFloat());
    dibujarModulo (g, zonaInforme.toFloat());
    dibujarRotuloVertical (g, zonaRueda.toFloat().removeFromLeft (26.0f), T ("RUEDA"));
    dibujarRotuloVertical (g, zonaInforme.toFloat().removeFromLeft (26.0f), T ("INFORME"));
    dibujarRueda (g, zonaRueda.toFloat().withTrimmedLeft (26.0f));

    g.setColour (color::gris);
    g.setFont (rotulo (10.0f));
    g.drawText (T ("APELAR"), juce::Rectangle<float> ((float) apelarAntes.getX() - 64.0f, (float) apelarAntes.getY(), 56.0f, (float) apelarAntes.getHeight()),
                juce::Justification::centredRight);
}

void DetectiveEditor::dibujarLectura (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& valor, const juce::String& nombre)
{
    g.setColour (proc.analizando() ? color::rojo.brighter (0.25f) : color::tiza);
    g.setFont (maquina (20.0f, true));
    g.drawText (valor, r.removeFromTop (30.0f), juce::Justification::centred);
    g.setColour (color::gris);
    g.setFont (rotulo (9.5f));
    g.drawText (nombre, r.removeFromTop (16.0f), juce::Justification::centred);
}

void DetectiveEditor::dibujarEscena (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto picos = proc.escena();
    const auto& v = proc.veredicto();
    if (picos.empty())
    {
        g.setColour (color::gris);
        g.setFont (maquina (12.5f));
        g.drawFittedText (proc.analizando()
                              ? T ("Esperando que suene el master...")
                              : T ("Apretá ANALIZAR, dale play y dejá sonar.\nMientras suena, busco al culpable."),
                          r.reduced (16.0f).toNearestInt(), juce::Justification::centred, 3);
        return;
    }

    auto onda = r.reduced (8.0f, 26.0f);
    float maximo = 1.0e-6f;
    for (auto p : picos) maximo = std::max (maximo, p);
    const float ancho = onda.getWidth() / (float) picos.size();
    for (size_t i = 0; i < picos.size(); ++i)
    {
        const float nivel = juce::jlimit (0.0f, 1.0f, 1.0f + aDb (picos[i] / maximo) / 40.0f); // 40 dB de rango
        const float h = std::max (1.0f, nivel * onda.getHeight() * 0.5f);
        const bool reciente = proc.analizando() && i + 8 >= picos.size();
        g.setColour (reciente ? color::rojo : color::tinta.withAlpha (0.55f));
        g.fillRect (onda.getX() + (float) i * ancho, onda.getCentreY() - h, std::max (1.0f, ancho - 0.6f), 2.0f * h);
    }

    // Etiqueta de evidencia
    auto e = juce::Rectangle<float> (r.getX() + 8.0f, r.getY() + 2.0f, r.getWidth() - 16.0f, 18.0f);
    g.setColour (color::gris);
    g.setFont (rotulo (10.0f));
    g.drawText (T ("EVIDENCIA #") + juce::String (proc.numeroEvidencia()).paddedLeft ('0', 2), e, juce::Justification::centredLeft);
    if (v.ok && v.sintomaAutomatico && ! proc.analizando())
        g.drawText (T ("SÍNTOMA DETECTADO SOLO"), e, juce::Justification::centredRight);
}

void DetectiveEditor::dibujarForense (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& v = proc.veredicto();
    if (! v.ok || v.espectroDb.empty())
    {
        g.setColour (color::gris.withAlpha (0.6f));
        g.setFont (rotulo (10.0f));
        g.drawText (T ("ESPECTRO DEL MASTER"), r, juce::Justification::centred);
        return;
    }

    auto area = r.reduced (6.0f, 26.0f);
    const float lo = std::log10 (30.0f), hi = std::log10 ((float) std::min (18000.0, v.sampleRate * 0.45));
    auto xDe = [&] (float hz) { return juce::jmap ((std::log10 (std::max (1.0f, hz)) - lo) / (hi - lo), area.getX(), area.getRight()); };
    float maxDb = -200.0f;
    for (auto d : v.espectroDb) maxDb = std::max (maxDb, d);
    auto yDe = [&] (float db) { return juce::jmap (juce::jlimit (-70.0f, 0.0f, db - maxDb), -70.0f, 0.0f, area.getBottom(), area.getY() + 4.0f); };

    // Grilla de frecuencias
    g.setFont (maquina (9.0f));
    for (float hz : { 100.0f, 1000.0f, 10000.0f })
    {
        const float x = xDe (hz);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
        g.setColour (color::gris.withAlpha (0.7f));
        g.drawText (hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "k" : juce::String ((int) hz),
                    juce::Rectangle<float> (x - 20.0f, area.getBottom() + 4.0f, 40.0f, 12.0f), juce::Justification::centred);
    }

    // Banda del síntoma
    auto banda = juce::Rectangle<float>::leftTopRightBottom (std::max (area.getX(), xDe (v.info.loHz)), area.getY(),
                                                             std::min (area.getRight(), xDe (v.info.hiHz)), area.getBottom());
    g.setGradientFill (juce::ColourGradient (color::rojo.withAlpha (0.28f), 0.0f, banda.getY(), color::rojo.withAlpha (0.04f), 0.0f, banda.getBottom(), false));
    g.fillRect (banda);

    juce::Path p;
    bool primero = true;
    for (int k = 1; k < (int) v.espectroDb.size(); ++k)
    {
        const float hz = (float) (k * v.sampleRate / bus::kTamFft);
        const float x = xDe (hz);
        if (x < area.getX() || x > area.getRight())
            continue;
        const float y = yDe (v.espectroDb[(size_t) k]);
        if (primero) { p.startNewSubPath (x, y); primero = false; }
        else p.lineTo (x, y);
    }
    g.setColour (color::tiza.withAlpha (0.15f));
    g.strokePath (p, juce::PathStrokeType (4.0f));
    g.setColour (color::tiza.withAlpha (0.85f));
    g.strokePath (p, juce::PathStrokeType (1.2f));

    g.setColour (color::rojo.brighter (0.2f));
    g.setFont (rotulo (11.0f));
    g.drawText (v.info.nombre.toUpperCase(), juce::Rectangle<float> (r.getX() + 8.0f, r.getY() + 2.0f, r.getWidth() - 16.0f, 18.0f),
                juce::Justification::centredRight);
}

void DetectiveEditor::dibujarRueda (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& v = proc.veredicto();
    const double ahora = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    const bool animar = ! proc.sobrio;
    const auto fosforo = juce::Colour (0xff4fe08a);

    // Pared de la rueda de reconocimiento: líneas de altura.
    {
        g.saveState();
        g.reduceClipRegion (r.toNearestInt());
        g.setFont (maquina (9.0f));
        for (int i = 0; i <= 7; ++i)
        {
            const float y = r.getBottom() - 64.0f - (float) i * (r.getHeight() - 84.0f) / 7.0f;
            g.setColour (juce::Colours::white.withAlpha (i % 2 == 0 ? 0.07f : 0.035f));
            g.drawHorizontalLine ((int) y, r.getX() + 6.0f, r.getRight() - 6.0f);
            g.setColour (color::gris.withAlpha (0.45f));
            g.drawText (juce::String (150 + i * 10), juce::Rectangle<float> (r.getRight() - 30.0f, y - 11.0f, 26.0f, 10.0f), juce::Justification::right);
        }
        g.restoreState();
    }

    if (! v.ok || v.sospechosos.empty())
    {
        g.setColour (color::gris);
        g.setFont (maquina (12.0f));
        g.drawFittedText (proc.analizando() ? T ("Los sospechosos aparecen cuando suene la mezcla.")
                                            : (v.error.isNotEmpty() && proc.numeroEvidencia() > 0 ? v.error : T ("Todavía no hay sospechosos.")),
                          r.reduced (20.0f).toNearestInt(), juce::Justification::centred, 3);
        return;
    }

    const float fRueda = fase (0.0f, kRuedaFin);
    const float fSello = proc.analizando() ? 0.0f : fase (kRuedaFin, kSelloFin);
    const int n = std::min (6, (int) v.sospechosos.size());
    const float ancho = (r.getWidth() - 40.0f) / (float) std::max (n, 3);
    juce::Random azar ((juce::int64) (ahora * 12.0)); // cambia 12 veces por segundo
    const juce::String glifos = T ("0123456789ABCDEFアイウエオカキクケコサシスセソ#%$&");

    for (int i = 0; i < n; ++i)
    {
        const auto& s = v.sospechosos[(size_t) i];
        const float aparece = juce::jlimit (0.0f, 1.0f, fRueda * (float) n - (float) i);
        if (aparece <= 0.0f)
            continue;

        const bool apagado = s.papel == Papel::coartada || s.papel == Papel::inocente;
        const auto col = s.papel == Papel::culpable ? color::rojo : apagado ? color::gris : s.papel == Papel::complice ? color::cinta : colorPapel (s.papel);
        const auto it = mostrado.find (s.lugar);
        const float pct = it != mostrado.end() ? it->second : s.porcentaje;
        const bool decodificando = animar && (std::abs (pct - s.porcentaje) > 0.4f || aparece < 1.0f);

        auto celda = juce::Rectangle<float> (r.getX() + 12.0f + ancho * (float) i, r.getY() + 16.0f, ancho, r.getHeight() - 24.0f).reduced (8.0f, 0.0f);
        g.saveState();
        g.setOpacity (aparece);

        // --- Foto de prontuario -------------------------------------------------
        const float paso = s.papel == Papel::culpable ? 4.0f * fSello : 0.0f; // el culpable da un paso al frente
        auto foto = celda.withHeight (celda.getHeight() - 92.0f).withSizeKeepingCentre (std::min (celda.getWidth(), 130.0f), celda.getHeight() - 92.0f).translated (0.0f, -paso);
        g.setColour (juce::Colour (0xff050607));
        g.fillRect (foto);

        // Lluvia de caracteres mientras escucha
        if (proc.analizando() && animar)
        {
            g.saveState();
            g.reduceClipRegion (foto.toNearestInt());
            g.setFont (maquina (10.0f));
            const int columnas = (int) (foto.getWidth() / 10.0f);
            for (int c = 0; c < columnas; ++c)
            {
                const float velocidad = 40.0f + (float) ((c * 37 + i * 11) % 60);
                const float cabeza = std::fmod ((float) ahora * velocidad + (float) (c * 53 + i * 29), foto.getHeight() + 60.0f);
                for (int k = 0; k < 6; ++k)
                {
                    const float y = foto.getY() + cabeza - (float) k * 11.0f;
                    g.setColour (fosforo.withAlpha ((k == 0 ? 0.55f : 0.22f) * (1.0f - (float) k / 6.0f)));
                    g.drawText (juce::String::charToString (glifos[azar.nextInt (glifos.length())]),
                                juce::Rectangle<float> (foto.getX() + (float) c * 10.0f, y, 10.0f, 11.0f), juce::Justification::centred, false);
                }
            }
            g.restoreState();
        }

        // Silueta
        {
            auto sil = foto.reduced (foto.getWidth() * 0.2f, 0.0f).withTrimmedTop (foto.getHeight() * 0.14f);
            const float cab = sil.getWidth() * 0.52f;
            juce::Path p;
            p.addEllipse (sil.getCentreX() - cab * 0.5f, sil.getY(), cab, cab * 1.12f);
            p.addRoundedRectangle (sil.getX(), sil.getY() + cab * 1.2f, sil.getWidth(), sil.getHeight() - cab * 1.2f + 2.0f, sil.getWidth() * 0.3f);
            g.setColour ((apagado ? color::gris.withAlpha (0.25f) : col.withAlpha (0.18f)));
            g.fillPath (p);
            g.setColour ((apagado ? color::gris.withAlpha (0.4f) : col.withAlpha (0.7f)));
            g.strokePath (p, juce::PathStrokeType (1.0f));
        }

        // Línea de escaneo (forense)
        if (animar && (proc.analizando() || decodificando))
        {
            const float y = foto.getY() + std::fmod ((float) ahora * 60.0f + (float) i * 23.0f, foto.getHeight());
            g.setGradientFill (juce::ColourGradient (col.withAlpha (0.0f), 0.0f, y - 14.0f, col.withAlpha (0.35f), 0.0f, y, false));
            g.fillRect (juce::Rectangle<float> (foto.getX(), y - 14.0f, foto.getWidth(), 14.0f));
            g.setColour (col.withAlpha (0.8f));
            g.drawHorizontalLine ((int) y, foto.getX(), foto.getRight());
        }

        // Esquinas de mira
        {
            g.setColour (col.withAlpha (apagado ? 0.5f : 0.95f));
            const float l = 10.0f;
            auto f = foto.reduced (2.0f);
            const juce::Point<float> esq[4] = { f.getTopLeft(), f.getTopRight(), f.getBottomLeft(), f.getBottomRight() };
            for (int k = 0; k < 4; ++k)
            {
                const float dx = (k % 2 == 0) ? l : -l, dy = (k < 2) ? l : -l;
                g.drawLine (esq[k].x, esq[k].y, esq[k].x + dx, esq[k].y, 1.5f);
                g.drawLine (esq[k].x, esq[k].y, esq[k].x, esq[k].y + dy, 1.5f);
            }
            g.setFont (maquina (9.0f));
            g.drawText ("ID-" + juce::String (s.lugar + 1).paddedLeft ('0', 3), f.reduced (5.0f, 3.0f), juce::Justification::topLeft);
        }

        // Porcentaje: dígitos que se decodifican
        {
            juce::String num = s.papel == Papel::coartada ? T ("--") : juce::String (juce::roundToInt (pct));
            if (decodificando)
            {
                juce::String mezcla;
                for (int k = 0; k < num.length(); ++k)
                    mezcla << (azar.nextFloat() < 0.6f ? juce::String::charToString (glifos[azar.nextInt (10)]) : num.substring (k, k + 1));
                num = mezcla;
            }
            auto zona = foto.withTop (foto.getBottom() - 30.0f);
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillRect (zona);
            const auto cNum = apagado ? color::gris : (s.papel == Papel::culpable ? color::rojo.brighter (0.2f) : fosforo);
            g.setColour (cNum.withAlpha (0.25f));
            g.setFont (maquina (22.0f, true));
            g.drawText (num + "%", zona.translated (0.0f, 1.0f).expanded (1.0f, 0.0f), juce::Justification::centred, false);
            g.setColour (cNum);
            g.drawText (num + "%", zona, juce::Justification::centred, false);
        }

        // --- Barra de coincidencia por bloques --------------------------------------
        auto debajo = celda.withTop (foto.getBottom() + paso + 6.0f);
        {
            auto barra = debajo.removeFromTop (8.0f).withSizeKeepingCentre (foto.getWidth(), 8.0f);
            const int bloques = 16;
            const int llenos = juce::roundToInt (juce::jlimit (0.0f, 1.0f, std::abs (pct) / 100.0f) * bloques);
            const float w = barra.getWidth() / (float) bloques;
            for (int k = 0; k < bloques; ++k)
            {
                g.setColour (k < llenos ? (apagado ? color::gris : col) : juce::Colours::white.withAlpha (0.06f));
                g.fillRect (barra.getX() + (float) k * w, barra.getY(), w - 2.0f, barra.getHeight());
            }
        }

        // --- Cartel de detenido -----------------------------------------------------
        debajo.removeFromTop (6.0f);
        auto cartel = debajo.removeFromTop (46.0f).withSizeKeepingCentre (foto.getWidth() + 10.0f, 46.0f);
        g.setColour (juce::Colour (0xff0c0d0f));
        g.fillRect (cartel);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawRect (cartel, 1.0f);
        auto t = cartel.reduced (6.0f, 4.0f);
        g.setColour (color::tiza);
        g.setFont (maquina (11.5f, true));
        g.drawFittedText (nombreCorto (s).toUpperCase(), t.removeFromTop (14.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
        g.setColour (color::gris);
        g.setFont (maquina (9.0f));
        g.drawText (subtitulo (s), t.removeFromTop (12.0f), juce::Justification::centred, true);
        g.setColour (col);
        g.setFont (rotulo (9.5f));
        g.drawText (s.papel == Papel::complice ? T ("CÓMPLICE") : s.papel == Papel::victima ? T ("VÍCTIMA") : nombrePapel (s.papel).toUpperCase(),
                    t, juce::Justification::centred, true);

        g.restoreState();

        // Sello sobre la foto del culpable
        if (fSello > 0.0f && s.papel == Papel::culpable)
            dibujarSello (g, juce::Rectangle<float> (foto.getWidth() * 1.05f, 30.0f).withCentre (foto.getCentre().translated (0.0f, -6.0f)),
                          T ("CULPABLE"), color::rojo, -0.22f, 0.92f * fSello);
        else if (fSello > 0.0f && s.papel == Papel::complice)
            dibujarSello (g, juce::Rectangle<float> (foto.getWidth() * 0.95f, 26.0f).withCentre (foto.getCentre().translated (0.0f, -6.0f)),
                          T ("CÓMPLICE"), color::cinta, -0.12f, 0.8f * fSello);
    }
}

// ----------------------------------------------------------------------------
void DetectiveEditor::resized()
{
    auto r = getLocalBounds();
    auto cab = r.removeFromTop (kCabecera).reduced (kMargen, 0).withSizeKeepingCentre (getWidth() - 2 * kMargen, 30);
    sobrio.setBounds (cab.removeFromRight (90));
    cab.removeFromRight (12);
    genero.setBounds (cab.removeFromRight (210));

    r.reduce (kMargen, 0);
    r.removeFromTop (14);
    r.removeFromBottom (kMargen);

    zonaPantalla = r.removeFromTop (juce::jmax (240, r.getHeight() * 44 / 100));
    r.removeFromTop (14);
    zonaChasis = r;

    {
        auto p = zonaPantalla.reduced (30, 12);
        zonaCentro = p.withSizeKeepingCentre (std::min (400, p.getWidth() * 2 / 5), p.getHeight());
        zonaEscena = p.withRight (zonaCentro.getX() - 8);
        zonaForense = p.withLeft (zonaCentro.getRight() + 8);
        auto c = zonaCentro;
        auto abajo = c.removeFromBottom (34);
        sintoma.setBounds (abajo.withSizeKeepingCentre (std::min (220, abajo.getWidth()), 28));
        const int d = std::min (c.getHeight() + 30, 200); // incluye el margen del halo
        analizar.setBounds (c.withSizeKeepingCentre (d, d));
    }

    {
        auto ch = zonaChasis.reduced (14);
        zonaPie = ch.removeFromBottom (36);
        ch.removeFromBottom (12);
        zonaInforme = ch.removeFromRight (juce::jlimit (300, 420, ch.getWidth() * 38 / 100));
        ch.removeFromRight (12);
        zonaRueda = ch;
        informe.setBounds (zonaInforme.withTrimmedLeft (34).reduced (10, 14));

        auto pie = zonaPie;
        ejecutar.setBounds (pie.removeFromLeft (220));
        deshacer.setBounds (pie.removeFromRight (110));
        pie.removeFromRight (16);
        apelarDespues.setBounds (pie.removeFromRight (100));
        pie.removeFromRight (4);
        apelarAntes.setBounds (pie.removeFromRight (130));
    }
}

} // namespace culpable
