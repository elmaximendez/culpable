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
    setColour (juce::ComboBox::backgroundColourId, color::hundido);
    setColour (juce::ComboBox::textColourId, color::tiza);
    setColour (juce::ComboBox::outlineColourId, color::manilaOscuro);
    setColour (juce::ComboBox::arrowColourId, color::gris);
    setColour (juce::PopupMenu::backgroundColourId, color::manila);
    setColour (juce::PopupMenu::textColourId, color::tiza);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, color::rojo);
    setColour (juce::PopupMenu::highlightedTextColourId, color::tiza);
    setColour (juce::TextEditor::backgroundColourId, color::hundido);
    setColour (juce::TextEditor::textColourId, color::tiza);
    setColour (juce::TextEditor::outlineColourId, color::manilaOscuro);
    setColour (juce::TextEditor::focusedOutlineColourId, color::rojo.withAlpha (0.7f));
    setColour (juce::TextEditor::highlightColourId, color::rojo.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, color::rojo);
    setColour (juce::ToggleButton::textColourId, color::tinta);
    setColour (juce::ToggleButton::tickColourId, color::rojo);
    setColour (juce::ToggleButton::tickDisabledColourId, color::gris);
    setColour (juce::Slider::thumbColourId, color::rojo);
    setColour (juce::Slider::trackColourId, color::rojo);
    setColour (juce::Slider::backgroundColourId, color::hundido);
    setColour (juce::ScrollBar::thumbColourId, color::gris.withAlpha (0.5f));
    setColour (juce::TooltipWindow::backgroundColourId, color::manila);
    setColour (juce::TooltipWindow::textColourId, color::tiza);
    setColour (juce::TooltipWindow::outlineColourId, color::manilaOscuro);
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int alto)
{
    return rotulo (juce::jmin (13.0f, (float) alto * 0.46f));
}

juce::Font LookAndFeel::getLabelFont (juce::Label& l)
{
    return l.getFont();
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox&) { return maquina (13.0f); }
juce::Font LookAndFeel::getPopupMenuFont() { return maquina (13.0f); }

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& fondo,
                                        bool resaltado, bool apretado)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const float radio = juce::jmin (7.0f, r.getHeight() * 0.3f);
    auto c = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : fondo;
    const bool activo = b.isEnabled();
    if (! activo)
        c = c.withMultipliedSaturation (0.25f).withMultipliedBrightness (0.8f);
    else if (apretado)
        c = c.darker (0.2f);
    else if (resaltado)
        c = c.brighter (0.18f);

    if (activo && ! apretado)
        dibujarSombra (g, r, radio, 0.7f);

    g.setGradientFill (juce::ColourGradient (c.brighter (0.06f), 0.0f, r.getY(), c.darker (0.12f), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, radio);

    // Brillo fino arriba y borde
    g.setColour (juce::Colours::white.withAlpha (activo ? 0.07f : 0.03f));
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + radio, r.getRight() - radio);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (r, radio, 1.0f);
    if (! activo)
    {
        g.setColour (color::fondo.withAlpha (0.35f));
        g.fillRoundedRectangle (r, radio);
    }
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& cb)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (cb.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (cb.hasKeyboardFocus (true) ? color::rojo.withAlpha (0.6f) : cb.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    // Flechita
    const float cx = (float) w - 14.0f, cy = (float) h * 0.5f;
    juce::Path p;
    p.startNewSubPath (cx - 4.0f, cy - 2.0f);
    p.lineTo (cx, cy + 2.0f);
    p.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (cb.findColour (juce::ComboBox::arrowColourId).withAlpha (cb.isEnabled() ? 1.0f : 0.4f));
    g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void LookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& te)
{
    g.setColour (te.findColour (juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle (juce::Rectangle<float> (0, 0, (float) w, (float) h), 6.0f);
}

void LookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& te)
{
    if (! te.isEnabled())
        return;
    const bool foco = te.hasKeyboardFocus (true) && ! te.isReadOnly();
    g.setColour (te.findColour (foco ? juce::TextEditor::focusedOutlineColourId : juce::TextEditor::outlineColourId));
    g.drawRoundedRectangle (juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f), 6.0f, 1.0f);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool resaltado, bool)
{
    // Interruptor chiquito en vez de tilde
    auto r = b.getLocalBounds().toFloat();
    auto llave = r.removeFromLeft (30.0f).withSizeKeepingCentre (26.0f, 14.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? b.findColour (juce::ToggleButton::tickColourId) : color::hundido);
    g.fillRoundedRectangle (llave, 7.0f);
    g.setColour (color::manilaOscuro.brighter (resaltado ? 0.3f : 0.0f));
    g.drawRoundedRectangle (llave, 7.0f, 1.0f);
    const auto bolita = juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ on ? llave.getRight() - 7.0f : llave.getX() + 7.0f, llave.getCentreY() });
    g.setColour (on ? color::tiza : color::gris);
    g.fillEllipse (bolita);

    g.setColour (b.findColour (juce::ToggleButton::textColourId).withAlpha (b.isEnabled() ? 1.0f : 0.5f));
    g.setFont (maquina (12.0f));
    g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (4.0f).toNearestInt(), juce::Justification::centredLeft, 1);
}

void LookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                 int pos, int tam, bool over, bool down)
{
    auto pulgar = vertical ? juce::Rectangle<int> (x, pos, w, tam) : juce::Rectangle<int> (pos, y, tam, h);
    g.setColour (color::gris.withAlpha (down ? 0.7f : over ? 0.55f : 0.35f));
    g.fillRoundedRectangle (pulgar.toFloat().reduced (2.0f), 3.0f);
}

void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (color::manila);
    g.setColour (color::manilaOscuro);
    g.drawRect (0, 0, w, h);
}

void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                    juce::Slider::SliderStyle estilo, juce::Slider& s)
{
    const bool vertical = estilo == juce::Slider::LinearVertical;
    if (! vertical && estilo != juce::Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, estilo, s);
        return;
    }

    // Pista hundida; lo que se baja se pinta en rojo desde el cero (arriba / a la derecha).
    const auto cero = (float) s.getPositionOfValue (s.getMaximum());
    const auto colorBaja = s.isEnabled() ? s.findColour (juce::Slider::trackColourId) : color::gris;
    juce::Rectangle<float> pista, bajada, perilla;
    if (vertical)
    {
        const float cx = (float) x + (float) w * 0.5f;
        pista = { cx - 2.5f, (float) y, 5.0f, (float) h };
        bajada = { cx - 2.5f, std::min (cero, pos), 5.0f, std::abs (pos - cero) };
        perilla = juce::Rectangle<float> (20.0f, 12.0f).withCentre ({ cx, pos });
    }
    else
    {
        const float cy = (float) y + (float) h * 0.5f;
        pista = { (float) x, cy - 2.5f, (float) w, 5.0f };
        bajada = { std::min (cero, pos), cy - 2.5f, std::abs (pos - cero), 5.0f };
        perilla = juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ pos, cy });
    }
    g.setColour (color::hundido);
    g.fillRoundedRectangle (pista, 2.5f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (pista, 2.5f, 1.0f);
    g.setColour (colorBaja.withAlpha (0.85f));
    g.fillRoundedRectangle (bajada, 2.5f);

    dibujarSombra (g, perilla, perilla.getHeight() * 0.5f, 0.8f);
    g.setColour (s.isEnabled() ? color::tiza : color::gris.withAlpha (0.6f));
    if (vertical)
        g.fillRoundedRectangle (perilla, 3.0f);
    else
        g.fillEllipse (perilla);
    g.setColour (colorBaja);
    if (vertical)
        g.fillRect (perilla.reduced (4.0f, 5.0f));
    else
        g.fillEllipse (perilla.reduced (4.5f));
}

