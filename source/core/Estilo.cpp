#include "Estilo.h"

namespace culpable::estilo
{

LookAndFeel::LookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, color::fondo);
    setColour (juce::TextButton::buttonColourId, color::manila);
    setColour (juce::TextButton::buttonOnColourId, color::rojo);
    setColour (juce::TextButton::textColourOffId, color::tinta);
    setColour (juce::TextButton::textColourOnId, color::tiza);
    setColour (juce::Label::textColourId, color::tiza);
    setColour (juce::ComboBox::backgroundColourId, color::pared);
    setColour (juce::ComboBox::textColourId, color::tiza);
    setColour (juce::ComboBox::outlineColourId, color::gris.withAlpha (0.4f));
    setColour (juce::ComboBox::arrowColourId, color::cinta);
    setColour (juce::PopupMenu::backgroundColourId, color::pared);
    setColour (juce::PopupMenu::textColourId, color::tiza);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, color::cinta);
    setColour (juce::PopupMenu::highlightedTextColourId, color::tinta);
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xfff4ecd6));
    setColour (juce::TextEditor::textColourId, color::tinta);
    setColour (juce::TextEditor::outlineColourId, color::manilaOscuro);
    setColour (juce::TextEditor::focusedOutlineColourId, color::rojo);
    setColour (juce::TextEditor::highlightColourId, color::cinta.withAlpha (0.5f));
    setColour (juce::CaretComponent::caretColourId, color::rojo);
    setColour (juce::ToggleButton::textColourId, color::tiza);
    setColour (juce::ToggleButton::tickColourId, color::cinta);
    setColour (juce::ToggleButton::tickDisabledColourId, color::gris);
    setColour (juce::Slider::thumbColourId, color::rojo);
    setColour (juce::Slider::trackColourId, color::tinta);
    setColour (juce::Slider::backgroundColourId, color::manilaOscuro);
    setColour (juce::ScrollBar::thumbColourId, color::cinta.withAlpha (0.6f));
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int alto)
{
    return maquina (juce::jmin (15.0f, (float) alto * 0.55f), true);
}

juce::Font LookAndFeel::getLabelFont (juce::Label& l)
{
    return l.getFont();
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox&) { return maquina (13.0f); }
juce::Font LookAndFeel::getPopupMenuFont() { return maquina (14.0f); }

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& fondo,
                                        bool resaltado, bool apretado)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f, 1.0f).withTrimmedBottom (1.5f);
    auto c = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : fondo;
    const bool activo = b.isEnabled();
    if (! activo)
        c = c.withMultipliedSaturation (0.2f).withAlpha (0.5f);
    else if (apretado)
        c = c.darker (0.25f);
    else if (resaltado)
        c = c.brighter (0.12f);

    constexpr float esquina = 3.0f;

    // Sombra difusa hacia abajo (dentro del componente, para no ensuciar a los vecinos)
    if (activo && ! apretado)
    {
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.fillRoundedRectangle (r.translated (0.0f, 2.0f).expanded (0.5f, 0.0f), esquina + 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.0f), esquina);
    }

    // Botón encendido (rojo o amarillo): brilla un poco
    if (activo && b.getToggleState())
    {
        g.setColour (c.withAlpha (0.25f));
        g.drawRoundedRectangle (r.expanded (0.5f), esquina + 0.5f, 2.0f);
    }

    const auto cara = apretado ? r.translated (0.0f, 1.0f) : r;
    g.setGradientFill (juce::ColourGradient (c.brighter (activo ? 0.14f : 0.0f), cara.getX(), cara.getY(),
                                             c.darker (activo ? 0.12f : 0.0f), cara.getX(), cara.getBottom(), false));
    g.fillRoundedRectangle (cara, esquina);

    if (activo)
    {
        // Filo de luz arriba
        g.setColour (juce::Colours::white.withAlpha (apretado ? 0.08f : 0.28f));
        g.drawHorizontalLine ((int) cara.getY() + 1, cara.getX() + esquina, cara.getRight() - esquina);
    }
    g.setColour (color::tinta.withAlpha (activo ? 0.45f : 0.25f));
    g.drawRoundedRectangle (cara, esquina, 1.0f);
}

