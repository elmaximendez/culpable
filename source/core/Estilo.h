#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Comun.h"

/*  Estética "Luz difusa", la misma de la web de Phoné Studio (phone-studio/app/globals.css, .web-ui):
    paneles grandes y redondeados con un degradé suave azul lavanda, tarjetas claras y de tinta
    mezcladas, botones píldora e Inter en todo. Tema claro y oscuro (índigo profundo), que por
    defecto sigue al sistema. Culpable nunca hace sonidos de interfaz. */

namespace culpable::estilo
{

enum class Tema { sistema, claro, oscuro };

/** Colores del tema activo. No son constantes: cambian con aplicarTema(). */
namespace color
{
// Base
inline juce::Colour fondo;        // detrás de todo
inline juce::Colour panel;        // base de los paneles con degradé
inline juce::Colour brilloA;      // azul lavanda
inline juce::Colour brilloB;      // lila
inline juce::Colour brilloC;      // niebla
inline juce::Colour superficie;   // tarjetas claras
inline juce::Colour superficie2;  // campos, pistas de barras, filas
inline juce::Colour linea;        // bordes finos
inline juce::Colour texto;
inline juce::Colour suave;        // texto secundario
inline juce::Colour tinta;        // tarjetas oscuras (el veredicto)
inline juce::Colour sobreTinta;
inline juce::Colour sobreTintaSuave;
inline juce::Colour cta;          // botón principal: tinta en claro, claro en oscuro
inline juce::Colour sobreCta;
inline juce::Colour vidrio;
inline juce::Colour sombra;

// Señales (iguales en los dos temas, ajustadas de brillo)
inline juce::Colour rojo;         // culpable, ¡ALTO!
inline juce::Colour verde;        // coartada, caso cerrado
inline juce::Colour ambar;        // cómplice, evidencia alterada
inline juce::Colour azul;         // víctima, se cancela
inline juce::Colour violeta;
inline juce::Colour naranja;
} // namespace color

/** Preferencia guardada (Sistema, Claro u Oscuro) y la aplica. */
Tema temaElegido();
void elegirTema (Tema t);
/** Resuelve "Sistema" y carga los colores. Devuelve true si cambió algo. */
bool aplicarTema();
bool temaOscuro();
/** Sube cada vez que cambian los colores, para que las ventanas abiertas se repinten. */
int versionTema();

// ---------------------------------------------------------------------------
// Letra: Inter (incluida en el plugin), con cifras tabulares.

enum class Peso { regular, medio, semi };

juce::Font fuente (float px, Peso peso = Peso::regular);

/** Compatibilidad con el código anterior: ahora todo es Inter. */
inline juce::Font maquina (float alto, bool negrita = false) { return fuente (alto, negrita ? Peso::semi : Peso::regular); }
inline juce::Font titulo (float alto) { return fuente (alto, Peso::semi); }
/** Rótulo chico (los títulos de grupo en la cadena): semi, con un poco de aire entre letras. */
inline juce::Font rotulo (float alto) { return fuente (alto + 0.5f, Peso::semi).withExtraKerningFactor (0.04f); }

// ---------------------------------------------------------------------------
// Botones: el aspecto sale de la propiedad "tono" del botón.

enum class Tono { normal, principal, alerta, suave };
void setTono (juce::Button& b, Tono t);

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    /** Vuelve a cargar los colores del tema en el LookAndFeel. */
    void aplicarColores();

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int alto) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawTooltip (juce::Graphics&, const juce::String&, int w, int h) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool resaltado, bool apretado) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool resaltado, bool apretado) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool resaltado, bool apretado) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool apretado, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    /** Perilla. Con la propiedad "bipolar" el arco sale del centro (para ±dB); con "acento"
        (un color en ARGB) el arco toma ese color. */
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbPos, int thumbSize, bool resaltado, bool apretado) override;
    int getDefaultScrollbarWidth() override { return 8; }
};

// ---------------------------------------------------------------------------
// Piezas de dibujo

constexpr float kRadioPanel = 22.0f;   // paneles con degradé (en la web, 28 px a tamaño de página)
constexpr float kRadioTarjeta = 16.0f; // tarjetas
constexpr float kRadioCampo = 12.0f;   // campos y filas

