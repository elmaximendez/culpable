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
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    auto c = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : fondo;
    if (! b.isEnabled())
        c = c.withMultipliedSaturation (0.2f).withAlpha (0.5f);
    else if (apretado)
        c = c.darker (0.25f);
    else if (resaltado)
        c = c.brighter (0.12f);

    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRect (r.translated (2.0f, 2.0f));
    g.setColour (c);
    g.fillRect (r);
    g.setColour (color::tinta.withAlpha (0.6f));
    g.drawRect (r, 1.0f);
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
    g.setColour (color::tinta);
    g.fillRect (perilla);
    g.setColour (s.isEnabled() ? color::rojo : color::gris);
    g.fillRect (perilla.reduced (2.0f, 4.5f));
}

void dibujarCinta (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& texto, float grosor)
{
    auto franja = [&] (juce::Rectangle<float> f, bool vertical)
    {
        g.setColour (color::cinta);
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
    g.setColour (c.withAlpha (alfa));
    g.drawRoundedRectangle (r, 6.0f, 4.0f);
    g.drawRoundedRectangle (r.reduced (6.0f), 4.0f, 1.5f);
    g.setFont (titulo (r.getHeight() * 0.42f));
    g.drawFittedText (texto, r.reduced (10.0f, 4.0f).toNearestInt(), juce::Justification::centred, 1);
    g.restoreState();
}

void dibujarExpediente (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& solapa)
{
    if (solapa.isNotEmpty())
    {
        juce::Rectangle<float> pestana (r.getX() + 14.0f, r.getY(), 170.0f, 20.0f);
        g.setColour (color::manilaOscuro);
        g.fillRoundedRectangle (pestana.withHeight (28.0f), 5.0f);
        g.setColour (color::tinta);
        g.setFont (maquina (12.0f, true));
        g.drawText (solapa, pestana.reduced (8.0f, 2.0f), juce::Justification::centredLeft, true);
        r = r.withTrimmedTop (20.0f);
    }
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRect (r.translated (3.0f, 3.0f));
    g.setColour (color::manila);
    g.fillRect (r);
    g.setColour (color::manilaOscuro);
    g.drawRect (r, 1.0f);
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
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (color::pared.brighter (0.15f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (color::cinta.withAlpha (0.8f));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    g.setColour (color::tiza);
    g.setFont (maquina (12.0f, true));
    g.drawText (texto, r.reduced (8.0f, 0.0f), juce::Justification::centred, true);
}

} // namespace culpable::estilo