void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                    juce::Slider::SliderStyle estilo, juce::Slider& s)
{
    if (estilo != juce::Slider::LinearVertical)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, estilo, s);
        return;
    }

    const float cx = (float) x + (float) w * 0.5f;
    g.setColour (color::tinta.withAlpha (0.55f));
    g.fillRoundedRectangle (cx - 2.0f, (float) y, 4.0f, (float) h, 2.0f);

    // Marcas cada 6 dB
    g.setColour (color::tinta.withAlpha (0.35f));
    for (double db = s.getMinimum(); db <= s.getMaximum() + 0.01; db += 6.0)
    {
        const float yy = (float) s.getPositionOfValue (db);
        g.drawHorizontalLine ((int) yy, cx - 8.0f, cx - 4.0f);
        g.drawHorizontalLine ((int) yy, cx + 4.0f, cx + 8.0f);
    }

    const float topeY = (float) s.getPositionOfValue (s.getMaximum());
    if (pos > topeY + 1.0f)
    {
        g.setColour (color::rojo.withAlpha (0.7f));
        g.fillRect (cx - 2.0f, topeY, 4.0f, pos - topeY);
    }

    juce::Rectangle<float> perilla (cx - 11.0f, pos - 6.0f, 22.0f, 12.0f);
    g.setColour (juce::Colours::black.withAlpha (0.22f));
    g.fillRoundedRectangle (perilla.translated (0.0f, 2.5f).expanded (1.0f), 3.0f);
    g.setGradientFill (juce::ColourGradient (color::tinta.brighter (0.5f), cx, perilla.getY(),
                                             color::tinta, cx, perilla.getBottom(), false));
    g.fillRoundedRectangle (perilla, 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.drawHorizontalLine ((int) perilla.getY() + 1, perilla.getX() + 2.0f, perilla.getRight() - 2.0f);
    const auto marca = s.isEnabled() ? color::rojo : color::gris;
    if (s.isEnabled())
    {
        g.setColour (marca.withAlpha (0.3f));
        g.fillRoundedRectangle (perilla.reduced (1.0f, 3.0f), 1.5f);
    }
    g.setColour (marca);
    g.fillRect (perilla.reduced (2.0f, 4.5f));
}

// ============================================================================
// Iluminación

