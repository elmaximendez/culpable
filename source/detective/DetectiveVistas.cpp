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
        case Sintoma::barro:      return color::naranja.interpolatedWith (color::suave, 0.35f);
        case Sintoma::chillido:   return color::naranja;
        case Sintoma::sibilancia: return color::ambar;
        case Sintoma::retumbe:    return color::violeta;
        case Sintoma::caeEnMono:  return color::azul;
        case Sintoma::tapaLaVoz:  return color::violeta.interpolatedWith (color::azul, 0.5f);
        case Sintoma::limitador:  return color::rojo.interpolatedWith (color::naranja, 0.5f);
        case Sintoma::asfixia:    return color::rojo;
        case Sintoma::fuegoAmigo: return color::ambar.interpolatedWith (color::rojo, 0.4f);
        case Sintoma::suplantacion: return color::violeta;
        case Sintoma::celular:    return color::verde;
        case Sintoma::automatico:
        case Sintoma::cantidad:   break;
    }
    return color::suave;
}

juce::String tramo (const Caso& c)
{
    return formatoTiempo (c.inicio) + T ("–") + formatoTiempo (c.fin);
}

constexpr float kAltoFila = 56.0f, kSeparacionFila = 6.0f;
constexpr float kPadTarjeta = 20.0f;
} // namespace

// =============================================================================
// Patrulla → Expediente

VistaPatrulla::VistaPatrulla (DetectiveProcessor& p) : proc (p)
{
    patrullar.setToggleState (proc.patrulla().estaActiva(), juce::dontSendNotification);
    patrullar.setTooltip (T ("Mientras suena el tema, cada 2 segundos busco síntomas y anoto cada caso en el expediente"));
    patrullar.onClick = [this] { proc.patrulla().setActiva (patrullar.getToggleState()); };
    vaciar.setTooltip (T ("Borrar todos los casos"));
    setTono (vaciar, Tono::suave);
    vaciar.onClick = [this] { proc.patrulla().borrarExpediente(); seleccionado = -1; refrescar(); };
    interrogar.getProperties().set ("enTinta", true);
    setTono (interrogar, Tono::principal);
    interrogar.setTooltip (T ("Lleva el caso a ¡ALTO!, para ver la rueda de reconocimiento y ejecutar la sentencia"));
    interrogar.onClick = [this]
    {
        if (seleccionado >= 0 && seleccionado < (int) casos.size())
            proc.abrirCaso (casos[(size_t) seleccionado]);
    };
    for (auto* c : std::initializer_list<juce::Component*> { &patrullar, &vaciar, &interrogar, &detalle, &secciones })
        addAndMakeVisible (*c);
    detalle.setAlto (13.0f);
    detalle.setSobreTinta (true);
    secciones.setAlto (12.5f);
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
        t << c.veredicto.informe.trim();
        juce::StringArray s;
        for (auto& x : c.veredicto.sospechosos)
            if (x.sentencia.isNotEmpty())
                s.add (T ("· ") + x.sentencia);
        if (! s.isEmpty())
            t << T ("\n\nSENTENCIA SUGERIDA\n") << s.joinIntoString ("\n");
    }
    else if (casos.empty())
        t = T ("Sin casos todavía.\n\nDale play al tema entero: mientras suena, patrullo y anoto acá cada problema que encuentro, con su culpable.");
    else
        t = T ("Elegí un caso de la lista para leer el expediente.");
    detalle.escribir (t);
    interrogar.setEnabled (seleccionado >= 0);

    if (++cuenta % 8 == 1)
    {
        const auto s = proc.patrulla().informeSecciones().trim();
        secciones.escribir (s.isNotEmpty() ? s : T ("Cuando suene el tema entero, comparo las partes fuertes (estribillos) con las suaves (versos)."));
    }
}

juce::Rectangle<float> VistaPatrulla::pistaLinea() const
{
    return zonaLinea.toFloat().reduced (kPadTarjeta, 14.0f).withTrimmedTop (30.0f);
}