/** Fondo de la ventana: el color base con una luz difusa muy suave. */
void dibujarFondo (juce::Graphics& g, juce::Rectangle<float> r);
/** Panel con luz difusa: tres manchas de color que se funden sobre la base. */
void dibujarAurora (juce::Graphics& g, juce::Rectangle<float> r, float radio = kRadioPanel);
/** Tarjeta clara con sombra suave. */
void dibujarTarjeta (juce::Graphics& g, juce::Rectangle<float> r, float radio = kRadioTarjeta);
/** Tarjeta de tinta (oscura en los dos temas). */
void dibujarTarjetaTinta (juce::Graphics& g, juce::Rectangle<float> r, float radio = kRadioTarjeta);
/** Ficha de vidrio esmerilado, para lo que flota sobre un panel. */
void dibujarVidrio (juce::Graphics& g, juce::Rectangle<float> r, float radio);

/** Sombra suave debajo de un rectángulo redondeado. */
void dibujarSombra (juce::Graphics& g, juce::Rectangle<float> r, float radio = kRadioCampo, float fuerza = 1.0f);
/** Pantalla: campo hundido (para curvas y medidores) con un tinte opcional del color dado. */
void dibujarPantalla (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour brillo = juce::Colours::transparentBlack,
                      float radio = kRadioCampo);
/** Módulo: grupo de perillas dentro de una tarjeta. */
void dibujarModulo (juce::Graphics& g, juce::Rectangle<float> r, float radio = kRadioCampo);
/** Halo circular de luz. */
void dibujarHalo (juce::Graphics& g, juce::Point<float> centro, float radio, juce::Colour c, float alfa = 0.35f);

/** Título de tarjeta (16 px, medio) con una nota opcional en gris a la derecha. */
void dibujarTituloTarjeta (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t,
                           const juce::String& nota = {}, juce::Colour c = {});

/** Etiqueta píldora (Culpable, Coartada, Abierto...). Devuelve su ancho. */
float dibujarEtiqueta (juce::Graphics& g, juce::Point<float> izquierdaCentro, const juce::String& texto,
                       juce::Colour c, bool llena = false, float alto = 22.0f);
float anchoEtiqueta (const juce::String& texto, float alto = 22.0f);

/** LED: punto de color con un halo corto. */
void dibujarLed (juce::Graphics& g, juce::Point<float> centro, juce::Colour c, float diametro = 8.0f);

/** La marca de Culpable: el ícono de la web (lupa con la onda) y el nombre. */
void dibujarMarca (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& pieza);

/** Texto que aparece de a poco. En Modo sobrio sale de una. */
class MaquinaDeEscribir : public juce::Component, private juce::Timer
{
public:
    MaquinaDeEscribir();
    void escribir (const juce::String& texto);
    void setSobrio (bool s);
    void setColorTinta (juce::Colour c) { tintaColor = c; tintaFija = true; repaint(); }
    void setSobreTinta (bool s) { sobreTinta = s; repaint(); }
    void setAlto (float a) { altoLetra = a; repaint(); }
    const juce::String& texto() const { return completo; }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    juce::String completo;
    int visibles = 0;
    bool sobrio = false, tintaFija = false, sobreTinta = false;
    float altoLetra = 13.0f;
    juce::Colour tintaColor;
};

/** Plaquita de estado en la cabecera: un LED y un texto. */
class Plaquita : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setTexto (const juce::String& t, juce::Colour led = {}) { texto = t; colorLed = led; repaint(); }
    void paint (juce::Graphics&) override;

private:
    juce::String texto;
    juce::Colour colorLed;
};

/** Selector segmentado (píldoras dentro de una píldora), como en la web. */
class Segmentos : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setOpciones (const juce::StringArray& o) { opciones = o; repaint(); }
    void setElegida (int i) { elegida = i; repaint(); }
    int getElegida() const { return elegida; }
    void setNotas (const juce::StringArray& n) { notas = n; }
    std::function<void (int)> alElegir;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> zona (int i) const;
    juce::StringArray opciones, notas;
    int elegida = 0, encima = -1;
};

/** Botón "Ajustes": tema (Sistema, Claro, Oscuro) y Modo sobrio. */
class BotonAjustes : public juce::TextButton
{
public:
    BotonAjustes();
    std::function<bool()> leerSobrio;
    std::function<void (bool)> alCambiarSobrio;
    std::function<void()> alCambiarTema;
};

} // namespace culpable::estilo