void Ambiente::dibujar (juce::Graphics& g, juce::Rectangle<int> area)
{
    if (area.isEmpty())
        return;

    const float escala = juce::jlimit (1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (area != areaCache || escala != escalaCache || ! cache.isValid())
    {
        areaCache = area;
        escalaCache = escala;
        const int w = juce::roundToInt ((float) area.getWidth() * escala);
        const int h = juce::roundToInt ((float) area.getHeight() * escala);
        cache = juce::Image (juce::Image::RGB, w, h, false);

        juce::Graphics gc (cache);
        const auto r = juce::Rectangle<float> ((float) w, (float) h);
        gc.setColour (color::fondo);
        gc.fillAll();

        // La lámpara: un charco de luz cálida que se apaga lento
        const juce::Point<float> foco (r.getWidth() * lampara.x, r.getHeight() * lampara.y);
        const float radio = std::hypot (r.getWidth(), r.getHeight()) * 0.75f;
        juce::ColourGradient lamparaGrad (luz::calida.withAlpha (0.22f * intensidad), foco,
                                          luz::calida.withAlpha (0.0f), foco.translated (radio, 0.0f), true);
        lamparaGrad.addColour (0.35, luz::calida.withAlpha (0.09f * intensidad));
        gc.setGradientFill (lamparaGrad);
        gc.fillRect (r);

        // Viñeta: las esquinas se pierden en la oscuridad
        const auto centro = r.getCentre().translated (0.0f, -r.getHeight() * 0.08f);
        const float alcance = std::hypot (r.getWidth(), r.getHeight()) * 0.58f;
        juce::ColourGradient vineta (juce::Colours::black.withAlpha (0.0f), centro,
                                     juce::Colours::black.withAlpha (0.55f), centro.translated (alcance, 0.0f), true);
        vineta.addColour (0.55, juce::Colours::black.withAlpha (0.0f));
        vineta.addColour (0.8, juce::Colours::black.withAlpha (0.22f));
        gc.setGradientFill (vineta);
        gc.fillRect (r);

        // Grano: además de dar textura, evita el escalonado de los gradientes oscuros
        juce::Image::BitmapData px (cache, juce::Image::BitmapData::readWrite);
        juce::Random azar (0x0c0ffee);
        for (int y = 0; y < h; ++y)
        {
            auto* fila = px.getLinePointer (y);
            for (int x = 0; x < w; ++x)
            {
                const int ruido = azar.nextInt (7) - 3;
                auto* p = fila + x * px.pixelStride;
                for (int k = 0; k < 3; ++k)
                    p[k] = (juce::uint8) juce::jlimit (0, 255, (int) p[k] + ruido);
            }
        }
    }

    g.drawImage (cache, area.toFloat());
}

void sombraSuave (juce::Graphics& g, juce::Rectangle<float> r, float radio, float alfa, float caida)
{
    juce::DropShadow (juce::Colours::black.withAlpha (alfa), juce::roundToInt (radio), { 0, juce::roundToInt (caida) })
        .drawForRectangle (g, r.toNearestInt());
}

void sombrear (juce::Graphics& g, juce::Rectangle<float> r, float esquina, float intensidad)
{
    juce::ColourGradient grad (juce::Colours::white.withAlpha (0.16f * intensidad), r.getX(), r.getY(),
                               juce::Colours::black.withAlpha (0.10f * intensidad), r.getX(), r.getBottom(), false);
    grad.addColour (0.35, juce::Colours::white.withAlpha (0.0f));
    grad.addColour (0.7, juce::Colours::black.withAlpha (0.0f));
    g.setGradientFill (grad);
    if (esquina > 0.0f)
        g.fillRoundedRectangle (r, esquina);
    else
        g.fillRect (r);

    // Un poco más de luz del lado de la lámpara (izquierda)
    g.setGradientFill (juce::ColourGradient (luz::calida.withAlpha (0.06f * intensidad), r.getX(), r.getY(),
                                             luz::calida.withAlpha (0.0f), r.getRight(), r.getY(), false));
    if (esquina > 0.0f)
        g.fillRoundedRectangle (r, esquina);
    else
        g.fillRect (r);

    g.setColour (juce::Colours::white.withAlpha (0.22f * intensidad));
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + esquina, r.getRight() - esquina);
}

void resplandor (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float radio, float alfa)
{
    juce::DropShadow (c.withAlpha (alfa), juce::roundToInt (radio), {}).drawForRectangle (g, r.toNearestInt());
}

void charcoDeLuz (juce::Graphics& g, juce::Rectangle<float> zona, juce::Point<float> centro, float radio,
                  juce::Colour c, float alfa)
{
    juce::ColourGradient grad (c.withAlpha (alfa), centro, c.withAlpha (0.0f), centro.translated (radio, 0.0f), true);
    grad.addColour (0.4, c.withAlpha (alfa * 0.45f));
    g.setGradientFill (grad);
    g.fillRect (zona);
}