void dibujarCinta (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& texto, float grosor)
{
    auto franja = [&] (juce::Rectangle<float> f, bool vertical)
    {
        g.setColour (color::cinta.withAlpha (0.92f));
        g.fillRect (f);
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.drawRect (f, 1.0f);

        g.saveState();
        g.reduceClipRegion (f.toNearestInt());
        g.setColour (color::negro);
        g.setFont (rotulo (grosor * 0.55f));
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

void dibujarSombra (juce::Graphics& g, juce::Rectangle<float> r, float radio, float fuerza)
{
    // Varias capas transparentes: barato y sin imágenes intermedias.
    for (int k = 6; k >= 1; --k)
    {
        const float e = (float) k * 2.0f;
        g.setColour (juce::Colours::black.withAlpha (0.07f * fuerza));
        g.fillRoundedRectangle (r.expanded (e * 0.6f).translated (0.0f, e * 0.45f), radio + e * 0.6f);
    }
}

void dibujarTarjeta (juce::Graphics& g, juce::Rectangle<float> r, float radio)
{
    dibujarSombra (g, r, radio);
    g.setGradientFill (juce::ColourGradient (color::manila.brighter (0.05f), 0.0f, r.getY(),
                                             color::manila.darker (0.15f), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, radio);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + radio, r.getRight() - radio);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (r, radio, 1.0f);
}

void dibujarExpediente (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& solapa)
{
    dibujarTarjeta (g, r);
    if (solapa.isNotEmpty())
    {
        auto fila = r.reduced (16.0f, 0.0f).withTrimmedTop (12.0f).withHeight (16.0f);
        g.setColour (color::rojo);
        g.fillRoundedRectangle (fila.removeFromLeft (3.0f).reduced (0.0f, 2.0f), 1.5f);
        fila.removeFromLeft (8.0f);
        g.setColour (color::gris);
        g.setFont (rotulo (11.0f));
        g.drawText (solapa.toUpperCase(), fila, juce::Justification::centredLeft, true);
    }
}

void dibujarPantalla (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour brillo, float radio)
{
    dibujarSombra (g, r, radio, 0.8f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff07080a), 0.0f, r.getY(), juce::Colour (0xff0b0c0f), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, radio);
    if (! brillo.isTransparent())
    {
        g.saveState();
        g.reduceClipRegion (r.toNearestInt());
        g.setGradientFill (juce::ColourGradient (brillo.withAlpha (0.16f), r.getCentreX(), r.getCentreY(),
                                                 brillo.withAlpha (0.0f), r.getCentreX() + r.getWidth() * 0.32f, r.getCentreY(), true));
        g.fillRect (r);
        g.restoreState();
    }
    // Sombra interna arriba y reflejo del vidrio
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.5f), 0.0f, r.getY(),
                                             juce::Colours::transparentBlack, 0.0f, r.getY() + 14.0f, false));
    g.fillRoundedRectangle (r.withHeight (14.0f), radio);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (r, radio, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.04f));
    g.drawHorizontalLine ((int) r.getBottom() - 1, r.getX() + radio, r.getRight() - radio);
}

void dibujarChasis (juce::Graphics& g, juce::Rectangle<float> r, float radio)
{
    dibujarSombra (g, r, radio, 1.2f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2d33), 0.0f, r.getY(), juce::Colour (0xff1b1d21), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, radio);
    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + radio, r.getRight() - radio);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (r, radio, 1.0f);
}

void dibujarModulo (juce::Graphics& g, juce::Rectangle<float> r, float radio)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff17191c), 0.0f, r.getY(), juce::Colour (0xff1e2024), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, radio);
    // Sombra interna (arriba) y canto de luz (abajo): se lee hundido.
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.45f), 0.0f, r.getY(),
                                             juce::Colours::transparentBlack, 0.0f, r.getY() + 10.0f, false));
    g.fillRoundedRectangle (r.withHeight (10.0f), radio);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (r, radio, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawHorizontalLine ((int) r.getBottom(), r.getX() + radio, r.getRight() - radio);
}

void dibujarRotuloVertical (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& texto, juce::Colour c)
{
    g.saveState();
    g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, r.getCentreX(), r.getCentreY()));
    g.setColour (c);
    g.setFont (rotulo (11.0f).withExtraKerningFactor (0.2f));
    g.drawText (texto, juce::Rectangle<float> (r.getHeight(), r.getWidth()).withCentre (r.getCentre()), juce::Justification::centred, false);
    g.restoreState();
}

void dibujarHalo (juce::Graphics& g, juce::Point<float> c, float radio, juce::Colour col, float alfa)
{
    g.setGradientFill (juce::ColourGradient (col.withAlpha (alfa), c.x, c.y, col.withAlpha (0.0f), c.x + radio, c.y, true));
    g.fillEllipse (juce::Rectangle<float> (radio * 2.0f, radio * 2.0f).withCentre (c));
}

