#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Comun.h"

/*  Estética policial: expedientes color manila, cinta amarilla, sellos rojos y
    máquina de escribir. Todo visual: Culpable nunca hace sonidos de interfaz. */

namespace culpable::estilo
{

namespace color
{
const juce::Colour fondo { 0xff15161a };
const juce::Colour pared { 0xff1f2126 };
const juce::Colour manila { 0xffdcc795 };
const juce::Colour manilaOscuro { 0xffb9a36f };
const juce::Colour tinta { 0xff1d1b18 };
const juce::Colour tiza { 0xffe9e6df };
const juce::Colour cinta { 0xfff2c400 };
const juce::Colour rojo { 0xffc0392b };
const juce::Colour verde { 0xff3e8e5a };
const juce::Colour gris { 0xff8a8f98 };
} // namespace color

inline juce::Font maquina (float alto, bool negrita = false)
{
   #if JUCE_LINUX
    const char* nombre = "DejaVu Sans Mono";
   #else
    const char* nombre = "Courier New";
   #endif
    return juce::Font (juce::FontOptions (nombre, alto, negrita ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font titulo (float alto)
{
    return juce::Font (juce::FontOptions (alto, juce::Font::bold));
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();

    juce::Font getTextButtonFont (juce::TextButton&, int alto) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool resaltado, bool apretado) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max,
                           juce::Slider::SliderStyle, juce::Slider&) override;
};

/** Cinta amarilla de "no pasar" alrededor de un rectángulo. */
void dibujarCinta (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& texto, float grosor = 16.0f);

/** Sello de goma (CULPABLE, CASO CERRADO, ...), rotado. */
void dibujarSello (juce::Graphics& g, juce::Rectangle<float> centro, const juce::String& texto,
                   juce::Colour c, float rotacion = -0.18f, float alfa = 0.9f);

/** Hoja de expediente color manila con una solapa. */
void dibujarExpediente (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& solapa = {});

/** Texto que se escribe letra por letra, como a máquina. */
class MaquinaDeEscribir : public juce::Component, private juce::Timer
{
public:
    MaquinaDeEscribir();
    void escribir (const juce::String& texto);
    void setSobrio (bool s);
    void setColorTinta (juce::Colour c) { tintaColor = c; repaint(); }
    void setAlto (float a) { altoLetra = a; repaint(); }
    const juce::String& texto() const { return completo; }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    juce::String completo;
    int visibles = 0;
    bool sobrio = false;
    float altoLetra = 14.0f;
    juce::Colour tintaColor { color::tinta };
};

/** Plaquita de modo: "Modo investigación" (sin ARA) o "Acceso directo" (con ARA, v2). */
class Plaquita : public juce::Component
{
public:
    void setTexto (const juce::String& t) { texto = t; repaint(); }
    void paint (juce::Graphics&) override;

private:
    juce::String texto;
};

} // namespace culpable::estilo