double VistaPatrulla::duracionLinea() const
{
    double maxT = 30.0;
    for (auto& c : casos)
        maxT = std::max (maxT, c.fin + 5.0);
    return maxT;
}

juce::Rectangle<float> VistaPatrulla::filasLista() const
{
    return zonaLista.toFloat().reduced (14.0f, 14.0f).withTrimmedTop (36.0f);
}

void VistaPatrulla::resized()
{
    auto r = getLocalBounds();
    auto fila = r.removeFromTop (34);
    patrullar.setBounds (fila.removeFromLeft (260));
    vaciar.setBounds (fila.removeFromRight (160));
    r.removeFromTop (12);
    zonaLinea = r.removeFromTop (92);
    r.removeFromTop (16);
    auto derecha = r.removeFromRight (juce::jmax (340, r.getWidth() * 42 / 100));
    r.removeFromRight (16);
    zonaLista = r;
    zonaSecciones = derecha.removeFromBottom (juce::jmax (130, derecha.getHeight() * 34 / 100));
    derecha.removeFromBottom (16);
    zonaDetalle = derecha;

    auto d = zonaDetalle.reduced ((int) kPadTarjeta, 18);
    interrogar.setBounds (d.removeFromBottom (40));
    d.removeFromBottom (14);
    detalle.setBounds (d.withTrimmedTop (34));
    secciones.setBounds (zonaSecciones.reduced ((int) kPadTarjeta, 16).withTrimmedTop (32));
}