void textoConHalo (juce::Graphics& g, const juce::String& texto, juce::Rectangle<float> r, juce::Justification j,
                   juce::Colour c, float halo)
{
    // El texto queda nítido; detrás, un resplandor difuso de su color (como un cartel encendido).
    const auto fuente = g.getCurrentFont();
    const float ancho = std::min (r.getWidth(), juce::GlyphArrangement::getStringWidth (fuente, texto));
    const float alto = std::min (r.getHeight(), fuente.getHeight());
    auto caja = j.appliedToRectangle (juce::Rectangle<float> (ancho, alto), r);
    auto zona = caja.expanded (alto * 0.9f, alto * 0.8f);
    juce::ColourGradient grad (c.withAlpha (halo * 1.6f), caja.getCentre(),
                               c.withAlpha (0.0f), { zona.getRight(), caja.getCentreY() }, true);
    grad.addColour (0.45, c.withAlpha (halo * 0.7f));
    g.saveState();
    g.addTransform (juce::AffineTransform::scale (1.0f, zona.getHeight() / zona.getWidth(), caja.getCentreX(), caja.getCentreY()));
    g.setGradientFill (grad);
    g.fillEllipse (zona.withSizeKeepingCentre (zona.getWidth(), zona.getWidth()));
    g.restoreState();
    g.setColour (c);
    g.drawText (texto, r, j, false);
}

void dibujarBarra (juce::Graphics& g, juce::Rectangle<float> r, bool esCabecera)
{
    // Sombra que la barra proyecta sobre el contenido
    const float largo = 14.0f;
    auto sombra = esCabecera ? juce::Rectangle<float> (r.getX(), r.getBottom(), r.getWidth(), largo)
                             : juce::Rectangle<float> (r.getX(), r.getY() - largo * 0.6f, r.getWidth(), largo * 0.6f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (esCabecera ? 0.4f : 0.0f), 0.0f, sombra.getY(),
                                             juce::Colours::black.withAlpha (esCabecera ? 0.0f : 0.3f), 0.0f, sombra.getBottom(), false));
    g.fillRect (sombra);

    g.setGradientFill (juce::ColourGradient (color::pared.brighter (esCabecera ? 0.12f : 0.06f), 0.0f, r.getY(),
                                             color::pared.darker (0.15f), 0.0f, r.getBottom(), false));
    g.fillRect (r);
    // La lámpara pega más fuerte en el centro de la cabecera
    if (esCabecera)
        charcoDeLuz (g, r, { r.getX() + r.getWidth() * 0.42f, r.getY() - r.getHeight() * 0.5f }, r.getWidth() * 0.45f,
                     luz::calida, 0.07f);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawHorizontalLine (juce::roundToInt (esCabecera ? r.getBottom() - 1.0f : r.getY()), r.getX(), r.getRight());
}

void dibujarCinta (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& texto, float grosor)
{
    auto franja = [&] (juce::Rectangle<float> f, bool vertical)
    {
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillRect (f.translated (0.0f, 2.0f));
        g.setGradientFill (juce::ColourGradient (color::cinta.brighter (0.15f), f.getX(), f.getY(),
                                                 color::cinta.darker (0.1f), f.getX(), f.getBottom(), false));
        g.fillRect (f);
        g.setColour (juce::Colours::black.withAlpha (0.15f));
        g.drawRect (f, 1.0f);

        g.saveState();
        g.reduceClipRegion (f.toNearestInt());
        g.setColour (color::tinta);
        g.setFont (titulo (grosor * 0.62f));
        const auto repetido = juce::String::repeatedString (texto + T ("   •   "), 12);
        if (vertical)
        {
            g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, f.getCentreX(), f.getCentreY()));
            auto rotado = juce::Rectangle<float> (f.getHeight(), f.getWidth()).withCentre (f.getCentre());
            g.drawText (repetido, rotado, juce::Justification::centredLeft, false);
        }
        else
        {
            g.drawText (repetido, f, juce::Justification::centredLeft, false);
        }
        g.restoreState();
    };

    franja ({ r.getX(), r.getY(), r.getWidth(), grosor }, false);
    franja ({ r.getX(), r.getBottom() - grosor, r.getWidth(), grosor }, false);
    franja ({ r.getX(), r.getY() + grosor, grosor, r.getHeight() - 2 * grosor }, true);
    franja ({ r.getRight() - grosor, r.getY() + grosor, grosor, r.getHeight() - 2 * grosor }, true);
}

