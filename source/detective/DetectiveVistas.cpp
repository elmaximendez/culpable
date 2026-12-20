#include "DetectiveVistas.h"

namespace culpable
{

using namespace estilo;

namespace
{
juce::Colour colorSintoma (Sintoma s)
{
    switch (s)
    {
        case Sintoma::barro:      return juce::Colour (0xffa0703c);
        case Sintoma::chillido:   return juce::Colour (0xffe0663a);
        case Sintoma::sibilancia: return juce::Colour (0xffd8c23a);
        case Sintoma::retumbe:    return juce::Colour (0xff7a4fb0);
        case Sintoma::caeEnMono:  return juce::Colour (0xff4f8fd0);
        case Sintoma::asfixia:    return juce::Colour (0xffc0392b);
        default: break;
    }
    return color::gris;
}

juce::String tramo (const Caso& c)
{
    return formatoTiempo (c.inicio) + T ("–") + formatoTiempo (c.fin);
}

void titulito (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t)
{
    g.setColour (color::tiza.withAlpha (0.55f));
    g.setFont (maquina (11.0f, true));
    g.drawText (t, r, juce::Justification::centredLeft);
}
} // namespace

// =============================================================================
// Patrulla → Expediente

VistaPatrulla::VistaPatrulla (DetectiveProcessor& p) : proc (p)
{
    patrullar.setToggleState (proc.patrulla().estaActiva(), juce::dontSendNotification);
    patrullar.setTooltip (T ("Mientras suena el tema, cada 2 segundos busco síntomas y anoto cada caso en el expediente"));
    patrullar.onClick = [this] { proc.patrulla().setActiva (patrullar.getToggleState()); };
    vaciar.onClick = [this] { proc.patrulla().borrarExpediente(); seleccionado = -1; refrescar(); };
    interrogar.setColour (juce::TextButton::buttonColourId, color::rojo);
    interrogar.setColour (juce::TextButton::textColourOffId, color::tiza);
    interrogar.setTooltip (T ("Lleva el caso a la sala de interrogatorio, para ver la rueda y ejecutar la sentencia"));
    interrogar.onClick = [this]
    {
        if (seleccionado >= 0 && seleccionado < (int) casos.size())
            proc.abrirCaso (casos[(size_t) seleccionado]);
    };
    for (auto* c : std::initializer_list<juce::Component*> { &patrullar, &vaciar, &interrogar, &detalle, &secciones })
        addAndMakeVisible (*c);
    detalle.setAlto (12.0f);
    secciones.setAlto (12.0f);
    refrescar();
    startTimerHz (4);
}

void VistaPatrulla::timerCallback()
{
    refrescar();
}

void VistaPatrulla::refrescar()
{
    auto nuevos = proc.patrulla().casos();
    bool cambio = nuevos.size() != casos.size();
    for (size_t i = 0; ! cambio && i < nuevos.size(); ++i)
        cambio = nuevos[i].cerrado != casos[i].cerrado || nuevos[i].fin != casos[i].fin || nuevos[i].culpable != casos[i].culpable;
    if (cambio)
    {
        casos = std::move (nuevos);
        if (seleccionado >= (int) casos.size())
            seleccionado = -1;
        repaint();
    }

    juce::String t;
    if (seleccionado >= 0)
    {
        const auto& c = casos[(size_t) seleccionado];
        t << T ("Caso #") << c.numero << T (" · ") << tramo (c) << (c.cerrado ? T (" · CERRADO") : juce::String()) << "\n\n"
          << c.veredicto.informe;
        juce::StringArray s;
        for (auto& x : c.veredicto.sospechosos)
            if (x.sentencia.isNotEmpty())
                s.add (T ("  · ") + x.sentencia);
        if (! s.isEmpty())
            t << T ("\n\nSENTENCIA SUGERIDA:\n") << s.joinIntoString ("\n");
    }
    else if (casos.empty())
        t = T ("Sin casos todavía.\n\nDale play al tema entero: mientras suena, el Detective patrulla y anota cada incidente acá.");
    else
        t = T ("Elegí un caso de la lista para leer el expediente.");
    detalle.escribir (t);
    interrogar.setEnabled (seleccionado >= 0);

    if (++cuenta % 8 == 1)
        secciones.escribir (proc.patrulla().informeSecciones());
}

void VistaPatrulla::resized()
{
    auto r = getLocalBounds();
    auto fila = r.removeFromTop (30);
    patrullar.setBounds (fila.removeFromLeft (240));
    vaciar.setBounds (fila.removeFromRight (180));
    r.removeFromTop (8);
    zonaLinea = r.removeFromTop (64);
    r.removeFromTop (10);
    auto derecha = r.removeFromRight (r.getWidth() * 45 / 100);
    r.removeFromRight (12);
    zonaLista = r;
    zonaSecciones = derecha.removeFromBottom (juce::jmax (110, derecha.getHeight() * 32 / 100));
    derecha.removeFromBottom (8);
    zonaDetalle = derecha;
    interrogar.setBounds (zonaDetalle.removeFromBottom (32).reduced (14, 0).removeFromRight (220));
    zonaDetalle.removeFromBottom (6);
    detalle.setBounds (zonaDetalle.reduced (14).withTrimmedTop (22));
    secciones.setBounds (zonaSecciones.reduced (14).withTrimmedTop (24));
}

void VistaPatrulla::paint (juce::Graphics& g)
{
    // Línea de tiempo
    auto lt = zonaLinea.toFloat();
    g.setColour (juce::Colour (0xff101114));
    g.fillRect (lt);
    titulito (g, lt.reduced (8.0f, 4.0f).removeFromTop (14.0f), T ("LÍNEA DE TIEMPO DEL CASO"));
    double maxT = 30.0;
    for (auto& c : casos)
        maxT = std::max (maxT, c.fin + 5.0);
    auto pista = lt.reduced (10.0f, 8.0f).withTrimmedTop (16.0f);
    auto xDe = [&] (double t) { return pista.getX() + (float) (t / maxT) * pista.getWidth(); };
    g.setColour (color::tiza.withAlpha (0.15f));
    g.setFont (maquina (9.0f));
    const double paso = maxT > 240 ? 60.0 : maxT > 90 ? 30.0 : 10.0;
    for (double t = 0; t <= maxT; t += paso)
    {
        g.drawVerticalLine ((int) xDe (t), pista.getY(), pista.getBottom());
        g.drawText (formatoTiempo (t).dropLastCharacters (2), juce::Rectangle<float> (xDe (t) + 2.0f, pista.getBottom() - 11.0f, 50.0f, 11.0f), juce::Justification::left);
    }
    for (int i = 0; i < (int) casos.size(); ++i)
    {
        const auto& c = casos[(size_t) i];
        auto m = juce::Rectangle<float>::leftTopRightBottom (xDe (c.inicio), pista.getY() + 2.0f, std::max (xDe (c.inicio) + 3.0f, xDe (c.fin)), pista.getBottom() - 14.0f);
        g.setColour (c.cerrado ? color::gris.withAlpha (0.35f) : colorSintoma (c.sintoma).withAlpha (i == seleccionado ? 1.0f : 0.75f));
        g.fillRect (m);
        if (i == seleccionado)
        {
            g.setColour (color::tiza);
            g.drawRect (m.expanded (1.5f), 1.5f);
        }
    }

    // Lista de casos
    auto lista = zonaLista.toFloat();
    g.setColour (color::pared);
    g.fillRect (lista);
    titulito (g, lista.reduced (10.0f, 4.0f).removeFromTop (16.0f),
              T ("EXPEDIENTE · ") + juce::String ((int) casos.size()) + (casos.size() == 1 ? T (" caso, ") : T (" casos, "))
              + juce::String (proc.patrulla().casosAbiertos()) + T (" abiertos"));
    auto filas = lista.reduced (8.0f).withTrimmedTop (18.0f);
    g.saveState();
    g.reduceClipRegion (filas.toNearestInt());
    constexpr float alto = 52.0f;
    for (int i = desde; i < (int) casos.size(); ++i)
    {
        const auto& c = casos[(size_t) i];
        auto f = juce::Rectangle<float> (filas.getX(), filas.getY() + (float) (i - desde) * (alto + 6.0f), filas.getWidth(), alto);
        if (f.getY() > filas.getBottom())
            break;
        g.setColour (i == seleccionado ? juce::Colour (0xfff4ecd6) : color::manila);
        g.fillRect (f);
        g.setColour (colorSintoma (c.sintoma));
        g.fillRect (f.withWidth (6.0f));
        auto txt = f.reduced (14.0f, 6.0f);
        g.setColour (color::tinta);
        g.setFont (maquina (12.0f, true));
        g.drawText (T ("CASO #") + juce::String (c.numero).paddedLeft ('0', 2) + T (" · ") + tramo (c), txt.removeFromTop (18.0f), juce::Justification::centredLeft);
        g.setFont (maquina (11.5f));
        g.drawText (infoSintoma (c.sintoma).nombre + T (" · Culpable: ") + c.culpable
                        + (c.porcentaje != 0.0f ? T (" ") + juce::String (juce::roundToInt (c.porcentaje)) + "%" : juce::String()),
                    txt, juce::Justification::centredLeft, true);
        auto sello = juce::Rectangle<float> (150.0f, 34.0f).withCentre ({ f.getRight() - 90.0f, f.getCentreY() });
        if (c.cerrado)
            dibujarSello (g, sello, T ("CASO CERRADO"), color::verde, -0.1f, 0.9f);
        else
            dibujarSello (g, sello.reduced (20.0f, 3.0f), T ("ABIERTO"), color::rojo, 0.06f, 0.75f);
    }
    g.restoreState();

    dibujarExpediente (g, zonaDetalle.toFloat().withBottom ((float) interrogar.getBottom() + 6.0f),
                       seleccionado >= 0 ? T ("CASO #") + juce::String (casos[(size_t) seleccionado].numero).paddedLeft ('0', 2) : T ("EXPEDIENTE"));
    dibujarExpediente (g, zonaSecciones.toFloat(), T ("INFORME POR SECCIÓN"));
}

void VistaPatrulla::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();
    if (zonaLista.contains (p))
    {
        const float y = (float) p.y - ((float) zonaLista.getY() + 8.0f + 18.0f);
        const int i = desde + (int) (y / 58.0f);
        if (y >= 0 && i >= 0 && i < (int) casos.size())
            seleccionado = i;
    }
    else if (zonaLinea.contains (p))
    {
        double maxT = 30.0;
        for (auto& c : casos)
            maxT = std::max (maxT, c.fin + 5.0);
        const auto pista = zonaLinea.toFloat().reduced (10.0f, 8.0f);
        const double t = (p.x - pista.getX()) / pista.getWidth() * maxT;
        for (int i = 0; i < (int) casos.size(); ++i)
            if (t >= casos[(size_t) i].inicio - 1.0 && t <= casos[(size_t) i].fin + 1.0)
                seleccionado = i;
    }
    refrescar();
    repaint();
}

