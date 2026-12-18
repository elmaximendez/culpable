#include "LineaDeEses.h"

namespace culpable
{

using namespace estilo;

namespace
{
constexpr float kMaxDb = 24.0f;        // escala de las barritas
constexpr float kDbPorPixel = 0.25f;   // al arrastrar una ese
constexpr double kColaSeg = 0.035;     // la ese sigue encendida un poquito después de terminar
} // namespace

juce::Colour LineaDeEses::colorDe (TipoEvidencia t)
{
    switch (t)
    {
        case TipoEvidencia::suave: return color::rojo;
        case TipoEvidencia::dura: return juce::Colour (0xffe0687e);
        case TipoEvidencia::aspereza: return juce::Colour (0xff5f9fd6);
    }
    return color::rojo;
}

LineaDeEses::LineaDeEses (VictimaProcessor& p) : proc (p)
{
    setRepaintsOnMouseActivity (false);
}

// ----------------------------------------------------------------------------
void LineaDeEses::actualizar()
{
    const auto& caso = proc.evidencias();
    brillo.assign (caso.size(), 0.0f);

    double a = std::numeric_limits<double>::max(), b = std::numeric_limits<double>::lowest();
    for (auto& t : proc.huellaToma())
    {
        a = std::min (a, (double) t.primerBloque * TramoHuella::kBloque);
        b = std::max (b, (double) (t.primerBloque + (int64_t) t.db.size()) * TramoHuella::kBloque);
    }
    for (auto& e : caso)
    {
        a = std::min (a, (double) e.inicio);
        b = std::max (b, (double) e.fin);
    }
    if (a >= b)
    {
        a = 0;
        b = proc.getSampleRate() * 10.0;
    }
    const double margen = (b - a) * 0.01;
    const bool eraTodo = (v0 <= t0 && v1 >= t1);
    t0 = std::max (0.0, a - margen);
    t1 = b + margen;
    if (eraTodo || v1 - v0 <= 0)
    {
        v0 = t0;
        v1 = t1;
    }
    limitarVista();

    std::set<int> nueva;
    for (auto i : seleccion)
        if (i < (int) caso.size())
            nueva.insert (i);
    if (nueva != seleccion)
    {
        seleccion = nueva;
        avisarSeleccion();
    }
    hover = -1;
    repaint();
}

void LineaDeEses::tick()
{
    const auto& caso = proc.evidencias();
    if (brillo.size() != caso.size())
        brillo.assign (caso.size(), 0.0f);

    const int64_t cab = proc.cabezal();
    const bool suena = proc.estaSonando();
    const auto cola = (int64_t) (kColaSeg * proc.getSampleRate());
    const float decae = proc.sobrio ? 0.0f : 0.86f;

    bool cambio = cab != cabezalVisto || suena != sonabaAntes;
    int nuevoActual = -1;
    int64_t mejor = std::numeric_limits<int64_t>::max();
    for (size_t i = 0; i < caso.size(); ++i)
    {
        const auto& e = caso[i];
        const bool encendida = proc.hayCabezal() && cab >= e.inicio && cab <= e.fin + cola;
        const float antes = brillo[i];
        brillo[i] = encendida ? 1.0f : (brillo[i] * decae < 0.02f ? 0.0f : brillo[i] * decae);
        cambio = cambio || std::abs (antes - brillo[i]) > 0.001f;

        // La ese "actual": la que suena, o la última que pasó.
        if (cab >= e.inicio && cab - e.inicio < mejor)
        {
            mejor = cab - e.inicio;
            nuevoActual = (int) i;
        }
    }
    if (nuevoActual != actual)
    {
        actual = nuevoActual;
        if (seleccion.empty() && alCambiarSeleccion)
            alCambiarSeleccion();
    }

    // Con zoom, la vista sigue al cabezal mientras suena.
    if (suena && arrastre == Arrastre::nada && (v0 > t0 || v1 < t1))
    {
        const double ancho = v1 - v0;
        if ((double) cab > v1 || (double) cab < v0)
        {
            v0 = (double) cab - ancho * 0.1;
            v1 = v0 + ancho;
            limitarVista();
            cambio = true;
        }
    }

    cabezalVisto = cab;
    sonabaAntes = suena;
    if (cambio)
        repaint();
}

void LineaDeEses::seleccionarTodas()
{
    seleccion.clear();
    for (int i = 0; i < (int) proc.evidencias().size(); ++i)
        seleccion.insert (i);
    avisarSeleccion();
}

void LineaDeEses::limpiarSeleccion()
{
    seleccion.clear();
    avisarSeleccion();
}

void LineaDeEses::avisarSeleccion()
{
    repaint();
    if (alCambiarSeleccion)
        alCambiarSeleccion();
}

// ----------------------------------------------------------------------------
float LineaDeEses::xDe (double m, juce::Rectangle<float> zona, double a, double b) const
{
    return zona.getX() + (float) ((m - a) / std::max (1.0, b - a)) * zona.getWidth();
}

double LineaDeEses::muestraDe (float x) const
{
    return v0 + (double) ((x - zonaOnda.getX()) / std::max (1.0f, zonaOnda.getWidth())) * (v1 - v0);
}

int LineaDeEses::eseEn (juce::Point<float> p) const
{
    if (! (zonaBarras.contains (p) || zonaOnda.contains (p)))
        return -1;
    const auto& caso = proc.evidencias();
    int mejor = -1;
    float distancia = 1.0e9f;
    for (int i = 0; i < (int) caso.size(); ++i)
    {
        const auto& e = caso[(size_t) i];
        const float x0 = xDe ((double) e.inicio, zonaOnda, v0, v1), x1 = xDe ((double) e.fin, zonaOnda, v0, v1);
        const float d = p.x < x0 ? x0 - p.x : p.x > x1 ? p.x - x1 : 0.0f;
        if (d < distancia)
        {
            distancia = d;
            mejor = i;
        }
    }
    return distancia <= 4.0f ? mejor : -1;
}

void LineaDeEses::limitarVista()
{
    const double total = t1 - t0;
    double ancho = juce::jlimit (std::min (total, proc.getSampleRate() * 0.5), total, v1 - v0);
    v0 = juce::jlimit (t0, t1 - ancho, v0);
    v1 = v0 + ancho;
}

void LineaDeEses::zoom (double factor, float x)
{
    const double centro = muestraDe (x);
    const double k = (centro - v0) / std::max (1.0, v1 - v0);
    const double ancho = (v1 - v0) * factor;
    v0 = centro - ancho * k;
    v1 = v0 + ancho;
    limitarVista();
    repaint();
}

void LineaDeEses::irA (double centro)
{
    const double ancho = v1 - v0;
    v0 = centro - ancho * 0.5;
    v1 = v0 + ancho;
    limitarVista();
    repaint();
}

// ----------------------------------------------------------------------------
void LineaDeEses::resized()
{
    auto r = getLocalBounds().toFloat().reduced (16.0f, 12.0f);
    zonaTitulo = r.removeFromTop (20.0f);
    r.removeFromTop (8.0f);
    zonaMapa = r.removeFromBottom (22.0f);
    r.removeFromBottom (8.0f);
    zonaRegla = r.removeFromBottom (14.0f);
    zonaBarras = r.removeFromTop (std::min (56.0f, r.getHeight() * 0.32f));
    r.removeFromTop (4.0f);
    zonaOnda = r;
    zonaBarras = zonaBarras.withX (zonaOnda.getX()).withWidth (zonaOnda.getWidth());
}

void LineaDeEses::dibujarOnda (juce::Graphics& g, juce::Rectangle<float> zona, double a, double b, float alfa)
{
    const auto& huella = proc.huellaToma();
    if (huella.empty())
        return;
    const int columnas = std::max (1, (int) zona.getWidth());
    const double porColumna = (b - a) / columnas;
    const float medio = zona.getCentreY(), alto = zona.getHeight() * 0.5f;

    std::vector<float> niveles ((size_t) columnas, 0.0f);
    for (auto& t : huella)
    {
        for (size_t k = 0; k < t.db.size(); ++k)
        {
            const double m = (double) (t.primerBloque + (int64_t) k) * TramoHuella::kBloque;
            if (m < a || m >= b)
                continue;
            const int c = juce::jlimit (0, columnas - 1, (int) ((m - a) / porColumna));
            const float nivel = juce::jlimit (0.0f, 1.0f, ((float) t.db[k] + 60.0f) / 60.0f);
            niveles[(size_t) c] = std::max (niveles[(size_t) c], nivel);
        }
    }
    // Si hay más columnas que bloques, rellenar los huecos.
    for (int c = 1; c < columnas; ++c)
        if (niveles[(size_t) c] <= 0.0f && porColumna < TramoHuella::kBloque)
            niveles[(size_t) c] = niveles[(size_t) c - 1];

    juce::Path p;
    p.startNewSubPath (zona.getX(), medio);
    for (int c = 0; c < columnas; ++c)
        p.lineTo (zona.getX() + (float) c, medio - niveles[(size_t) c] * alto);
    for (int c = columnas - 1; c >= 0; --c)
        p.lineTo (zona.getX() + (float) c, medio + niveles[(size_t) c] * alto);
    p.closeSubPath();

    g.setColour (color::tinta.withAlpha (0.38f * alfa));
    g.fillPath (p);
}

void LineaDeEses::paint (juce::Graphics& g)
{
    const auto& caso = proc.evidencias();
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;

    // Título y leyenda
    {
        auto t = zonaTitulo;
        g.setColour (color::rojo);
        g.fillRoundedRectangle (t.removeFromLeft (3.0f).reduced (0.0f, 3.0f), 1.5f);
        t.removeFromLeft (8.0f);
        int eses = 0, asp = 0;
        for (auto& e : caso)
            (e.tipo == TipoEvidencia::aspereza ? asp : eses)++;
        g.setColour (color::gris);
        g.setFont (rotulo (11.0f));
        juce::String titulo_ = T ("LÍNEA DE ESES");
        if (! caso.empty())
            titulo_ << T ("  ·  ") << eses << T (eses == 1 ? " ese" : " eses") << (asp > 0 ? T ("  ·  ") + juce::String (asp) + (asp == 1 ? T (" aspereza") : T (" asperezas")) : juce::String());
        g.drawText (titulo_, t, juce::Justification::centredLeft, true);

        auto leyenda = [&] (juce::String texto, juce::Colour c)
        {
            g.setFont (maquina (11.0f));
            const float ancho = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), texto) + 22.0f;
            auto z = t.removeFromRight (ancho);
            g.setColour (c);
            g.fillRoundedRectangle (juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ z.getX() + 6.0f, z.getCentreY() }), 2.0f);
            g.setColour (color::gris);
            g.drawText (texto, z.withTrimmedLeft (14.0f), juce::Justification::centredLeft);
        };
        leyenda (T ("elegida"), color::tiza);
        if (asp > 0)
            leyenda (T ("aspereza"), colorDe (TipoEvidencia::aspereza));
        leyenda (T ("ese"), color::rojo);
    }

    // Fondo hundido de la línea
    auto pista = zonaBarras.getUnion (zonaOnda).expanded (0.0f, 2.0f);
    g.setColour (color::hundido);
    g.fillRoundedRectangle (pista.expanded (6.0f, 4.0f), 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.04f));
    g.drawRoundedRectangle (pista.expanded (6.0f, 4.0f), 8.0f, 1.0f);

    // Línea base de las barritas y marcas de dB
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    for (float db = 6.0f; db < kMaxDb; db += 6.0f)
        g.drawHorizontalLine ((int) (zonaBarras.getY() + zonaBarras.getHeight() * db / kMaxDb), zonaBarras.getX(), zonaBarras.getRight());
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawHorizontalLine ((int) zonaBarras.getY(), zonaBarras.getX(), zonaBarras.getRight());
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawHorizontalLine ((int) zonaOnda.getCentreY(), zonaOnda.getX(), zonaOnda.getRight());

    if (caso.empty() && proc.huellaToma().empty())
    {
        g.setColour (color::gris);
        g.setFont (maquina (13.0f));
        g.drawFittedText (proc.estado() == VictimaProcessor::Estado::casoAbierto
                              ? T ("No encontré eses en esta toma.")
                              : T ("Apretá \"Abrir el caso\" y reproducí la toma entera.\nLas eses van a aparecer acá, todas en una sola línea."),
                          zonaOnda.toNearestInt(), juce::Justification::centred, 3);
    }

    g.saveState();
    g.reduceClipRegion (pista.expanded (6.0f, 4.0f).toNearestInt());

    dibujarOnda (g, zonaOnda, v0, v1, 1.0f);

    // Lazo
    if (arrastre == Arrastre::lazo && seMovio)
    {
        const float a = xDe (std::min (lazoA, lazoB), zonaOnda, v0, v1), b = xDe (std::max (lazoA, lazoB), zonaOnda, v0, v1);
        g.setColour (color::tiza.withAlpha (0.06f));
        g.fillRect (juce::Rectangle<float> (a, pista.getY(), b - a, pista.getHeight()));
        g.setColour (color::tiza.withAlpha (0.25f));
        g.drawVerticalLine ((int) a, pista.getY(), pista.getBottom());
        g.drawVerticalLine ((int) b, pista.getY(), pista.getBottom());
    }

    // Eses
    for (int i = 0; i < (int) caso.size(); ++i)
    {
        const auto& e = caso[(size_t) i];
        if ((double) e.fin < v0 || (double) e.inicio > v1)
            continue;
        float x0 = xDe ((double) e.inicio, zonaOnda, v0, v1), x1 = xDe ((double) e.fin, zonaOnda, v0, v1);
        if (x1 - x0 < 2.0f)
        {
            const float c = 0.5f * (x0 + x1);
            x0 = c - 1.0f;
            x1 = c + 1.0f;
        }
        const float b = i < (int) brillo.size() ? brillo[(size_t) i] : 0.0f;
        const bool sel = seleccion.count (i) > 0;
        const bool enHover = i == hover;
        const auto base = colorDe (e.tipo);
        const auto c = base.interpolatedWith (juce::Colours::white, 0.45f * b);
        const float peligro = juce::jlimit (0.0f, 1.0f, (e.peligroDb + 6.0f) / 18.0f);

        // Sobre la onda
        auto marca = juce::Rectangle<float> (x0, zonaOnda.getY() + 2.0f, x1 - x0, zonaOnda.getHeight() - 4.0f);
        if (b > 0.0f)
        {
            for (int k = 3; k >= 1; --k)
            {
                g.setColour (base.withAlpha (0.10f * b));
                g.fillRoundedRectangle (marca.expanded ((float) k * 3.0f, 0.0f), 3.0f + (float) k * 3.0f);
            }
        }
        g.setColour (c.withAlpha (0.22f + 0.25f * peligro + 0.5f * b + (enHover ? 0.15f : 0.0f)));
        g.fillRoundedRectangle (marca, std::min (3.0f, marca.getWidth() * 0.5f));
        if (sel)
        {
            g.setColour (color::tiza.withAlpha (0.9f));
            g.drawRoundedRectangle (marca.expanded (1.5f), 3.0f, 1.2f);
        }

        // Barrita de lo que se baja
        const float largo = zonaBarras.getHeight() * juce::jlimit (0.0f, 1.0f, -e.gananciaDb / kMaxDb);
        auto barra = juce::Rectangle<float> (x0, zonaBarras.getY(), x1 - x0, std::max (largo, 1.0f));
        g.setColour ((sel ? color::tiza : c).withAlpha (largo > 0.5f ? 0.9f : 0.35f));
        g.fillRect (barra);
        if (std::abs (e.sugeridaDb) > 0.05f && std::abs (e.sugeridaDb - e.gananciaDb) > 0.25f)
        {
            const float ys = zonaBarras.getY() + zonaBarras.getHeight() * juce::jlimit (0.0f, 1.0f, -e.sugeridaDb / kMaxDb);
            g.setColour (color::gris.withAlpha (0.8f));
            g.drawHorizontalLine ((int) ys, x0 - 1.0f, x1 + 1.0f);
        }
    }

    // Cabezal
    if (proc.hayCabezal() && (double) cabezalVisto >= v0 && (double) cabezalVisto <= v1)
    {
        const float x = xDe ((double) cabezalVisto, zonaOnda, v0, v1);
        g.setColour (color::tiza.withAlpha (0.12f));
        g.fillRect (juce::Rectangle<float> (x - 2.0f, pista.getY() - 4.0f, 5.0f, pista.getHeight() + 8.0f));
        g.setColour (color::tiza.withAlpha (0.95f));
        g.drawVerticalLine ((int) x, pista.getY() - 4.0f, pista.getBottom() + 4.0f);
    }
    g.restoreState();

    if (proc.hayCabezal() && (double) cabezalVisto >= v0 && (double) cabezalVisto <= v1)
    {
        const float x = xDe ((double) cabezalVisto, zonaOnda, v0, v1);
        juce::Path tri;
        tri.addTriangle (x - 5.0f, pista.getY() - 10.0f, x + 5.0f, pista.getY() - 10.0f, x, pista.getY() - 3.0f);
        g.setColour (color::tiza);
        g.fillPath (tri);
    }

    // Regla de tiempo
    {
        const double segVista = (v1 - v0) / sr;
        const double pasos[] = { 0.1, 0.25, 0.5, 1, 2, 5, 10, 15, 30, 60, 120 };
        double paso = 120;
        for (auto p : pasos)
            if (segVista / p <= zonaRegla.getWidth() / 70.0f) { paso = p; break; }
        g.setFont (maquina (10.0f));
        for (double s = std::ceil (v0 / sr / paso) * paso; s * sr <= v1; s += paso)
        {
            const float x = xDe (s * sr, zonaRegla, v0, v1);
            g.setColour (juce::Colours::white.withAlpha (0.15f));
            g.drawVerticalLine ((int) x, zonaRegla.getY(), zonaRegla.getY() + 4.0f);
            g.setColour (color::gris);
            g.drawText (paso < 1 ? formatoTiempoMs (s) : formatoTiempo (s), juce::Rectangle<float> (x + 3.0f, zonaRegla.getY(), 70.0f, zonaRegla.getHeight()),
                        juce::Justification::centredLeft, false);
        }
    }

    // Mapa de la canción entera
    {
        g.setColour (color::hundido);
        g.fillRoundedRectangle (zonaMapa, 5.0f);
        g.saveState();
        g.reduceClipRegion (zonaMapa.toNearestInt());
        dibujarOnda (g, zonaMapa.reduced (0.0f, 3.0f), t0, t1, 0.6f);
        for (int i = 0; i < (int) caso.size(); ++i)
        {
            const auto& e = caso[(size_t) i];
            const float x = xDe (0.5 * (double) (e.inicio + e.fin), zonaMapa, t0, t1);
            const float b = i < (int) brillo.size() ? brillo[(size_t) i] : 0.0f;
            g.setColour ((seleccion.count (i) ? color::tiza : colorDe (e.tipo)).withAlpha (0.55f + 0.45f * b));
            g.drawVerticalLine ((int) x, zonaMapa.getY() + 3.0f, zonaMapa.getBottom() - 3.0f);
        }
        if (v0 > t0 || v1 < t1)
        {
            auto ventana = juce::Rectangle<float>::leftTopRightBottom (xDe (v0, zonaMapa, t0, t1), zonaMapa.getY(),
                                                                       xDe (v1, zonaMapa, t0, t1), zonaMapa.getBottom());
            g.setColour (color::tiza.withAlpha (0.08f));
            g.fillRect (ventana);
            g.setColour (color::tiza.withAlpha (0.5f));
            g.drawRect (ventana, 1.0f);
        }
        if (proc.hayCabezal() && (double) cabezalVisto >= t0 && (double) cabezalVisto <= t1)
        {
            g.setColour (color::tiza);
            g.drawVerticalLine ((int) xDe ((double) cabezalVisto, zonaMapa, t0, t1), zonaMapa.getY(), zonaMapa.getBottom());
        }
        g.restoreState();
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (zonaMapa, 5.0f, 1.0f);
    }

    // Globito de la ese bajo el mouse
    if (hover >= 0 && hover < (int) caso.size() && arrastre != Arrastre::lazo)
    {
        const auto& e = caso[(size_t) hover];
        juce::String t;
        t << "#" << juce::String (e.numero).paddedLeft ('0', 3) << T ("  ") << formatoTiempoMs ((double) e.inicio / sr)
          << T ("  ") << textoDb (e.gananciaDb);
        g.setFont (maquina (11.0f, true));
        const float ancho = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), t) + 16.0f;
        const float x = juce::jlimit (zonaOnda.getX(), zonaOnda.getRight() - ancho,
                                      xDe ((double) e.inicio, zonaOnda, v0, v1) - ancho * 0.5f);
        auto globo = juce::Rectangle<float> (x, zonaOnda.getBottom() - 26.0f, ancho, 20.0f);
        dibujarSombra (g, globo, 5.0f, 0.6f);
        g.setColour (color::manila.brighter (0.1f));
        g.fillRoundedRectangle (globo, 5.0f);
        g.setColour (color::tiza);
        g.drawText (t, globo, juce::Justification::centred);
    }
}