void dibujarSello (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& texto, juce::Colour c,
                   float rotacion, float alfa)
{
    g.saveState();
    g.addTransform (juce::AffineTransform::rotation (rotacion, r.getCentreX(), r.getCentreY()));
    g.setColour (c.withAlpha (alfa * 0.18f));
    g.drawRoundedRectangle (r, 6.0f, 7.0f);
    g.setColour (c.withAlpha (alfa));
    g.drawRoundedRectangle (r, 6.0f, 4.0f);
    g.drawRoundedRectangle (r.reduced (6.0f), 4.0f, 1.5f);
    g.setFont (titulo (r.getHeight() * 0.42f));
    g.drawFittedText (texto, r.reduced (10.0f, 4.0f).toNearestInt(), juce::Justification::centred, 1);
    g.restoreState();
}

void dibujarExpediente (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& solapa)
{
    auto hoja = solapa.isNotEmpty() ? r.withTrimmedTop (20.0f) : r;
    sombraSuave (g, hoja, 14.0f, 0.55f, 6.0f);

    if (solapa.isNotEmpty())
    {
        juce::Rectangle<float> pestana (r.getX() + 14.0f, r.getY(), 170.0f, 20.0f);
        g.setGradientFill (juce::ColourGradient (color::manilaOscuro.brighter (0.12f), pestana.getX(), pestana.getY(),
                                                 color::manilaOscuro, pestana.getX(), pestana.getBottom(), false));
        g.fillRoundedRectangle (pestana.withHeight (28.0f), 5.0f);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawHorizontalLine ((int) pestana.getY() + 1, pestana.getX() + 5.0f, pestana.getRight() - 5.0f);
        g.setColour (color::tinta);
        g.setFont (maquina (12.0f, true));
        g.drawText (solapa, pestana.reduced (8.0f, 2.0f), juce::Justification::centredLeft, true);
    }

    g.setColour (color::manila);
    g.fillRect (hoja);
    sombrear (g, hoja, 0.0f, 1.0f);
    g.setColour (color::manilaOscuro);
    g.drawRect (hoja, 1.0f);
}

MaquinaDeEscribir::MaquinaDeEscribir()
{
    setInterceptsMouseClicks (false, false);
}

void MaquinaDeEscribir::escribir (const juce::String& t)
{
    if (t == completo)
        return;
    // Si el texto nuevo sigue al anterior, sólo se tipea lo que falta.
    visibles = t.startsWith (completo) ? completo.length() : 0;
    completo = t;
    if (sobrio)
        visibles = completo.length();
    else
        startTimerHz (90);
    repaint();
}

void MaquinaDeEscribir::setSobrio (bool s)
{
    sobrio = s;
    if (sobrio)
    {
        visibles = completo.length();
        stopTimer();
        repaint();
    }
}

void MaquinaDeEscribir::timerCallback()
{
    visibles = std::min (completo.length(), visibles + 3);
    if (visibles >= completo.length())
        stopTimer();
    repaint();
}

void MaquinaDeEscribir::paint (juce::Graphics& g)
{
    g.setColour (tintaColor);
    g.setFont (maquina (altoLetra));
    auto t = completo.substring (0, visibles);
    if (visibles < completo.length())
        t << "_";
    g.drawFittedText (t, getLocalBounds(), juce::Justification::topLeft, 200, 1.0f);
}

void Plaquita::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (color::cinta.withAlpha (0.12f));
    g.drawRoundedRectangle (r.expanded (1.0f), r.getHeight() * 0.5f + 1.0f, 2.0f);
    g.setGradientFill (juce::ColourGradient (color::pared.brighter (0.3f), 0.0f, r.getY(),
                                             color::pared.brighter (0.05f), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (color::cinta.withAlpha (0.8f));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    g.setColour (color::tiza);
    g.setFont (maquina (12.0f, true));
    g.drawText (texto, r.reduced (8.0f, 0.0f), juce::Justification::centred, true);
}

} // namespace culpable::estilo