void VistaPatrulla::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    desde = juce::jlimit (0, std::max (0, (int) casos.size() - 1), desde + (w.deltaY < 0 ? 1 : -1));
    repaint();
}

// =============================================================================
// Reconstrucción de los hechos

VistaReconstruccion::VistaReconstruccion (DetectiveProcessor& p) : proc (p)
{
    foto.setTooltip (T ("Guardá cómo suena la mezcla ahora, mientras suena. Si después sentís que la arruinaste, preguntá qué cambió."));
    foto.onClick = [this]
    {
        proc.patrulla().sacarFoto();
        cambios.clear();
        informe.escribir (T ("Foto guardada. Seguí mezclando: cuando quieras comparar, volvé a reproducir las mismas partes y apretá \"¿Qué cambió?\"."));
        repaint();
    };
    cambio.setColour (juce::TextButton::buttonColourId, color::rojo);
    cambio.setColour (juce::TextButton::textColourOffId, color::tiza);
    cambio.onClick = [this] { preguntar(); };
    addAndMakeVisible (foto);
    addAndMakeVisible (cambio);
    addAndMakeVisible (informe);
    informe.setAlto (13.0f);
    informe.escribir (proc.patrulla().hayFoto()
                          ? T ("Hay una foto guardada. Reproducí el tema y apretá \"¿Qué cambió?\".")
                          : T ("Cuando la mezcla te guste, dale play y apretá \"Sacar foto\" (necesito que suene un rato para retratarla)."));
    startTimerHz (1);
}

