#include "Estilo.h"

#include "Ajustes.h"

#include <BinaryData.h>

namespace culpable::estilo
{

// =============================================================================
// Tema

namespace
{
bool oscuroActivo = false;
bool cargado = false;
int version = 0;

juce::Colour rgb (juce::uint32 c) { return juce::Colour (0xff000000 | c); }

void cargarClaro()
{
    using namespace color;
    fondo = rgb (0xf4f4f1);
    panel = rgb (0xe8eaf6);
    brilloA = rgb (0xb4c0ff);
    brilloB = rgb (0xdccdfa);
    brilloC = rgb (0xf6f7ff);
    superficie = rgb (0xffffff);
    superficie2 = rgb (0xeeeff5);
    linea = rgb (0xdfe0ea);
    texto = rgb (0x17192f);
    suave = rgb (0x5d6079);
    tinta = rgb (0x1c1e3c);
    sobreTinta = rgb (0xf4f4fb);
    sobreTintaSuave = rgb (0xb7b9d4);
    cta = rgb (0x1c1e3c);
    sobreCta = rgb (0xf4f4fb);
    vidrio = juce::Colours::white.withAlpha (0.64f);
    sombra = juce::Colour (38, 42, 110).withAlpha (0.28f);
    rojo = rgb (0xcc3527);
    verde = rgb (0x0f7a45);
    ambar = rgb (0xb87a00);
    azul = rgb (0x2b4bff);
    violeta = rgb (0x6a35d9);
    naranja = rgb (0xd9661a);
}

void cargarOscuro()
{
    using namespace color;
    fondo = rgb (0x0b0d1c);
    panel = rgb (0x12142a);
    brilloA = rgb (0x283a9e);
    brilloB = rgb (0x3c2b74);
    brilloC = rgb (0x181b33);
    superficie = rgb (0x171a30);
    superficie2 = rgb (0x22264a);
    linea = rgb (0x2a2f52);
    texto = rgb (0xeef0ff);
    suave = rgb (0xa6aacb);
    tinta = rgb (0x272b5e);
    sobreTinta = rgb (0xeef0ff);
    sobreTintaSuave = rgb (0xb3b7dc);
    cta = rgb (0xeef0ff);
    sobreCta = rgb (0x15172e);
    vidrio = juce::Colour (26, 28, 52).withAlpha (0.6f);
    sombra = juce::Colours::black.withAlpha (0.55f);
    rojo = rgb (0xff5d4d);
    verde = rgb (0x3ccf86);
    ambar = rgb (0xf0b43c);
    azul = rgb (0x8196ff);
    violeta = rgb (0xa78bfa);
    naranja = rgb (0xff8a4c);
}
} // namespace

Tema temaElegido()
{
    const auto t = ajustes().getValue ("tema", "sistema");
    return t == "claro" ? Tema::claro : t == "oscuro" ? Tema::oscuro : Tema::sistema;
}

void elegirTema (Tema t)
{
    ajustes().setValue ("tema", t == Tema::claro ? "claro" : t == Tema::oscuro ? "oscuro" : "sistema");
    ajustes().saveIfNeeded();
    aplicarTema();
}

bool aplicarTema()
{
    const auto t = temaElegido();
    const bool oscuro = t == Tema::oscuro || (t == Tema::sistema && juce::Desktop::getInstance().isDarkModeActive());
    if (cargado && oscuro == oscuroActivo)
        return false;
    cargado = true;
    oscuroActivo = oscuro;
    if (oscuro) cargarOscuro();
    else cargarClaro();
    ++version;
    return true;
}

bool temaOscuro() { return oscuroActivo; }
int versionTema() { return version; }

// =============================================================================
// Letra

juce::Font fuente (float px, Peso peso)
{
    static juce::Typeface::Ptr regular = juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf, BinaryData::InterRegular_ttfSize);
    static juce::Typeface::Ptr medio = juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_ttf, BinaryData::InterMedium_ttfSize);
    static juce::Typeface::Ptr semi = juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize);
    const auto& tf = peso == Peso::semi ? semi : peso == Peso::medio ? medio : regular;
    return juce::Font (juce::FontOptions (tf).withPointHeight (px));
}

// =============================================================================
// Botones

void setTono (juce::Button& b, Tono t)
{
    b.getProperties().set ("tono", (int) t);
    b.repaint();
}

static Tono tonoDe (const juce::Button& b)
{
    return (Tono) (int) b.getProperties().getWithDefault ("tono", (int) Tono::normal);
}

static bool enTinta (const juce::Button& b)
{
    return (bool) b.getProperties().getWithDefault ("enTinta", false);
}

LookAndFeel::LookAndFeel()
{
    aplicarTema();
    aplicarColores();
}

