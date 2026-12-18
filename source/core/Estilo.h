#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Comun.h"

/*  Estética policial, de noche: sala de interrogatorios a oscuras, tarjetas con
    sombra suave, un solo acento rojo (los sellos) y ámbar de la cinta para lo que
    hay que mirar. Letra de máquina para los datos. Todo visual: Culpable nunca hace
    sonidos de interfaz. */

namespace culpable::estilo
{

namespace color
{
const juce::Colour fondo { 0xff0d0e11 };        // la sala, casi negra
const juce::Colour pared { 0xff14161a };        // cabecera y pie
const juce::Colour manila { 0xff1c1f25 };       // tarjetas y botones (antes papel manila)
const juce::Colour manilaOscuro { 0xff2b2f37 }; // bordes de tarjeta
const juce::Colour tinta { 0xffd8d4cb };        // texto sobre tarjeta
const juce::Colour tiza { 0xffeeebe4 };         // texto principal
const juce::Colour negro { 0xff111111 };        // texto sobre cinta o sellos claros
const juce::Colour cinta { 0xffe9b72a };
const juce::Colour rojo { 0xffd9483b };
const juce::Colour verde { 0xff4caf74 };
const juce::Colour gris { 0xff7b808a };
const juce::Colour hundido { 0xff0a0b0d };      // campos de texto y pistas de fader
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

/** Rótulo chico en mayúsculas, con aire entre letras. */
inline juce::Font rotulo (float alto)
{
    return titulo (alto).withExtraKerningFactor (0.12f);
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
    void drawComboBox (juce::Graphics&, int w, int h, bool abajo, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool resaltado, bool apretado) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbPos, int thumbSize, bool over, bool down) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    /** Perilla de consola. Con la propiedad "bipolar" el arco sale del centro (para ±dB);
        con "acento" (un color en ARGB) el arco toma ese color. */
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
};

/** Cinta amarilla de "no pasar" alrededor de un rectángulo. */
void dibujarCinta (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& texto, float grosor = 16.0f);

/** Sello de goma (CULPABLE, CASO CERRADO, ...), rotado. */
void dibujarSello (juce::Graphics& g, juce::Rectangle<float> centro, const juce::String& texto,
                   juce::Colour c, float rotacion = -0.18f, float alfa = 0.9f);

/** Sombra suave debajo de un rectángulo redondeado. */
void dibujarSombra (juce::Graphics& g, juce::Rectangle<float> r, float radio = 10.0f, float fuerza = 1.0f);

/** Tarjeta oscura con sombra, un brillo arriba y borde fino. */
void dibujarTarjeta (juce::Graphics& g, juce::Rectangle<float> r, float radio = 10.0f);

/** Tarjeta de expediente con un rótulo arriba (marquita roja + texto en mayúsculas). */
void dibujarExpediente (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& solapa = {});

// --- Consola: pantalla de vidrio arriba, chasis con módulos abajo --------------

/** Pantalla de vidrio oscura (con un brillo opcional del color dado en el centro). */
void dibujarPantalla (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour brillo = juce::Colours::transparentBlack,
                      float radio = 12.0f);

/** Chasis: panel levantado, un poco más claro, con canto de luz arriba. */
void dibujarChasis (juce::Graphics& g, juce::Rectangle<float> r, float radio = 14.0f);

/** Módulo hundido dentro del chasis. */
void dibujarModulo (juce::Graphics& g, juce::Rectangle<float> r, float radio = 10.0f);

/** Rótulo de sección escrito de costado (de abajo hacia arriba). */
void dibujarRotuloVertical (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& texto,
                            juce::Colour c = juce::Colour (0xff7b808a));

/** Halo circular de luz. */
void dibujarHalo (juce::Graphics& g, juce::Point<float> centro, float radio, juce::Colour c, float alfa = 0.35f);

/** Perilla de lectura: cuerpo redondo con arco de valor (0..1) que brilla. */
void dibujarDial (juce::Graphics& g, juce::Point<float> centro, float radio, float valor, juce::Colour c,
                  const juce::String& textoCentro = {}, bool apagado = false);

/** Texto que se escribe letra por letra, como a máquina. */
class MaquinaDeEscribir : public juce::Component, private juce::Timer
{
public:
    MaquinaDeEscribir();
    void escribir (const juce::String& texto);
    void setSobrio (bool s);
    void setColorTinta (juce::Colour c) { tintaColor = c; repaint(); }
    void setAlto (float a) { altoLetra = a; repaint(); }
    void setLineas (int n) { lineas = n; repaint(); }
    const juce::String& texto() const { return completo; }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    juce::String completo;
    int visibles = 0;
    bool sobrio = false;
    float altoLetra = 14.0f;
    int lineas = 200;
    juce::Colour tintaColor { color::tinta };
};

/** Botón redondo grande, de consola: aro que brilla y dos líneas de texto. Con
    "encendido", el aro late y gira (para "escuchando"). */
class BotonRedondo : public juce::Button, private juce::Timer
{
public:
    BotonRedondo() : juce::Button ({}) {}
    void setTextos (const juce::String& principal, const juce::String& debajo) { textoA = principal; textoB = debajo; repaint(); }
    void setEncendido (bool e, bool animar);
    void paintButton (juce::Graphics&, bool resaltado, bool apretado) override;

private:
    void timerCallback() override { fase += 0.02f; repaint(); }
    juce::String textoA, textoB;
    bool encendido = false;
    float fase = 0.0f;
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