void VistaPatrulla::paint (juce::Graphics& g)
{
    // Línea de tiempo
    dibujarTarjeta (g, zonaLinea.toFloat());
    dibujarTituloTarjeta (g, zonaLinea.toFloat().reduced (kPadTarjeta, 14.0f).removeFromTop (20.0f), T ("Línea de tiempo"),
                          T ("cada franja es un caso; tocala para leerlo"));
    const double maxT = duracionLinea();
    auto pista = pistaLinea();
    auto banda = pista.withTrimmedBottom (16.0f);
    auto xDe = [&] (double t) { return pista.getX() + (float) (t / maxT) * pista.getWidth(); };
    g.setColour (color::superficie2);
    g.fillRoundedRectangle (banda, 6.0f);
    g.setFont (fuente (11.0f));
    const double paso = maxT > 240 ? 60.0 : maxT > 90 ? 30.0 : 10.0;
    for (double t = 0; t <= maxT; t += paso)
    {
        g.setColour (color::suave.withAlpha (0.7f));
        // La última marca se alinea a la derecha para no salirse de la tarjeta.
        const bool alFinal = xDe (t) + 50.0f > pista.getRight();
        g.drawText (formatoTiempo (t).dropLastCharacters (2),
                    juce::Rectangle<float> (alFinal ? pista.getRight() - 50.0f : xDe (t), pista.getBottom() - 13.0f, 50.0f, 13.0f),
                    alFinal ? juce::Justification::right : juce::Justification::left);
    }
    for (int i = 0; i < (int) casos.size(); ++i)
    {
        const auto& c = casos[(size_t) i];
        auto m = juce::Rectangle<float>::leftTopRightBottom (xDe (c.inicio), banda.getY() + 4.0f, std::max (xDe (c.inicio) + 4.0f, xDe (c.fin)), banda.getBottom() - 4.0f);
        g.setColour (c.cerrado ? color::suave.withAlpha (0.3f) : colorSintoma (c.sintoma).withAlpha (i == seleccionado || seleccionado < 0 ? 0.9f : 0.45f));
        g.fillRoundedRectangle (m, 4.0f);
        if (i == seleccionado)
        {
            g.setColour (color::texto);
            g.drawRoundedRectangle (m.expanded (2.0f), 5.0f, 1.5f);
        }
    }

    // Lista de casos
    dibujarTarjeta (g, zonaLista.toFloat());
    dibujarTituloTarjeta (g, zonaLista.toFloat().reduced (kPadTarjeta, 16.0f).removeFromTop (20.0f), "Casos",
                          juce::String ((int) casos.size()) + (casos.size() == 1 ? T (" caso · ") : T (" casos · "))
                              + juce::String (proc.patrulla().casosAbiertos()) + (proc.patrulla().casosAbiertos() == 1 ? T (" abierto") : T (" abiertos")));
    auto filas = filasLista();
    if (casos.empty())
    {
        g.setColour (color::suave);
        g.setFont (fuente (13.5f));
        g.drawFittedText (proc.patrulla().estaActiva() ? T ("Todavía no encontré nada. Dale play.")
                                                       : T ("La patrulla está apagada. Prendela arriba y dale play."),
                          filas.toNearestInt(), juce::Justification::centred, 2);
    }
    g.saveState();
    g.reduceClipRegion (filas.toNearestInt());
    for (int i = desde; i < (int) casos.size(); ++i)
    {
        const auto& c = casos[(size_t) i];
        auto f = juce::Rectangle<float> (filas.getX(), filas.getY() + (float) (i - desde) * (kAltoFila + kSeparacionFila), filas.getWidth(), kAltoFila);
        if (f.getY() > filas.getBottom())
            break;
        const bool sel = i == seleccionado;
        g.setColour (sel ? color::azul.withAlpha (temaOscuro() ? 0.18f : 0.08f) : color::superficie2.withAlpha (0.6f));
        g.fillRoundedRectangle (f, kRadioCampo);
        if (sel)
        {
            g.setColour (color::azul.withAlpha (0.6f));
            g.drawRoundedRectangle (f.reduced (0.5f), kRadioCampo, 1.2f);
        }
        auto txt = f.reduced (14.0f, 9.0f);
        dibujarLed (g, { txt.getX() + 4.0f, f.getCentreY() }, c.cerrado ? color::suave : colorSintoma (c.sintoma), 9.0f);
        txt.removeFromLeft (20.0f);

        const auto estado = c.cerrado ? T ("Cerrado") : T ("Abierto");
        const auto colEstado = c.cerrado ? color::verde : color::rojo;
        const float we = anchoEtiqueta (estado);
        dibujarEtiqueta (g, { f.getRight() - 14.0f - we, f.getCentreY() }, estado, colEstado);
        txt.removeFromRight (we + 12.0f);

        auto arriba = txt.removeFromTop (19.0f);
        g.setColour (color::texto);
        g.setFont (fuente (13.5f, Peso::semi));
        const auto nombre = infoSintoma (c.sintoma).nombre;
        g.drawText (nombre, arriba, juce::Justification::centredLeft, true);
        g.setColour (color::suave);
        g.setFont (fuente (12.0f));
        g.drawText (T ("Caso ") + juce::String (c.numero).paddedLeft ('0', 2) + T (" · ") + tramo (c),
                    arriba.withTrimmedLeft (juce::TextLayout::getStringWidth (fuente (13.5f, Peso::semi), nombre) + 10.0f), juce::Justification::centredLeft, true);
        g.setColour (color::texto.withAlpha (0.85f));
        g.setFont (fuente (12.5f));
        g.drawText (T ("Culpable: ") + c.culpable + (c.porcentaje != 0.0f ? T (" · ") + juce::String (juce::roundToInt (c.porcentaje)) + "%" : juce::String()),
                    txt, juce::Justification::centredLeft, true);
    }
    g.restoreState();

    // Expediente del caso elegido (tinta) e informe por sección
    dibujarTarjetaTinta (g, zonaDetalle.toFloat());
    auto cab = zonaDetalle.toFloat().reduced (kPadTarjeta, 18.0f).removeFromTop (22.0f);
    if (seleccionado >= 0)
    {
        const auto& c = casos[(size_t) seleccionado];
        dibujarTituloTarjeta (g, cab, T ("Caso ") + juce::String (c.numero).paddedLeft ('0', 2), tramo (c), color::sobreTinta);
        const auto estado = c.cerrado ? T ("Cerrado") : T ("Abierto");
        dibujarEtiqueta (g, { cab.getRight() - anchoEtiqueta (estado), cab.getCentreY() }, estado, c.cerrado ? color::verde : color::rojo, true);
    }
    else
        dibujarTituloTarjeta (g, cab, "Expediente", {}, color::sobreTinta);

    dibujarTarjeta (g, zonaSecciones.toFloat());
    dibujarTituloTarjeta (g, zonaSecciones.toFloat().reduced (kPadTarjeta, 16.0f).removeFromTop (20.0f), T ("Por sección"), T ("verso contra estribillo"));
}

