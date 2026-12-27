#include "DetectiveProcessor.h"

#include "DetectiveEditor.h"

namespace culpable
{

DetectiveProcessor::DetectiveProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Entrada", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Salida", juce::AudioChannelSet::stereo(), true))
{
    // Mapeable a una tecla o nota MIDI desde el DAW: al pasar a "on" marca el momento.
    parametroMarcar = new juce::AudioParameterBool (juce::ParameterID { "marcar", 1 }, T ("Marcar (analizar 2 s)"), false);
    addParameter (parametroMarcar);

    for (auto& i : indices)
        i.store (std::numeric_limits<int64_t>::min());

    comisaria = bus::Comisaria::obtener();
    lugar = comisaria->reclamar (-1);
    patrullero = std::make_unique<Patrulla> (comisaria, lugar);
   #if ! CULPABLE_BANCO
    patrullero->arrancar(); // en el banco de pruebas se patrulla a mano
   #endif
    startTimerHz (30);
}

DetectiveProcessor::~DetectiveProcessor()
{
    stopTimer();
    patrullero.reset();
    comisaria->liberar (lugar);
}

bool DetectiveProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return l.getMainInputChannelSet() == out;
}

void DetectiveProcessor::prepareToPlay (double sampleRate, int bloque)
{
    sr = sampleRate;
    mono.assign ((size_t) std::max (bloque, 32) * 2, 0.0f);
    lado.assign ((size_t) std::max (bloque, 32) * 2, 0.0f);
    cuadrador.reiniciar();
    if (comisaria->ok())
        comisaria->escribirMeta (lugar, bus::rolDetective, bus::posPista, 0, "Master", sr);
}

void DetectiveProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals sinDenormales;
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
    if (! licencia->activa())
        return; // sin activar, el audio pasa intacto
    if ((int) mono.size() < n)
        return;

    const bool marca = parametroMarcar->get();
    if (marca && ! marcaAnterior)
        pedidoMarca.store (true);
    marcaAnterior = marca;

    const auto pos = leerPosicion (getPlayHead());
    const bool corre = pos.valida && pos.reproduciendo;

    // El master entra al análisis tal cual (antes de la compensación de "Apelar").
    const float* x = aMono (buffer, mono);
    const float* s = aLado (buffer, lado);
    if (comisaria->ok() && lugar >= 0)
        cuadrador.procesar (x, s, n, pos.muestra, corre,
                            [this] (int64_t p, const float* reim, const float* reimLado, float pico)
                            { comisaria->escribirCuadro (lugar, p, reim, reimLado, pico); });

    if (corre)
    {
        for (int i = 0; i < n; ++i)
        {
            const int64_t p = pos.muestra + i;
            const int64_t cub = p >= 0 ? p / kCubeta : (p - kCubeta + 1) / kCubeta;
            if (cub != cubetaActual)
            {
                if (cubetaActual != std::numeric_limits<int64_t>::min())
                {
                    const auto k = (size_t) (((cubetaActual % kCubetas) + kCubetas) % kCubetas);
                    picos[k].store (picoActual, std::memory_order_relaxed);
                    indices[k].store (cubetaActual, std::memory_order_release);
                }
                cubetaActual = cub;
                picoActual = 0.0f;
            }
            picoActual = std::max (picoActual, std::abs (x[i]) + (s != nullptr ? std::abs (s[i]) : 0.0f));
        }
    }

    if (antes.load())
        buffer.applyGain (gananciaAntes.load());
}

void DetectiveProcessor::timerCallback()
{
    licencia->revisar();
    if (comisaria->ok() && lugar >= 0)
        comisaria->latido (lugar);
    patrullero->setGenero (genero);
    if (comisaria->ok())
    {
        // El código penal del master manda: se dicta a todas las instancias.
        if (genero != generoDictado)
        {
            generoDictado = genero;
            comisaria->dictarCodigo (genero);
        }
        else
        {
            comisaria->latidoCodigo();
        }
    }
    if (pedidoMarca.exchange (false))
        marcar();
}

int DetectiveProcessor::testigosConectados() const
{
    int n = 0;
    for (int i = 0; i < bus::kSlots; ++i)
    {
        if (i == lugar)
            continue;
        const auto m = comisaria->leerMeta (i);
        if (m.vivo && (m.rol == bus::rolTestigo || m.rol == bus::rolVictima))
            ++n;
    }
    return n;
}