// ----------------------------------------------------------------------------
void LineaDeEses::mouseMove (const juce::MouseEvent& ev)
{
    const int h = eseEn (ev.position);
    if (h != hover)
    {
        hover = h;
        repaint();
    }
    setMouseCursor (h >= 0 ? juce::MouseCursor::UpDownResizeCursor
                           : zonaMapa.contains (ev.position) ? juce::MouseCursor::PointingHandCursor
                                                             : juce::MouseCursor::NormalCursor);
}

void LineaDeEses::mouseExit (const juce::MouseEvent&)
{
    if (hover >= 0)
    {
        hover = -1;
        repaint();
    }
}

void LineaDeEses::mouseDown (const juce::MouseEvent& ev)
{
    seMovio = false;
    const auto& caso = proc.evidencias();
    if (zonaMapa.contains (ev.position))
    {
        arrastre = Arrastre::mapa;
        irA (t0 + (double) ((ev.position.x - zonaMapa.getX()) / zonaMapa.getWidth()) * (t1 - t0));
        return;
    }

    const int i = eseEn (ev.position);
    if (i >= 0)
    {
        if (ev.mods.isShiftDown() && ultimoClic >= 0 && ultimoClic < (int) caso.size())
        {
            const auto a = std::min (caso[(size_t) ultimoClic].inicio, caso[(size_t) i].inicio);
            const auto b = std::max (caso[(size_t) ultimoClic].inicio, caso[(size_t) i].inicio);
            for (int k = 0; k < (int) caso.size(); ++k)
                if (caso[(size_t) k].inicio >= a && caso[(size_t) k].inicio <= b)
                    seleccion.insert (k);
        }
        else if (ev.mods.isCommandDown() || ev.mods.isCtrlDown())
        {
            if (seleccion.count (i)) seleccion.erase (i);
            else seleccion.insert (i);
        }
        else if (! seleccion.count (i))
        {
            seleccion.clear();
            seleccion.insert (i);
        }
        ultimoClic = i;
        avisarSeleccion();

        arrastre = Arrastre::ajustando;
        yInicio = ev.position.y;
        gananciasIniciales.clear();
        for (auto k : seleccion)
            gananciasIniciales.emplace_back (k, caso[(size_t) k].gananciaDb);
        return;
    }

    if (zonaBarras.contains (ev.position) || zonaOnda.contains (ev.position))
    {
        arrastre = Arrastre::lazo;
        lazoA = lazoB = muestraDe (ev.position.x);
        if (! (ev.mods.isShiftDown() || ev.mods.isCommandDown() || ev.mods.isCtrlDown()))
            limpiarSeleccion();
    }
}