void dibujarDial (juce::Graphics& g, juce::Point<float> c, float radio, float valor, juce::Colour col,
                  const juce::String& texto, bool apagado)
{
    valor = juce::jlimit (0.0f, 1.0f, valor);
    const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
    const float rArco = radio, rCuerpo = radio - 9.0f;

    if (! apagado && valor > 0.01f)
        dibujarHalo (g, c, radio * 1.5f, col, 0.18f * (0.4f + valor));

    // Pista del arco y arco de valor
    juce::Path pista, arco;
    pista.addCentredArc (c.x, c.y, rArco, rArco, 0.0f, a0, a1, true);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.strokePath (pista, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (valor > 0.0f)
    {
        arco.addCentredArc (c.x, c.y, rArco, rArco, 0.0f, a0, a0 + (a1 - a0) * valor, true);
        const auto cArco = apagado ? color::gris.withAlpha (0.5f) : col;
        if (! apagado)
        {
            g.setColour (cArco.withAlpha (0.25f));
            g.strokePath (arco, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (cArco);
        g.strokePath (arco, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Cuerpo de la perilla
    auto cuerpo = juce::Rectangle<float> (rCuerpo * 2.0f, rCuerpo * 2.0f).withCentre (c);
    dibujarSombra (g, cuerpo, rCuerpo, 1.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3d44), c.x, cuerpo.getY(), juce::Colour (0xff15171a), c.x, cuerpo.getBottom(), false));
    g.fillEllipse (cuerpo);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2d33), c.x, c.y - rCuerpo * 0.4f, juce::Colour (0xff1c1e22), c.x, c.y + rCuerpo, false));
    g.fillEllipse (cuerpo.reduced (2.5f));
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawEllipse (cuerpo.reduced (2.5f), 1.0f);

    // Marca del valor
    const float ang = a0 + (a1 - a0) * valor;
    const juce::Point<float> p1 (c.x + std::sin (ang) * (rCuerpo - 4.0f), c.y - std::cos (ang) * (rCuerpo - 4.0f));
    const juce::Point<float> p0 (c.x + std::sin (ang) * (rCuerpo - 10.0f), c.y - std::cos (ang) * (rCuerpo - 10.0f));
    g.setColour (apagado ? color::gris : col.brighter (0.3f));
    g.drawLine ({ p0, p1 }, 2.0f);

    if (texto.isNotEmpty())
    {
        g.setColour (apagado ? color::gris : color::tiza);
        g.setFont (maquina (std::max (10.0f, rCuerpo * 0.42f), true));
        g.drawText (texto, cuerpo, juce::Justification::centred, false);
    }
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float radio = std::min (r.getWidth(), r.getHeight()) * 0.5f - 4.0f;
    const auto c = r.getCentre();
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const auto acento = juce::Colour ((juce::uint32) (juce::int64) s.getProperties().getWithDefault ("acento", (juce::int64) color::rojo.getARGB()));
    const bool activo = s.isEnabled();
    const auto col = activo ? acento : color::gris.withAlpha (0.6f);

    const float centro = bipolar ? (a0 + a1) * 0.5f : a0;
    const float ang = a0 + (a1 - a0) * pos;
    const float desplazado = std::abs (ang - centro);

    if (activo && desplazado > 0.05f)
        dibujarHalo (g, c, radio * 1.45f, col, 0.10f + 0.12f * desplazado / (a1 - a0));

    juce::Path pista, arco;
    pista.addCentredArc (c.x, c.y, radio, radio, 0.0f, a0, a1, true);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.strokePath (pista, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (desplazado > 0.01f)
    {
        arco.addCentredArc (c.x, c.y, radio, radio, 0.0f, std::min (centro, ang), std::max (centro, ang), true);
        if (activo)
        {
            g.setColour (col.withAlpha (0.25f));
            g.strokePath (arco, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (col);
        g.strokePath (arco, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    if (bipolar)
    {
        g.setColour (color::gris.withAlpha (0.7f));
        g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre ({ c.x, c.y - radio - 5.0f }));
    }

    const float rCuerpo = radio - 6.0f;
    auto cuerpo = juce::Rectangle<float> (rCuerpo * 2.0f, rCuerpo * 2.0f).withCentre (c);
    dibujarSombra (g, cuerpo, rCuerpo, 0.9f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3d44), c.x, cuerpo.getY(), juce::Colour (0xff15171a), c.x, cuerpo.getBottom(), false));
    g.fillEllipse (cuerpo);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2d33), c.x, c.y - rCuerpo * 0.4f, juce::Colour (0xff1c1e22), c.x, c.y + rCuerpo, false));
    g.fillEllipse (cuerpo.reduced (2.0f));
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawEllipse (cuerpo.reduced (2.0f), 1.0f);

    const juce::Point<float> p1 (c.x + std::sin (ang) * (rCuerpo - 3.0f), c.y - std::cos (ang) * (rCuerpo - 3.0f));
    const juce::Point<float> p0 (c.x + std::sin (ang) * (rCuerpo * 0.35f), c.y - std::cos (ang) * (rCuerpo * 0.35f));
    g.setColour (activo ? color::tiza : color::gris);
    g.drawLine ({ p0, p1 }, 2.0f);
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
    g.drawFittedText (t, getLocalBounds(), juce::Justification::topLeft, lineas, 1.0f);
}