void VistaReconstruccion::preguntar()
{
    juce::String t;
    cambios = proc.patrulla().queCambio (t);
    informe.escribir (t);
    repaint();
}

void VistaReconstruccion::resized()
{
    auto r = getLocalBounds();
    auto fila = r.removeFromTop (34);
    foto.setBounds (fila.removeFromLeft (180));
    fila.removeFromLeft (10);
    cambio.setBounds (fila.removeFromLeft (180));
    r.removeFromTop (12);
    zonaInforme = r.removeFromRight (r.getWidth() * 45 / 100);
    r.removeFromRight (12);
    zonaBarras = r;
    informe.setBounds (zonaInforme.reduced (18).withTrimmedTop (24));
}

void VistaReconstruccion::paint (juce::Graphics& g)
{
    // Hora de la foto
    auto fila = getLocalBounds().removeFromTop (34).withTrimmedLeft (390).toFloat();
    g.setColour (color::tiza.withAlpha (0.7f));
    g.setFont (maquina (12.0f));
    const auto ms = proc.patrulla().horaFoto();
    g.drawText (proc.patrulla().hayFoto() ? T ("Foto de las ") + juce::Time (ms).formatted ("%H:%M")
                                          : T ("Sin foto"), fila, juce::Justification::centredLeft);

    auto r = zonaBarras.toFloat();
    g.setColour (color::pared);
    g.fillRect (r);
    titulito (g, r.reduced (10.0f, 4.0f).removeFromTop (16.0f), T ("HUELLAS: ANTES Y DESPUÉS"));
    auto filas = r.reduced (14.0f).withTrimmedTop (22.0f);
    if (cambios.empty())
    {
        g.setColour (color::gris);
        g.setFont (maquina (13.0f));
        g.drawFittedText (T ("Acá aparecen las pistas que más cambiaron desde la foto:\nvolumen, color (la banda que más se movió) y ancho estéreo."),
                          filas.toNearestInt(), juce::Justification::centred, 4);
    }
    else
    {
        const float alto = std::min (70.0f, filas.getHeight() / (float) std::min<size_t> (6, cambios.size()));
        auto barra = [&] (juce::Rectangle<float> zona, float db, const juce::String& etiqueta)
        {
            g.setColour (color::tiza.withAlpha (0.6f));
            g.setFont (maquina (10.0f));
            g.drawText (etiqueta, zona.removeFromLeft (110.0f), juce::Justification::centredLeft);
            const float centro = zona.getCentreX();
            g.setColour (color::tiza.withAlpha (0.2f));
            g.drawVerticalLine ((int) centro, zona.getY(), zona.getBottom());
            const float largo = juce::jlimit (-1.0f, 1.0f, db / 6.0f) * zona.getWidth() * 0.5f;
            g.setColour (db > 0 ? color::rojo : juce::Colour (0xff5d8fd6));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (std::min (centro, centro + largo), zona.getY() + 3.0f,
                                                                     std::max (centro, centro + largo), zona.getBottom() - 3.0f));
            g.setColour (color::tiza);
            g.drawText (textoDb (db, 1, true), zona, db > 0 ? juce::Justification::centredLeft : juce::Justification::centredRight);
        };
        for (size_t i = 0; i < cambios.size() && i < 6; ++i)
        {
            const auto& c = cambios[i];
            auto f = juce::Rectangle<float> (filas.getX(), filas.getY() + alto * (float) i, filas.getWidth(), alto - 6.0f);
            g.setColour (color::tiza);
            g.setFont (maquina (12.0f, true));
            g.drawText (c.nombre, f.removeFromTop (16.0f), juce::Justification::centredLeft);
            const float h = f.getHeight() / 3.0f;
            barra (f.removeFromTop (h), c.nivelDb, T ("volumen"));
            barra (f.removeFromTop (h), c.bandaDb, T ("en ") + textoHz (c.bandaHz));
            barra (f, c.anchoDb > -50.0f ? c.anchoDb : 0.0f, T ("ancho"));
        }
    }

    dibujarExpediente (g, zonaInforme.toFloat(), T ("RECONSTRUCCIÓN"));
}