void VistaPatrulla::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    const auto filas = filasLista();
    if (filas.contains (p))
    {
        const float y = p.y - filas.getY();
        const int i = desde + (int) (y / (kAltoFila + kSeparacionFila));
        if (i >= 0 && i < (int) casos.size())
            seleccionado = i;
    }
    else if (zonaLinea.toFloat().contains (p))
    {
        const auto pista = pistaLinea();
        const double t = (p.x - pista.getX()) / pista.getWidth() * duracionLinea();
        for (int i = 0; i < (int) casos.size(); ++i)
            if (t >= casos[(size_t) i].inicio - 1.0 && t <= casos[(size_t) i].fin + 1.0)
                seleccionado = i;
    }
    refrescar();
    repaint();
}

void VistaPatrulla::elegirCaso (int i)
{
    seleccionado = i >= 0 && i < (int) casos.size() ? i : -1;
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
    setTono (cambio, Tono::principal);
    cambio.setTooltip (T ("Compara cómo suena ahora con la foto, pista por pista"));
    cambio.onClick = [this] { preguntar(); };
    addAndMakeVisible (foto);
    addAndMakeVisible (cambio);
    addAndMakeVisible (informe);
    informe.setAlto (13.5f);
    informe.setSobreTinta (true);
    informe.escribir (proc.patrulla().hayFoto()
                          ? T ("Hay una foto guardada. Reproducí el tema y apretá \"¿Qué cambió?\".")
                          : T ("CÓMO SE USA\n"
                               "· Cuando la mezcla te guste, dale play y apretá \"Sacar foto\" (necesito que suene un rato para retratarla).\n"
                               "· Seguí mezclando.\n"
                               "· Si sentís que algo empeoró, reproducí las mismas partes y apretá \"¿Qué cambió?\"."));
    startTimerHz (1);
}

void VistaReconstruccion::preguntar()
{
    juce::String t;
    cambios = proc.patrulla().queCambio (t);
    informe.escribir (t.trim());
    repaint();
}

void VistaReconstruccion::resized()
{
    auto r = getLocalBounds();
    auto fila = r.removeFromTop (40);
    foto.setBounds (fila.removeFromLeft (150));
    fila.removeFromLeft (10);
    cambio.setBounds (fila.removeFromLeft (170));
    fila.removeFromLeft (16);
    zonaHora = fila;
    r.removeFromTop (16);
    zonaInforme = r.removeFromRight (juce::jmax (340, r.getWidth() * 40 / 100));
    r.removeFromRight (16);
    zonaBarras = r;
    informe.setBounds (zonaInforme.reduced ((int) kPadTarjeta, 18).withTrimmedTop (36));
}