void LineaDeEses::mouseDrag (const juce::MouseEvent& ev)
{
    if (ev.getDistanceFromDragStart() > 2)
        seMovio = true;

    switch (arrastre)
    {
        case Arrastre::mapa:
            irA (t0 + (double) ((ev.position.x - zonaMapa.getX()) / zonaMapa.getWidth()) * (t1 - t0));
            break;

        case Arrastre::ajustando:
        {
            if (! seMovio)
                break;
            const float paso = ev.mods.isShiftDown() ? 0.1f : 0.5f;
            const float delta = std::round ((yInicio - ev.position.y) * kDbPorPixel / paso) * paso;
            for (auto [k, g0] : gananciasIniciales)
                proc.setGanancia (k, std::min (0.0f, g0 + delta));
            if (alCambiarValores) alCambiarValores();
            repaint();
            break;
        }

        case Arrastre::lazo:
        {
            lazoB = muestraDe (ev.position.x);
            const auto& caso = proc.evidencias();
            const double a = std::min (lazoA, lazoB), b = std::max (lazoA, lazoB);
            for (int k = 0; k < (int) caso.size(); ++k)
                if ((double) caso[(size_t) k].fin >= a && (double) caso[(size_t) k].inicio <= b)
                    seleccion.insert (k);
                else if (! (ev.mods.isShiftDown() || ev.mods.isCommandDown() || ev.mods.isCtrlDown()))
                    seleccion.erase (k);
            avisarSeleccion();
            break;
        }

        case Arrastre::nada:
            break;
    }
}