// =============================================================================
// Tablero de corcho

VistaTablero::VistaTablero (DetectiveProcessor& p) : proc (p)
{
    despegar.setTooltip (T ("Empezar el tablero de cero"));
    despegar.onClick = [this] { proc.patrulla().borrarTablero(); timerCallback(); };
    addAndMakeVisible (despegar);
    timerCallback();
    startTimerHz (2);
}

void VistaTablero::timerCallback()
{
    fichas = proc.patrulla().fichas();
    choques = proc.patrulla().choques();
    repaint();
}

void VistaTablero::resized()
{
    despegar.setBounds (getLocalBounds().removeFromTop (30).removeFromRight (170).reduced (0, 2));
}

void VistaTablero::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    // Corcho
    g.setColour (juce::Colour (0xff9a7146));
    g.fillRect (r);
    juce::Random azar (1234);
    for (int i = 0; i < (int) (r.getWidth() * r.getHeight() / 90.0f); ++i)
    {
        g.setColour ((azar.nextBool() ? juce::Colours::black : juce::Colour (0xffd9b07a)).withAlpha (0.08f + 0.1f * azar.nextFloat()));
        g.fillEllipse (r.getX() + azar.nextFloat() * r.getWidth(), r.getY() + azar.nextFloat() * r.getHeight(), 2.0f, 2.0f);
    }
    g.setColour (juce::Colour (0xff4a3420));
    g.drawRect (r, 6.0f);

    g.setColour (juce::Colours::white.withAlpha (0.85f));
    g.setFont (maquina (12.0f, true));
    g.drawText (T ("TABLERO DE CORCHO · hilo rojo entre las pistas que chocan"), r.reduced (14.0f, 8.0f).removeFromTop (18.0f), juce::Justification::centredLeft);

    if (fichas.empty())
    {
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.setFont (maquina (14.0f));
        g.drawFittedText (T ("Dale play: el tablero se arma solo mientras el Detective patrulla."),
                          r.reduced (40.0f).toNearestInt(), juce::Justification::centred, 2);
        return;
    }

    // Ubicación: la voz al centro, el resto en un óvalo alrededor.
    auto zona = r.reduced (100.0f, 40.0f).withTrimmedTop (16.0f).withTrimmedBottom (110.0f);
    std::map<juce::String, juce::Point<float>> donde;
    std::vector<const HuellaPista*> resto;
    for (auto& f : fichas)
    {
        if (f.esVoz && donde.empty())
            donde[f.nombre] = zona.getCentre();
        else
            resto.push_back (&f);
    }
    for (size_t i = 0; i < resto.size(); ++i)
    {
        const float a = -juce::MathConstants<float>::halfPi + juce::MathConstants<float>::twoPi * (float) i / (float) resto.size();
        const float rx = donde.empty() && resto.size() == 1 ? 0.0f : zona.getWidth() * 0.5f;
        donde[resto[i]->nombre] = zona.getCentre() + juce::Point<float> (std::cos (a) * rx, std::sin (a) * zona.getHeight() * 0.5f);
    }

    // Fotos
    for (auto& f : fichas)
    {
        const auto c = donde[f.nombre];
        const float giro = ((float) (f.nombre.hashCode() % 11) - 5.0f) * 0.012f;
        auto foto = juce::Rectangle<float> (118.0f, 128.0f).withCentre (c.translated (0.0f, 52.0f));
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (giro, foto.getCentreX(), foto.getCentreY()));
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRect (foto.translated (3.0f, 4.0f));
        g.setColour (juce::Colour (0xfff7f3ea));
        g.fillRect (foto);
        auto imagen = foto.reduced (8.0f).withTrimmedBottom (28.0f);
        g.setColour (juce::Colour (0xff1e2026));
        g.fillRect (imagen);
        // la huella de la pista como "retrato"
        float maxDb = -200.0f;
        for (auto d : f.db) maxDb = std::max (maxDb, d);
        const float ancho = imagen.getWidth() / (float) kBandasHuella;
        for (int b = 0; b < kBandasHuella; ++b)
        {
            const float h = juce::jlimit (0.0f, 1.0f, (f.db[(size_t) b] - maxDb + 40.0f) / 40.0f) * imagen.getHeight();
            g.setColour ((f.esVoz ? color::cinta : color::tiza).withAlpha (0.8f));
            g.fillRect (imagen.getX() + ancho * (float) b, imagen.getBottom() - h, std::max (1.0f, ancho - 1.0f), h);
        }
        g.setColour (color::tinta);
        g.setFont (maquina (11.0f, true));
        g.drawFittedText (f.nombre, foto.removeFromBottom (28.0f).reduced (6.0f, 2.0f).toNearestInt(), juce::Justification::centred, 2, 0.7f);
        g.restoreState();
    }

    // Hilo rojo (arriba de las fotos, entre las chinches)
    int dibujados = 0;
    for (auto& ch : choques)
    {
        if (ch.puntaje < 0.05f || dibujados >= 14 || donde.count (ch.a) == 0 || donde.count (ch.b) == 0)
            continue;
        ++dibujados;
        const auto a = donde[ch.a], b = donde[ch.b];
        juce::Path hilo;
        const auto medio = (a + b) * 0.5f + juce::Point<float> (0.0f, 18.0f); // cuelga un poco
        hilo.startNewSubPath (a);
        hilo.quadraticTo (medio, b);
        g.setColour (juce::Colours::black.withAlpha (0.3f));
        g.strokePath (hilo, juce::PathStrokeType (1.0f + 5.0f * ch.puntaje), juce::AffineTransform::translation (2.0f, 3.0f));
        g.setColour (juce::Colour (0xffd0242a));
        g.strokePath (hilo, juce::PathStrokeType (1.0f + 5.0f * ch.puntaje));

        auto etiqueta = juce::Rectangle<float> (112.0f, 20.0f).withCentre ((a + b) * 0.5f + juce::Point<float> (0.0f, 9.0f));
        g.setColour (juce::Colour (0xfffff3a8));
        g.fillRect (etiqueta);
        g.setColour (color::tinta);
        g.setFont (maquina (10.0f, true));
        g.drawText (textoHz (ch.hz) + T (" · ") + juce::String (juce::roundToInt (ch.puntaje * 100.0f)) + "%", etiqueta, juce::Justification::centred);
    }

    // Chinches
    for (auto& [n, p] : donde)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (p.x - 6.0f, p.y - 4.0f, 14.0f, 14.0f);
        g.setColour (juce::Colour (0xffc0392b));
        g.fillEllipse (p.x - 7.0f, p.y - 7.0f, 14.0f, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.fillEllipse (p.x - 4.0f, p.y - 5.0f, 4.0f, 4.0f);
    }
}

} // namespace culpable