void VistaReconstruccion::paint (juce::Graphics& g)
{
    // Hora de la foto
    const auto ms = proc.patrulla().horaFoto();
    g.setColour (color::suave);
    g.setFont (fuente (13.0f));
    g.drawText (proc.patrulla().hayFoto() ? T ("Foto de las ") + juce::Time (ms).formatted ("%H:%M") : T ("Todavía no hay foto"),
                zonaHora.toFloat(), juce::Justification::centredLeft);

    auto r = zonaBarras.toFloat();
    dibujarTarjeta (g, r);
    dibujarTituloTarjeta (g, r.reduced (kPadTarjeta, 16.0f).removeFromTop (20.0f), T ("Antes y después"), T ("las pistas que más cambiaron"));
    auto filas = r.reduced (kPadTarjeta, 16.0f).withTrimmedTop (36.0f);
    if (cambios.empty())
    {
        g.setColour (color::suave);
        g.setFont (fuente (13.5f));
        g.drawFittedText (T ("Acá aparecen las pistas que más cambiaron desde la foto:\nvolumen, color (la banda que más se movió) y ancho estéreo."),
                          filas.toNearestInt(), juce::Justification::centred, 4);
    }
    else
    {
        // Leyenda
        auto leyenda = r.reduced (kPadTarjeta, 16.0f).removeFromTop (20.0f);
        const float w1 = anchoEtiqueta (T ("sube"), 20.0f), w2 = anchoEtiqueta (T ("baja"), 20.0f);
        dibujarEtiqueta (g, { leyenda.getRight() - w1 - w2 - 6.0f, leyenda.getCentreY() }, T ("sube"), color::rojo, false, 20.0f);
        dibujarEtiqueta (g, { leyenda.getRight() - w2, leyenda.getCentreY() }, T ("baja"), color::azul, false, 20.0f);

        const float alto = std::min (84.0f, filas.getHeight() / (float) std::min<size_t> (6, cambios.size()));
        auto barra = [&] (juce::Rectangle<float> zona, float db, const juce::String& etiqueta)
        {
            g.setColour (color::suave);
            g.setFont (fuente (11.5f));
            g.drawText (etiqueta, zona.removeFromLeft (110.0f), juce::Justification::centredLeft);
            auto valor = zona.removeFromRight (64.0f);
            zona = zona.reduced (0.0f, (zona.getHeight() - 8.0f) * 0.5f);
            g.setColour (color::superficie2);
            g.fillRoundedRectangle (zona, 4.0f);
            const float centro = zona.getCentreX();
            g.setColour (color::suave.withAlpha (0.4f));
            g.fillRect (centro - 0.5f, zona.getY() - 3.0f, 1.0f, zona.getHeight() + 6.0f);
            const float largo = juce::jlimit (-1.0f, 1.0f, db / 6.0f) * zona.getWidth() * 0.5f;
            if (std::abs (largo) > 0.5f)
            {
                g.setColour (db > 0 ? color::rojo : color::azul);
                g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (std::min (centro, centro + largo), zona.getY(),
                                                                                     std::max (centro, centro + largo), zona.getBottom()), 4.0f);
            }
            g.setColour (color::texto);
            g.setFont (fuente (12.0f, Peso::medio));
            g.drawText (textoDb (db, 1, true), valor, juce::Justification::centredRight);
        };
        for (size_t i = 0; i < cambios.size() && i < 6; ++i)
        {
            const auto& c = cambios[i];
            auto f = juce::Rectangle<float> (filas.getX(), filas.getY() + alto * (float) i, filas.getWidth(), alto - 8.0f);
            g.setColour (color::texto);
            g.setFont (fuente (13.5f, Peso::semi));
            g.drawText (c.nombre, f.removeFromTop (19.0f), juce::Justification::centredLeft);
            const float h = f.getHeight() / 3.0f;
            barra (f.removeFromTop (h), c.nivelDb, T ("Volumen"));
            barra (f.removeFromTop (h), c.bandaDb, T ("Color, en ") + textoHz (c.bandaHz));
            barra (f, c.anchoDb > -50.0f ? c.anchoDb : 0.0f, T ("Ancho"));
        }
    }

    dibujarTarjetaTinta (g, zonaInforme.toFloat());
    dibujarTituloTarjeta (g, zonaInforme.toFloat().reduced (kPadTarjeta, 18.0f).removeFromTop (22.0f), T ("Reconstrucción"), {}, color::sobreTinta);
}

// =============================================================================
// Tablero de corcho

VistaTablero::VistaTablero (DetectiveProcessor& p) : proc (p)
{
    despegar.setTooltip (T ("Empezar el tablero de cero"));
    setTono (despegar, Tono::normal);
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
    despegar.setBounds (getLocalBounds().reduced (18).removeFromTop (34).removeFromRight (150));
}

