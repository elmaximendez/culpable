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

/*  Iluminación suave. La escena tiene una sola fuente de luz: una lámpara cálida
    arriba, un poco a la izquierda del centro. Todo lo que está "sobre la mesa"
    (papeles, bolsas, botones) está más claro arriba que abajo y proyecta una
    sombra difusa hacia abajo. */
namespace luz
{
const juce::Colour calida { 0xffffd9a0 };
const juce::Colour fria { 0xffbfd8ff };
} // namespace luz

/** Fondo de la ventana con la luz de la lámpara, viñeta y un poco de grano.
    Se calcula una vez por tamaño y después sólo se copia. */
class Ambiente
{
public:
    /** Posición de la lámpara, relativa al área (x, y entre 0 y 1). */
    juce::Point<float> lampara { 0.42f, -0.1f };
    float intensidad = 1.0f;

    void dibujar (juce::Graphics& g, juce::Rectangle<int> area);

private:
    juce::Image cache;
    juce::Rectangle<int> areaCache;
    float escalaCache = 0.0f;
};

/** Sombra difusa debajo de un rectángulo (la luz viene de arriba). */
void sombraSuave (juce::Graphics& g, juce::Rectangle<float> r, float radio = 10.0f, float alfa = 0.5f, float caida = 4.0f);

/** Sombreado de una superficie iluminada desde arriba: brillo arriba, penumbra abajo y un filo de luz. */
void sombrear (juce::Graphics& g, juce::Rectangle<float> r, float esquina = 0.0f, float intensidad = 1.0f);

/** Halo de luz alrededor de un rectángulo (botones encendidos, selección). */
void resplandor (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float radio = 10.0f, float alfa = 0.35f);

/** Charco de luz: gradiente radial que se apaga hacia los bordes. */
void charcoDeLuz (juce::Graphics& g, juce::Rectangle<float> zona, juce::Point<float> centro, float radio,
                  juce::Colour c, float alfa);

/** Texto con un halo suave de su propio color. */
void textoConHalo (juce::Graphics& g, const juce::String& texto, juce::Rectangle<float> r, juce::Justification j,
                   juce::Colour c, float halo = 0.14f);

/** Barra de cabecera o de pie, con su sombra sobre el contenido. */
void dibujarBarra (juce::Graphics& g, juce::Rectangle<float> r, bool esCabecera);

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