void DetectiveProcessor::marcar()
{
    const auto& codigo = codigosPenales()[(size_t) juce::jlimit (0, 5, genero)];
    ultimo = Investigacion::investigar (*comisaria, lugar, (Sintoma) sintoma, codigo, 2.0);
    ++evidencia;

    // Escena del crimen: los 2 segundos congelados.
    escenaCongelada.clear();
    if (ultimo.ok)
    {
        const int64_t finCub = ultimo.posFin / kCubeta;
        const int cuantas = (int) std::min<int64_t> (kCubetas - 8, (int64_t) (2.0 * sr / kCubeta));
        for (int64_t c = finCub - cuantas; c < finCub; ++c)
        {
            const auto k = (size_t) (((c % kCubetas) + kCubetas) % kCubetas);
            escenaCongelada.push_back (indices[k].load (std::memory_order_acquire) == c ? picos[k].load() : 0.0f);
        }
    }
    sendChangeMessage();
}

void DetectiveProcessor::abrirCaso (const Caso& c)
{
    ultimo = c.veredicto;
    ++evidencia;
    escenaCongelada = c.escena;
    vista = 0;
    sendChangeMessage();
}

std::vector<float> DetectiveProcessor::escena() const
{
    return escenaCongelada;
}

void DetectiveProcessor::ejecutarSentencia()
{
    if (! ultimo.ok)
        return;
    deshacer();

    double quitado = 0;
    for (auto& s : ultimo.sospechosos)
    {
        if (s.eq.activa)
        {
            // A la voz no se le recorta desde un Testigo: se le carga el EQ en la Víctima.
            comisaria->escribirEq (s.eq);
            eqEjecutado = true;
            for (auto& m : s.eq.movimientos)
            {
                const double g = std::pow (10.0, std::min (0.0f, m.db) / 20.0);
                quitado += std::max (0.0f, s.porcentaje) / 100.0 * (1.0 - g * g);
            }
            continue;
        }
        if (! s.datos.activa)
            continue;
        comisaria->escribirSentencia (s.lugar, s.datos);
        ejecutadas.emplace_back (s.lugar, s.datos);
        const double g = std::pow (10.0, s.datos.db / 20.0);
        quitado += std::max (0.0f, s.porcentaje) / 100.0 * (1.0 - g * g);
    }
    // Estimación de cuánto baja el volumen del master con la sentencia, para que
    // "Apelar" compare antes y después al mismo volumen.
    const double resto = 1.0 - ultimo.fraccionBanda * quitado;
    compensacionDb = (float) (10.0 * std::log10 (juce::jlimit (0.05, 1.0, resto)));
    gananciaAntes.store (std::pow (10.0f, compensacionDb / 20.0f));
    sendChangeMessage();
}

void DetectiveProcessor::apelar (bool escucharAntes)
{
    antes.store (escucharAntes && sentenciaEjecutada());
    for (auto& [l, d] : ejecutadas)
        comisaria->suspenderSentencia (l, escucharAntes);
    if (eqEjecutado)
        comisaria->suspenderEq (escucharAntes);
    sendChangeMessage();
}

void DetectiveProcessor::deshacer()
{
    for (auto& [l, d] : ejecutadas)
        comisaria->escribirSentencia (l, {});
    ejecutadas.clear();
    if (eqEjecutado)
        comisaria->escribirEq ({}); // la Víctima vuelve el EQ a como estaba
    eqEjecutado = false;
    antes.store (false);
    compensacionDb = 0.0f;
    sendChangeMessage();
}

void DetectiveProcessor::getStateInformation (juce::MemoryBlock& destino)
{
    juce::ValueTree v ("CULPABLE_DETECTIVE");
    v.setProperty ("sintoma", sintoma, nullptr);
    v.setProperty ("genero", genero, nullptr);
    v.setProperty ("sobrio", sobrio, nullptr);
    v.setProperty ("vista", vista, nullptr);
    v.appendChild (patrullero->aArbol(), nullptr);
    juce::MemoryOutputStream out (destino, false);
    v.writeToStream (out);
}

void DetectiveProcessor::setStateInformation (const void* datos, int tam)
{
    auto v = juce::ValueTree::readFromData (datos, (size_t) tam);
    if (! v.hasType ("CULPABLE_DETECTIVE"))
        return;
    sintoma = (int) v.getProperty ("sintoma", -1);
    genero = (int) v.getProperty ("genero", 0);
    sobrio = (bool) v.getProperty ("sobrio", false);
    vista = (int) v.getProperty ("vista", 0);
    patrullero->desdeArbol (v.getChildWithName ("PATRULLA"));
    sendChangeMessage();
}

juce::AudioProcessorEditor* DetectiveProcessor::createEditor()
{
    return new DetectiveEditor (*this);
}

} // namespace culpable

#ifndef CULPABLE_BANCO
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new culpable::DetectiveProcessor();
}
#endif