void BotonRedondo::setEncendido (bool e, bool animar)
{
    encendido = e;
    if (e && animar) startTimerHz (30);
    else stopTimer();
    repaint();
}

void BotonRedondo::paintButton (juce::Graphics& g, bool resaltado, bool apretado)
{
    const auto r = getLocalBounds().toFloat();
    const float radio = std::min (r.getWidth(), r.getHeight()) * 0.5f - 24.0f; // margen para el halo
    const auto c = r.getCentre();
    const float pulso = encendido ? 0.5f + 0.5f * std::sin (fase * 6.0f) : 0.0f;

    dibujarHalo (g, c, radio + 22.0f, color::rojo, encendido ? 0.22f + 0.15f * pulso : (resaltado ? 0.16f : 0.1f));

    // Aro
    juce::Path aro;
    aro.addCentredArc (c.x, c.y, radio, radio, 0.0f, 0.0f, juce::MathConstants<float>::twoPi, true);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.strokePath (aro, juce::PathStrokeType (4.0f));
    if (encendido)
    {
        // Tramos que giran, como un radar
        for (int k = 0; k < 3; ++k)
        {
            juce::Path tramo;
            const float ini = fase * 2.0f + (float) k * juce::MathConstants<float>::twoPi / 3.0f;
            tramo.addCentredArc (c.x, c.y, radio, radio, 0.0f, ini, ini + 1.2f, true);
            g.setColour (color::rojo.withAlpha (0.3f));
            g.strokePath (tramo, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (color::rojo);
            g.strokePath (tramo, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    else
    {
        g.setColour (color::rojo.withAlpha (isEnabled() ? (resaltado ? 0.95f : 0.75f) : 0.3f));
        g.strokePath (aro, juce::PathStrokeType (2.5f));
    }

    // Cuerpo
    auto cuerpo = juce::Rectangle<float> ((radio - 12.0f) * 2.0f, (radio - 12.0f) * 2.0f).withCentre (c);
    if (apretado)
        cuerpo = cuerpo.reduced (1.5f);
    dibujarSombra (g, cuerpo, cuerpo.getWidth() * 0.5f, apretado ? 0.5f : 1.2f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff383b42), c.x, cuerpo.getY(), juce::Colour (0xff141619), c.x, cuerpo.getBottom(), false));
    g.fillEllipse (cuerpo);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff272a30), c.x, cuerpo.getY(), juce::Colour (0xff1a1c20), c.x, cuerpo.getBottom(), false));
    g.fillEllipse (cuerpo.reduced (3.0f));
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawEllipse (cuerpo.reduced (3.0f), 1.0f);

    g.setColour (isEnabled() ? (encendido ? color::rojo.brighter (0.2f) : color::tiza) : color::gris);
    g.setFont (rotulo (std::max (12.0f, radio * 0.2f)));
    g.drawText (textoA, cuerpo.withTrimmedBottom (cuerpo.getHeight() * 0.18f), juce::Justification::centred, false);
    g.setColour (color::gris);
    g.setFont (maquina (std::max (10.0f, radio * 0.13f)));
    g.drawText (textoB, cuerpo.withTrimmedTop (cuerpo.getHeight() * 0.36f), juce::Justification::centred, false);
}

void Plaquita::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (color::hundido);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (color::manilaOscuro);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    auto punto = juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ r.getX() + 12.0f, r.getCentreY() });
    g.setColour (color::cinta);
    g.fillEllipse (punto);
    g.setColour (color::tinta);
    g.setFont (rotulo (10.0f));
    g.drawText (texto, r.withTrimmedLeft (20.0f).withTrimmedRight (10.0f), juce::Justification::centred, true);
}

} // namespace culpable::estilo