void LookAndFeel::aplicarColores()
{
    using namespace color;
    setColour (juce::ResizableWindow::backgroundColourId, fondo);
    setColour (juce::TextButton::buttonColourId, superficie);
    setColour (juce::TextButton::buttonOnColourId, cta);
    setColour (juce::TextButton::textColourOffId, texto);
    setColour (juce::TextButton::textColourOnId, sobreCta);
    setColour (juce::Label::textColourId, texto);
    setColour (juce::ComboBox::backgroundColourId, superficie);
    setColour (juce::ComboBox::textColourId, texto);
    setColour (juce::ComboBox::outlineColourId, linea);
    setColour (juce::ComboBox::arrowColourId, suave);
    setColour (juce::PopupMenu::backgroundColourId, superficie);
    setColour (juce::PopupMenu::textColourId, texto);
    setColour (juce::PopupMenu::headerTextColourId, suave);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, superficie2);
    setColour (juce::PopupMenu::highlightedTextColourId, texto);
    setColour (juce::TextEditor::backgroundColourId, superficie2);
    setColour (juce::TextEditor::textColourId, texto);
    setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextEditor::focusedOutlineColourId, azul);
    setColour (juce::TextEditor::highlightColourId, azul.withAlpha (0.25f));
    setColour (juce::TextEditor::highlightedTextColourId, texto);
    setColour (juce::CaretComponent::caretColourId, azul);
    setColour (juce::ToggleButton::textColourId, texto);
    setColour (juce::ToggleButton::tickColourId, cta);
    setColour (juce::ToggleButton::tickDisabledColourId, suave);
    setColour (juce::Slider::thumbColourId, superficie);
    setColour (juce::Slider::trackColourId, rojo);
    setColour (juce::Slider::backgroundColourId, superficie2);
    setColour (juce::ScrollBar::thumbColourId, suave.withAlpha (0.45f));
    setColour (juce::TooltipWindow::backgroundColourId, tinta);
    setColour (juce::TooltipWindow::textColourId, sobreTinta);
    setColour (juce::TooltipWindow::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::backgroundWhenEditingColourId, superficie2);
    setColour (juce::Label::textWhenEditingColourId, texto);
    setColour (juce::Label::outlineWhenEditingColourId, azul);
}

juce::Typeface::Ptr LookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        return fuente (14.0f, f.isBold() ? Peso::semi : Peso::regular).getTypefacePtr();
    return LookAndFeel_V4::getTypefaceForFont (f);
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int alto)
{
    return fuente (juce::jlimit (11.5f, 14.0f, (float) alto * 0.42f), Peso::medio);
}

juce::Font LookAndFeel::getLabelFont (juce::Label& l) { return l.getFont(); }
juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox&) { return fuente (13.0f); }
juce::Font LookAndFeel::getPopupMenuFont() { return fuente (13.5f); }

juce::Rectangle<int> LookAndFeel::getTooltipBounds (const juce::String& t, juce::Point<int> pos, juce::Rectangle<int> pantalla)
{
    juce::AttributedString s;
    s.append (t, fuente (12.5f), color::sobreTinta);
    juce::TextLayout tl;
    tl.createLayoutWithBalancedLineLengths (s, 300.0f);
    const int w = (int) tl.getWidth() + 24, h = (int) tl.getHeight() + 16;
    return juce::Rectangle<int> (pos.x > pantalla.getCentreX() ? pos.x - (w + 12) : pos.x + 24,
                                 pos.y > pantalla.getCentreY() ? pos.y - (h + 6) : pos.y + 6, w, h)
        .constrainedWithin (pantalla);
}

void LookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& t, int w, int h)
{
    auto r = juce::Rectangle<float> ((float) w, (float) h);
    g.setColour (color::tinta);
    g.fillRoundedRectangle (r, 10.0f);
    juce::AttributedString s;
    s.append (t, fuente (12.5f), color::sobreTinta);
    juce::TextLayout tl;
    tl.createLayoutWithBalancedLineLengths (s, 300.0f);
    tl.draw (g, r.reduced (12.0f, 8.0f));
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool resaltado, bool apretado)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float radio = r.getHeight() * 0.5f;
    const auto tono = tonoDe (b);
    const bool tinta = enTinta (b);
    const bool on = b.getToggleState();

    juce::Colour fondo, borde = juce::Colours::transparentBlack;
    if (tinta)
    {
        if (on || tono == Tono::principal) fondo = color::sobreTinta;
        else if (tono == Tono::alerta) fondo = color::rojo;
        else fondo = color::sobreTinta.withAlpha (0.1f);
    }
    else if (on || tono == Tono::principal) fondo = color::cta;
    else if (tono == Tono::alerta) fondo = color::rojo;
    else if (tono == Tono::suave) fondo = juce::Colours::transparentBlack;
    else
    {
        fondo = color::superficie;
        borde = color::linea;
    }

    if (! b.isEnabled())
    {
        fondo = fondo.withMultipliedAlpha (0.45f);
        borde = borde.withMultipliedAlpha (0.45f);
    }
    else if (apretado)
        fondo = fondo.isTransparent() ? color::superficie2 : fondo.interpolatedWith (color::texto, 0.12f);
    else if (resaltado)
        fondo = fondo.isTransparent() ? color::superficie2.withAlpha (0.7f)
              : (tono == Tono::normal && ! on && ! tinta) ? color::superficie2
                                                         : fondo.interpolatedWith (color::superficie, 0.1f);

    g.setColour (fondo);
    g.fillRoundedRectangle (r, radio);
    if (! borde.isTransparent())
    {
        g.setColour (borde);
        g.drawRoundedRectangle (r, radio, 1.0f);
    }
    if (b.hasKeyboardFocus (false))
    {
        g.setColour (color::azul);
        g.drawRoundedRectangle (r.reduced (-1.0f), radio + 1.0f, 2.0f);
    }
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const auto tono = tonoDe (b);
    const bool tinta = enTinta (b);
    const bool on = b.getToggleState();
    juce::Colour c;
    if (tinta) c = (on || tono == Tono::principal) ? color::tinta : tono == Tono::alerta ? juce::Colours::white : color::sobreTinta;
    else if (on || tono == Tono::principal) c = color::sobreCta;
    else if (tono == Tono::alerta) c = juce::Colours::white;
    else c = color::texto;
    if (! b.isEnabled())
        c = c.withMultipliedAlpha (tinta || on || tono != Tono::normal ? 0.6f : 0.45f);

    g.setColour (c);
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (std::min (12, b.getWidth() / 8), 0), juce::Justification::centred, 1, 0.85f);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool resaltado, bool)
{
    // Interruptor píldora + texto
    auto r = b.getLocalBounds().toFloat();
    auto llave = r.removeFromLeft (34.0f).withSizeKeepingCentre (32.0f, 18.0f);
    const bool on = b.getToggleState();
    const auto textoC = b.findColour (juce::ToggleButton::textColourId);
    g.setColour (on ? color::cta : color::superficie2.interpolatedWith (color::suave, resaltado ? 0.3f : 0.18f));
    g.fillRoundedRectangle (llave, 9.0f);
    const float d = 14.0f;
    auto perilla = juce::Rectangle<float> (d, d).withCentre ({ on ? llave.getRight() - 9.0f : llave.getX() + 9.0f, llave.getCentreY() });
    g.setColour (on ? color::sobreCta : color::superficie);
    g.fillEllipse (perilla);
    if (! b.isEnabled())
        g.setOpacity (0.5f);
    g.setColour (textoC.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
    g.setFont (fuente (13.0f, Peso::medio));
    g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (8.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c)
{
    auto r = juce::Rectangle<float> ((float) w, (float) h).reduced (0.5f);
    const float radio = juce::jmin (r.getHeight() * 0.5f, 18.0f);
    g.setColour (c.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, radio);
    g.setColour (c.hasKeyboardFocus (true) ? color::azul : (c.isMouseOver (true) ? color::suave.withAlpha (0.5f) : color::linea));
    g.drawRoundedRectangle (r, radio, 1.0f);

    const float cx = r.getRight() - 18.0f, cy = r.getCentreY();
    juce::Path flecha;
    flecha.startNewSubPath (cx - 4.5f, cy - 2.0f);
    flecha.lineTo (cx, cy + 2.5f);
    flecha.lineTo (cx + 4.5f, cy - 2.0f);
    g.setColour (c.findColour (juce::ComboBox::arrowColourId).withMultipliedAlpha (c.isEnabled() ? 1.0f : 0.4f));
    g.strokePath (flecha, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& c, juce::Label& l)
{
    l.setBounds (12, 1, c.getWidth() - 36, c.getHeight() - 2);
    l.setFont (getComboBoxFont (c));
}

void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (color::superficie);
    g.setColour (color::linea);
    g.drawRect (0, 0, w, h, 1);
}

void LookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& t)
{
    g.setColour (t.findColour (juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle (juce::Rectangle<float> ((float) w, (float) h), kRadioCampo);
}

void LookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& t)
{
    if (t.hasKeyboardFocus (true) && ! t.isReadOnly())
    {
        g.setColour (t.findColour (juce::TextEditor::focusedOutlineColourId));
        g.drawRoundedRectangle (juce::Rectangle<float> ((float) w, (float) h).reduced (1.0f), kRadioCampo, 1.6f);
    }
    else if (! t.isMultiLine())
    {
        // Los campos de una línea van como los combos: píldora blanca con borde fino.
        g.setColour (color::linea);
        g.drawRoundedRectangle (juce::Rectangle<float> ((float) w, (float) h).reduced (0.5f), std::min (kRadioCampo, (float) h * 0.5f), 1.0f);
    }
}

void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                    juce::Slider::SliderStyle estilo, juce::Slider& s)
{
    if (estilo == juce::Slider::LinearHorizontal)
    {
        // Control horizontal de "cuánto se baja": píldora fina, lo bajado en rojo desde la derecha.
        const float cy = (float) y + (float) h * 0.5f;
        auto pista = juce::Rectangle<float> ((float) x, cy - 2.5f, (float) w, 5.0f);
        g.setColour (color::superficie2.interpolatedWith (color::suave, 0.12f));
        g.fillRoundedRectangle (pista, 2.5f);
        const float topeX = (float) s.getPositionOfValue (s.getMaximum());
        if (pos < topeX - 1.0f)
        {
            g.setColour (color::rojo.withMultipliedAlpha (s.isEnabled() ? 0.9f : 0.4f));
            g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (pos, pista.getY(), topeX, pista.getBottom()), 2.5f);
        }
        auto perilla = juce::Rectangle<float> (16.0f, 16.0f).withCentre ({ pos, cy });
        juce::Path p;
        p.addEllipse (perilla);
        juce::DropShadow (color::sombra, 6, { 0, 2 }).drawForPath (g, p);
        g.setColour (s.isEnabled() ? color::superficie : color::superficie2);
        g.fillPath (p);
        g.setColour (s.isMouseOverOrDragging() ? color::suave : color::linea.interpolatedWith (color::suave, 0.25f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
        return;
    }
    if (estilo != juce::Slider::LinearVertical)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, estilo, s);
        return;
    }

    // Fader: una pista fina, lo que se baja en rojo y una perilla píldora.
    const float cx = (float) x + (float) w * 0.5f;
    g.setColour (color::superficie2.interpolatedWith (color::suave, 0.12f));
    g.fillRoundedRectangle (cx - 2.5f, (float) y, 5.0f, (float) h, 2.5f);

    g.setColour (color::suave.withAlpha (0.35f));
    for (double db = s.getMinimum(); db <= s.getMaximum() + 0.01; db += 6.0)
    {
        const float yy = (float) s.getPositionOfValue (db);
        g.fillRect (cx - 11.0f, yy - 0.5f, 4.0f, 1.0f);
        g.fillRect (cx + 7.0f, yy - 0.5f, 4.0f, 1.0f);
    }

    const float topeY = (float) s.getPositionOfValue (s.getMaximum());
    if (pos > topeY + 1.0f)
    {
        g.setColour (color::rojo.withMultipliedAlpha (s.isEnabled() ? 0.9f : 0.4f));
        g.fillRoundedRectangle (cx - 2.5f, topeY, 5.0f, pos - topeY, 2.5f);
    }

    auto perilla = juce::Rectangle<float> (26.0f, 14.0f).withCentre ({ cx, pos });
    juce::Path p;
    p.addRoundedRectangle (perilla, 7.0f);
    juce::DropShadow (color::sombra, 6, { 0, 2 }).drawForPath (g, p);
    g.setColour (color::superficie);
    g.fillPath (p);
    g.setColour (s.isMouseOverOrDragging() ? color::suave : color::linea.interpolatedWith (color::suave, 0.25f));
    g.strokePath (p, juce::PathStrokeType (1.0f));
    g.setColour (pos > topeY + 1.0f ? color::rojo : color::suave);
    g.fillRoundedRectangle (perilla.withSizeKeepingCentre (12.0f, 2.0f), 1.0f);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float d = std::min (r.getWidth(), r.getHeight());
    auto c = r.withSizeKeepingCentre (d, d);
    const auto centro = c.getCentre();
    const float radioArco = d * 0.5f - 2.0f;
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    auto acento = color::cta;
    if (s.getProperties().contains ("acento"))
        acento = juce::Colour ((juce::uint32) (juce::int64) s.getProperties()["acento"]);
    if (! s.isEnabled())
        acento = acento.withMultipliedAlpha (0.4f);

    // Riel
    juce::Path riel;
    riel.addCentredArc (centro.x, centro.y, radioArco, radioArco, 0.0f, a0, a1, true);
    g.setColour (color::superficie2.interpolatedWith (color::suave, 0.15f));
    g.strokePath (riel, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Valor
    const float angulo = a0 + pos * (a1 - a0);
    const float desde = bipolar ? (a0 + a1) * 0.5f : a0;
    if (std::abs (angulo - desde) > 0.01f)
    {
        juce::Path arco;
        arco.addCentredArc (centro.x, centro.y, radioArco, radioArco, 0.0f, std::min (desde, angulo), std::max (desde, angulo), true);
        g.setColour (acento);
        g.strokePath (arco, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Cuerpo
    auto cuerpo = c.reduced (d * 0.2f);
    juce::Path pc;
    pc.addEllipse (cuerpo);
    juce::DropShadow (color::sombra.withMultipliedAlpha (0.7f), 6, { 0, 2 }).drawForPath (g, pc);
    g.setColour (color::superficie);
    g.fillPath (pc);
    g.setColour (s.isMouseOverOrDragging() ? color::suave.withAlpha (0.6f) : color::linea);
    g.strokePath (pc, juce::PathStrokeType (1.0f));

    // Indicador
    const float ri = cuerpo.getWidth() * 0.5f;
    const juce::Point<float> p0 (centro.x + std::sin (angulo) * ri * 0.25f, centro.y - std::cos (angulo) * ri * 0.25f);
    const juce::Point<float> p1 (centro.x + std::sin (angulo) * ri * 0.78f, centro.y - std::cos (angulo) * ri * 0.78f);
    g.setColour (color::texto);
    g.drawLine ({ p0, p1 }, 2.0f);
}

void LookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                 int thumbPos, int thumbSize, bool resaltado, bool apretado)
{
    juce::Rectangle<float> pista ((float) x, (float) y, (float) w, (float) h);
    g.setColour (color::superficie2.withAlpha (0.8f));
    g.fillRoundedRectangle (vertical ? pista.withSizeKeepingCentre (4.0f, pista.getHeight()) : pista.withSizeKeepingCentre (pista.getWidth(), 4.0f), 2.0f);
    auto t = vertical ? juce::Rectangle<float> ((float) x, (float) thumbPos, (float) w, (float) thumbSize)
                      : juce::Rectangle<float> ((float) thumbPos, (float) y, (float) thumbSize, (float) h);
    t = vertical ? t.withSizeKeepingCentre (6.0f, t.getHeight()) : t.withSizeKeepingCentre (t.getWidth(), 6.0f);
    g.setColour (color::suave.withAlpha (apretado ? 0.75f : resaltado ? 0.6f : 0.4f));
    g.fillRoundedRectangle (t, 3.0f);
}

// =============================================================================
// Piezas de dibujo

namespace
{
/** Mancha elíptica que se desvanece: radial-gradient(rx ry at cx cy, c 0%, transparent hasta) */
void mancha (juce::Graphics& g, juce::Rectangle<float> r, float cx, float cy, float rx, float ry, juce::Colour c, float hasta)
{
    juce::ColourGradient gr (c, 0.0f, 0.0f, c.withAlpha (0.0f), hasta, 0.0f, true);
    gr.addColour (hasta * 0.5, c.withMultipliedAlpha (0.55f));
    juce::FillType ft (gr);
    ft.transform = juce::AffineTransform::scale (r.getWidth() * rx, r.getHeight() * ry)
                       .translated (r.getX() + r.getWidth() * cx, r.getY() + r.getHeight() * cy);
    g.setFillType (ft);
    g.fillRect (r);
}

juce::Path redondeado (juce::Rectangle<float> r, float radio)
{
    juce::Path p;
    p.addRoundedRectangle (r, radio);
    return p;
}
} // namespace

void dibujarFondo (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (color::fondo);
    g.fillRect (r);
    g.saveState();
    mancha (g, r, 0.92f, -0.05f, 0.45f, 0.55f, color::brilloB.withMultipliedAlpha (temaOscuro() ? 0.45f : 0.35f), 1.0f);
    mancha (g, r, 0.05f, 1.05f, 0.5f, 0.6f, color::brilloA.withMultipliedAlpha (temaOscuro() ? 0.35f : 0.28f), 1.0f);
    g.restoreState();
}

void dibujarAurora (juce::Graphics& g, juce::Rectangle<float> r, float radio)
{
    g.saveState();
    g.reduceClipRegion (redondeado (r, radio));
    g.setColour (color::panel);
    g.fillRect (r);
    mancha (g, r, 0.12f, 0.18f, 0.55f, 0.70f, color::brilloC, 0.62f);
    mancha (g, r, 0.88f, 0.12f, 0.50f, 0.60f, color::brilloB, 0.66f);
    mancha (g, r, 0.50f, 1.12f, 0.75f, 0.80f, color::brilloA, 0.72f);
    g.restoreState();
}

void dibujarTarjeta (juce::Graphics& g, juce::Rectangle<float> r, float radio)
{
    auto p = redondeado (r, radio);
    juce::DropShadow (color::sombra.withMultipliedAlpha (0.45f), 18, { 0, 6 }).drawForPath (g, redondeado (r.reduced (6.0f, 4.0f), radio));
    g.setColour (color::superficie);
    g.fillPath (p);
    if (temaOscuro())
    {
        g.setColour (color::linea.withAlpha (0.7f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }
}

void dibujarTarjetaTinta (juce::Graphics& g, juce::Rectangle<float> r, float radio)
{
    juce::DropShadow (color::sombra.withMultipliedAlpha (0.6f), 20, { 0, 8 }).drawForPath (g, redondeado (r.reduced (8.0f, 4.0f), radio));
    g.setColour (color::tinta);
    g.fillRoundedRectangle (r, radio);
    // Un brillo azul muy suave abajo, como los paneles de la web
    g.saveState();
    g.reduceClipRegion (redondeado (r, radio));
    mancha (g, r, 0.85f, 1.1f, 0.7f, 0.6f, color::brilloA.withAlpha (temaOscuro() ? 0.35f : 0.22f), 0.9f);
    g.restoreState();
}

void dibujarVidrio (juce::Graphics& g, juce::Rectangle<float> r, float radio)
{
    juce::DropShadow (color::sombra.withMultipliedAlpha (0.4f), 14, { 0, 5 }).drawForPath (g, redondeado (r.reduced (4.0f, 2.0f), radio));
    g.setColour (color::vidrio);
    g.fillRoundedRectangle (r, radio);
    g.setColour (temaOscuro() ? juce::Colours::white.withAlpha (0.1f) : juce::Colours::white.withAlpha (0.9f));
    g.drawRoundedRectangle (r.reduced (0.5f), radio, 1.0f);
}

void dibujarSombra (juce::Graphics& g, juce::Rectangle<float> r, float radio, float fuerza)
{
    juce::DropShadow (color::sombra.withMultipliedAlpha (0.5f * fuerza), 12, { 0, 4 }).drawForPath (g, redondeado (r.reduced (3.0f, 2.0f), radio));
}

void dibujarPantalla (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour brillo, float radio)
{
    g.setColour (color::superficie2);
    g.fillRoundedRectangle (r, radio);
    if (! brillo.isTransparent())
    {
        g.saveState();
        g.reduceClipRegion (redondeado (r, radio));
        mancha (g, r, 0.5f, 1.0f, 0.8f, 1.1f, brillo, 0.9f);
        g.restoreState();
    }
    g.setColour (color::linea.withAlpha (0.8f));
    g.drawRoundedRectangle (r.reduced (0.5f), radio, 1.0f);
}

void dibujarModulo (juce::Graphics& g, juce::Rectangle<float> r, float radio)
{
    g.setColour (color::superficie2.withAlpha (temaOscuro() ? 0.6f : 0.55f));
    g.fillRoundedRectangle (r, radio);
}

void dibujarHalo (juce::Graphics& g, juce::Point<float> c, float radio, juce::Colour col, float alfa)
{
    g.setGradientFill (juce::ColourGradient (col.withAlpha (alfa * (temaOscuro() ? 1.0f : 0.6f)), c.x, c.y,
                                             col.withAlpha (0.0f), c.x + radio, c.y, true));
    g.fillEllipse (juce::Rectangle<float> (radio * 2.0f, radio * 2.0f).withCentre (c));
}

void dibujarTituloTarjeta (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, const juce::String& nota, juce::Colour c)
{
    const auto col = c.isTransparent() ? color::texto : c;
    g.setColour (col);
    const auto f = fuente (15.0f, Peso::semi);
    g.setFont (f);
    g.drawText (t, r, juce::Justification::centredLeft, true);
    if (nota.isNotEmpty())
    {
        const float w = juce::TextLayout::getStringWidth (f, t);
        g.setColour (col.withMultipliedAlpha (0.6f));
        g.setFont (fuente (13.0f));
        g.drawText (nota, r.withTrimmedLeft (w + 10.0f), juce::Justification::centredLeft, true);
    }
}

float anchoEtiqueta (const juce::String& texto, float alto)
{
    return juce::TextLayout::getStringWidth (fuente (alto * 0.52f, Peso::semi), texto) + alto * 0.95f;
}

float dibujarEtiqueta (juce::Graphics& g, juce::Point<float> izq, const juce::String& texto, juce::Colour c, bool llena, float alto)
{
    const float w = anchoEtiqueta (texto, alto);
    auto r = juce::Rectangle<float> (izq.x, izq.y - alto * 0.5f, w, alto);
    g.setColour (llena ? c : c.withAlpha (temaOscuro() ? 0.2f : 0.12f));
    g.fillRoundedRectangle (r, alto * 0.5f);
    g.setColour (llena ? (c.getPerceivedBrightness() > 0.6f ? color::tinta : juce::Colours::white)
                       : (temaOscuro() ? c.brighter (0.25f) : c.darker (0.15f)));
    g.setFont (fuente (alto * 0.52f, Peso::semi));
    g.drawText (texto, r, juce::Justification::centred, false);
    return w;
}

void dibujarLed (juce::Graphics& g, juce::Point<float> c, juce::Colour col, float d)
{
    g.setColour (col.withAlpha (0.22f));
    g.fillEllipse (juce::Rectangle<float> (d * 2.0f, d * 2.0f).withCentre (c));
    g.setColour (col);
    g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (c));
}

void dibujarMarca (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& pieza)
{
    // Ícono: la lupa sobre el espectro, con la barra culpable en rojo (public/plugins/culpable/logo.svg)
    const float s = r.getHeight();
    auto icono = r.removeFromLeft (s).reduced (1.0f);
    g.setColour (color::tinta);
    g.fillRoundedRectangle (icono, s * 0.24f);
    const float k = icono.getWidth() / 600.0f;
    auto P = [&] (float x, float y) { return juce::Point<float> (icono.getX() + x * k, icono.getY() + y * k); };
    g.setColour (color::sobreTinta.withAlpha (0.85f));
    const float barras[][2] = { { 160, 268 }, { 196, 222 }, { 268, 246 }, { 304, 286 } };
    for (auto& b : barras)
        g.fillRoundedRectangle (P (b[0], b[1]).x, P (b[0], b[1]).y, 24.0f * k, (368.0f - b[1]) * k, 4.0f * k);
    g.setColour (juce::Colour (0xffe0483a));
    g.fillRoundedRectangle (P (232, 162).x, P (232, 162).y, 24.0f * k, 206.0f * k, 4.0f * k);
    g.setColour (color::sobreTinta);
    const auto c = P (262, 252);
    g.drawEllipse (juce::Rectangle<float> (256.0f * k, 256.0f * k).withCentre (c), 30.0f * k);
    g.drawLine (juce::Line<float> (P (356, 346), P (452, 442)), 46.0f * k);

    r.removeFromLeft (10.0f);
    const auto f = fuente (17.0f, Peso::semi);
    g.setColour (color::texto);
    g.setFont (f);
    g.drawText ("Culpable", r, juce::Justification::centredLeft, false);
    const float w = juce::TextLayout::getStringWidth (f, "Culpable");
    g.setColour (color::suave);
    g.setFont (fuente (17.0f));
    g.drawText (pieza, r.withTrimmedLeft (w + 7.0f), juce::Justification::centredLeft, false);
}

// =============================================================================
// Texto que aparece de a poco

MaquinaDeEscribir::MaquinaDeEscribir()
{
    setInterceptsMouseClicks (false, false);
}

void MaquinaDeEscribir::escribir (const juce::String& t)
{
    if (t == completo)
        return;
    // Si el texto nuevo sigue al anterior, sólo aparece lo que falta.
    visibles = t.startsWith (completo) ? completo.length() : 0;
    completo = t;
    if (sobrio)
        visibles = completo.length();
    else
        startTimerHz (60);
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
    visibles = std::min (completo.length(), visibles + 6);
    if (visibles >= completo.length())
        stopTimer();
    repaint();
}

namespace
{
/** toLowerCase depende del locale y en algunos sistemas deja las vocales con tilde en mayúscula. */
juce::String minusculas (const juce::String& t)
{
    const juce::String may = T ("ÁÉÍÓÚÑÜ"), min = T ("áéíóúñü");
    juce::String r;
    for (auto p = t.getCharPointer(); ! p.isEmpty(); ++p)
    {
        const auto ch = *p;
        const int i = may.indexOfChar (ch);
        r += i >= 0 ? min[i] : juce::CharacterFunctions::toLowerCase (ch);
    }
    return r;
}
} // namespace

void MaquinaDeEscribir::paint (juce::Graphics& g)
{
    const auto c = tintaFija ? tintaColor : sobreTinta ? color::sobreTinta : color::texto;
    const auto cSuave = sobreTinta ? color::sobreTintaSuave : color::suave;
    const auto visible = completo.substring (0, visibles);

    // Las líneas en mayúsculas (o que terminan en ":") son subtítulos: van en negrita.
    juce::AttributedString s;
    s.setLineSpacing (altoLetra * 0.35f);
    auto lineas = juce::StringArray::fromLines (visible);
    for (int i = 0; i < lineas.size(); ++i)
    {
        const auto& l = lineas[i];
        const bool subtitulo = l.trim().isNotEmpty() && (l == l.toUpperCase() || l.trimEnd().endsWithChar (':')) && l.containsAnyOf (T ("ABCDEFGHIJKLMNOPQRSTUVWXYZÁÉÍÓÚÑ"));
        const bool vineta = l.trimStart().startsWith (juce::String::fromUTF8 ("·")) || l.trimStart().startsWith ("-");
        juce::String txt = l;
        if (subtitulo && l == l.toUpperCase())
            txt = l.substring (0, 1) + minusculas (l.substring (1));
        s.append (txt + (i < lineas.size() - 1 ? "\n" : ""),
                  fuente (altoLetra, subtitulo ? Peso::semi : Peso::regular),
                  vineta ? c.interpolatedWith (cSuave, 0.1f) : c);
    }
    juce::TextLayout tl;
    tl.createLayout (s, (float) getWidth());
    tl.draw (g, getLocalBounds().toFloat());
}

// =============================================================================

void Plaquita::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    dibujarVidrio (g, r, r.getHeight() * 0.5f);
    auto t = r.reduced (12.0f, 0.0f);
    if (! colorLed.isTransparent())
    {
        dibujarLed (g, { t.getX() + 4.0f, t.getCentreY() }, colorLed, 8.0f);
        t.removeFromLeft (16.0f);
    }
    g.setColour (color::texto);
    g.setFont (fuente (12.5f, Peso::medio));
    g.drawFittedText (texto, t.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

// =============================================================================

juce::Rectangle<float> Segmentos::zona (int i) const
{
    auto r = getLocalBounds().toFloat().reduced (4.0f);
    const float w = r.getWidth() / (float) juce::jmax (1, opciones.size());
    return { r.getX() + w * (float) i, r.getY(), w, r.getHeight() };
}

void Segmentos::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (color::superficie2.withAlpha (temaOscuro() ? 0.9f : 1.0f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    for (int i = 0; i < opciones.size(); ++i)
    {
        auto z = zona (i);
        if (i == elegida)
        {
            g.setColour (color::cta);
            g.fillRoundedRectangle (z, z.getHeight() * 0.5f);
        }
        else if (i == encima)
        {
            g.setColour (color::superficie.withAlpha (temaOscuro() ? 0.35f : 0.8f));
            g.fillRoundedRectangle (z, z.getHeight() * 0.5f);
        }
        g.setColour (i == elegida ? color::sobreCta : (i == encima ? color::texto : color::suave));
        g.setFont (fuente (13.0f, Peso::medio));
        g.drawFittedText (opciones[i], z.reduced (10.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
}

void Segmentos::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < opciones.size(); ++i)
        if (zona (i).contains (e.position) && i != elegida)
        {
            elegida = i;
            repaint();
            if (alElegir) alElegir (i);
        }
}

void Segmentos::mouseMove (const juce::MouseEvent& e)
{
    int nuevo = -1;
    for (int i = 0; i < opciones.size(); ++i)
        if (zona (i).contains (e.position))
            nuevo = i;
    if (nuevo != encima)
    {
        encima = nuevo;
        setTooltip (nuevo >= 0 && nuevo < notas.size() ? notas[nuevo] : juce::String());
        repaint();
    }
}

void Segmentos::mouseExit (const juce::MouseEvent&)
{
    encima = -1;
    repaint();
}

// =============================================================================

BotonAjustes::BotonAjustes()
{
    setButtonText ("Ajustes");
    setTooltip (T ("Tema y animaciones"));
    onClick = [this]
    {
        juce::PopupMenu m;
        const auto t = temaElegido();
        m.addSectionHeader ("Tema");
        m.addItem (1, T ("Como el sistema"), true, t == Tema::sistema);
        m.addItem (2, "Claro", true, t == Tema::claro);
        m.addItem (3, "Oscuro", true, t == Tema::oscuro);
        m.addSeparator();
        m.addItem (10, T ("Modo sobrio (sin animaciones)"), true, leerSobrio ? leerSobrio() : false);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (220),
                         [this, safe = juce::Component::SafePointer<BotonAjustes> (this)] (int id)
                         {
                             if (safe == nullptr || id == 0)
                                 return;
                             if (id >= 1 && id <= 3)
                             {
                                 elegirTema (id == 1 ? Tema::sistema : id == 2 ? Tema::claro : Tema::oscuro);
                                 if (alCambiarTema) alCambiarTema();
                             }
                             else if (id == 10 && alCambiarSobrio)
                                 alCambiarSobrio (! (leerSobrio ? leerSobrio() : false));
                         });
    };
}

} // namespace culpable::estilo