void LineaDeEses::mouseUp (const juce::MouseEvent& ev)
{
    // Clic suelto sobre una ese que ya estaba elegida con otras: queda sólo esa.
    if (arrastre == Arrastre::ajustando && ! seMovio && ! ev.mods.isAnyModifierKeyDown() && seleccion.size() > 1)
    {
        const int i = eseEn (ev.position);
        if (i >= 0)
        {
            seleccion.clear();
            seleccion.insert (i);
            avisarSeleccion();
        }
    }
    if (arrastre == Arrastre::ajustando && seMovio)
        proc.sendChangeMessage();
    arrastre = Arrastre::nada;
    repaint();
}

void LineaDeEses::mouseDoubleClick (const juce::MouseEvent& ev)
{
    if (eseEn (ev.position) >= 0)
    {
        for (auto k : seleccion)
            proc.setGanancia (k, 0.0f);
        if (alCambiarValores) alCambiarValores();
        proc.sendChangeMessage();
    }
    else if (! zonaMapa.contains (ev.position))
    {
        v0 = t0;
        v1 = t1;
    }
    repaint();
}

void LineaDeEses::mouseWheelMove (const juce::MouseEvent& ev, const juce::MouseWheelDetails& w)
{
    const double ancho = v1 - v0;
    if (ev.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
    {
        const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
        v0 -= ancho * (double) d * 0.5;
        v1 = v0 + ancho;
        limitarVista();
        repaint();
        return;
    }
    zoom (std::pow (0.5, (double) w.deltaY * 2.0), ev.position.x);
}

void LineaDeEses::mouseMagnify (const juce::MouseEvent& ev, float escala)
{
    zoom (1.0 / std::max (0.1f, escala), ev.position.x);
}

} // namespace culpable