void VistaTablero::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    dibujarAurora (g, r);

    auto cab = r.reduced (18.0f).removeFromTop (34.0f);
    const auto titulo = T ("Tablero de corcho · el hilo rojo une a las pistas que chocan");
    dibujarVidrio (g, cab.withWidth (juce::TextLayout::getStringWidth (fuente (13.0f, Peso::medio), titulo) + 32.0f), 17.0f);
    g.setColour (color::texto);
    g.setFont (fuente (13.0f, Peso::medio));
    g.drawText (titulo, cab.withTrimmedLeft (16.0f), juce::Justification::centredLeft, false);

    if (fichas.empty())
    {
        g.setColour (color::suave);
        g.setFont (fuente (14.0f));
        g.drawFittedText (T ("Dale play: el tablero se arma solo mientras el Detective patrulla."),
                          r.reduced (40.0f).toNearestInt(), juce::Justification::centred, 2);
        return;
    }

    // Ubicación: la voz al centro, el resto en un óvalo alrededor.
    auto zona = r.reduced (110.0f, 50.0f).withTrimmedTop (30.0f).withTrimmedBottom (110.0f);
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

    // Fichas
    for (auto& f : fichas)
    {
        const auto c = donde[f.nombre];
        auto ficha = juce::Rectangle<float> (124.0f, 120.0f).withCentre (c.translated (0.0f, 50.0f));
        dibujarTarjeta (g, ficha, 14.0f);
        auto imagen = ficha.reduced (10.0f).withTrimmedBottom (30.0f).withTrimmedTop (6.0f);
        // la huella de la pista como "retrato"
        float maxDb = -200.0f;
        for (auto d : f.db) maxDb = std::max (maxDb, d);
        const float ancho = imagen.getWidth() / (float) kBandasHuella;
        for (int b = 0; b < kBandasHuella; ++b)
        {
            const float h = std::max (2.0f, juce::jlimit (0.0f, 1.0f, (f.db[(size_t) b] - maxDb + 40.0f) / 40.0f) * imagen.getHeight());
            g.setColour ((f.esVoz ? color::violeta : color::azul).withAlpha (0.75f));
            g.fillRoundedRectangle (imagen.getX() + ancho * (float) b, imagen.getBottom() - h, std::max (1.0f, ancho - 1.5f), h, 1.0f);
        }
        g.setColour (color::texto);
        g.setFont (fuente (12.5f, Peso::semi));
        g.drawFittedText (f.nombre, ficha.removeFromBottom (30.0f).reduced (8.0f, 2.0f).toNearestInt(), juce::Justification::centred, 2, 0.75f);
    }

    // Hilo rojo (arriba de las fichas, entre las chinches)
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
        g.setColour (color::rojo.withAlpha (0.35f + 0.6f * ch.puntaje));
        g.strokePath (hilo, juce::PathStrokeType (1.2f + 4.0f * ch.puntaje, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const auto t = textoHz (ch.hz) + T (" · ") + juce::String (juce::roundToInt (ch.puntaje * 100.0f)) + "%";
        const float w = juce::TextLayout::getStringWidth (fuente (11.5f, Peso::semi), t) + 20.0f;
        auto etiqueta = juce::Rectangle<float> (w, 22.0f).withCentre ((a + b) * 0.5f + juce::Point<float> (0.0f, 9.0f));
        dibujarVidrio (g, etiqueta, 11.0f);
        g.setColour (color::texto);
        g.setFont (fuente (11.5f, Peso::semi));
        g.drawText (t, etiqueta, juce::Justification::centred);
    }

    // Chinches
    for (auto& [n, p] : donde)
    {
        g.setColour (color::superficie);
        g.fillEllipse (p.x - 8.0f, p.y - 8.0f, 16.0f, 16.0f);
        g.setColour (color::rojo);
        g.fillEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f);
    }
}

} // namespace culpable
