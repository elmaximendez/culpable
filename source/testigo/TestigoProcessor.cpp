#include "TestigoProcessor.h"

#include "TestigoEditor.h"

namespace culpable
{

TestigoProcessor::TestigoProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Entrada", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Salida", juce::AudioChannelSet::stereo(), true))
{
    comisaria = bus::Comisaria::obtener();
    lugar = comisaria->reclamar (-1);
    startTimerHz (30);
}

TestigoProcessor::~TestigoProcessor()
{
    stopTimer();
    comisaria->liberar (lugar);
}

bool TestigoProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out.size() < 1 || out.size() > 8)
        return false;
    return l.getMainInputChannelSet() == out;
}

void TestigoProcessor::prepareToPlay (double sampleRate, int bloque)
{
    sr = sampleRate;
    mono.assign ((size_t) std::max (bloque, 32) * 2, 0.0f);
    lado.assign ((size_t) std::max (bloque, 32) * 2, 0.0f);
    cuadrador.reiniciar();
    for (auto& e : estado)
        e.reset();
    filtro.plano();
    dbActual = 0.0f;
    publicarMeta();
}

juce::String TestigoProcessor::nombre() const
{
    if (nombreManual.isNotEmpty()) return nombreManual;
    if (nombreHost.isNotEmpty()) return nombreHost;
    return T ("Testigo #") + juce::String (numero()).paddedLeft ('0', 2);
}

void TestigoProcessor::setNombreManual (const juce::String& n)
{
    nombreManual = n.trim();
    publicarMeta();
    sendChangeMessage();
}

void TestigoProcessor::setPosicion (int pos, int pasoCadena)
{
    posicion = pos;
    paso = std::max (1, pasoCadena);
    publicarMeta();
    sendChangeMessage();
}

void TestigoProcessor::setTipo (int t)
{
    tipoManual = juce::jlimit (-1, (int) bus::cantidadTipos - 1, t);
    publicarMeta();
    sendChangeMessage();
}

void TestigoProcessor::publicarMeta()
{
    if (comisaria->ok() && lugar >= 0)
        comisaria->escribirMeta (lugar, bus::rolTestigo, posicion, paso, nombre(), sr, tipo());
}

void TestigoProcessor::updateTrackProperties (const TrackProperties& p)
{
    if (p.name.has_value())
    {
        const auto n = *p.name;
        juce::MessageManager::callAsync ([this, n] { nombreHost = n; publicarMeta(); sendChangeMessage(); });
    }
}

void TestigoProcessor::timerCallback()
{
    licencia->revisar();
    buzon.vaciarBasura();
    if (! comisaria->ok() || lugar < 0)
        return;

    comisaria->latido (lugar);
    if (++contador % 30 == 0)
        publicarMeta();

    bool cambio = false;
    const auto s = comisaria->leerSentencia (lugar, seqSentencia, cambio);
    bool cambioTablas = false;
    cambioTablas |= comisaria->leerTabla (comisaria->memoria()->eses, eses, seqEses);
    cambioTablas |= comisaria->leerTabla (comisaria->memoria()->frases, frases, seqFrases);

    if (cambio || cambioTablas)
    {
        sentencia = s;
        armarPlan();
        sendChangeMessage();
    }
}

void TestigoProcessor::armarPlan()
{
    auto p = std::make_unique<Plan>();
    p->s = sentencia;
    if (sentencia.condicion == bus::condEnEses)
        p->intervalos = eses;
    else if (sentencia.condicion == bus::condMientrasCanta)
        p->intervalos = frases;
    std::sort (p->intervalos.begin(), p->intervalos.end(),
               [] (const bus::Intervalo& a, const bus::Intervalo& b) { return a.inicio < b.inicio; });
    buzon.enviar (std::move (p));
}

void TestigoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals sinDenormales;
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
    if (! licencia->activa())
        return; // sin activar, el audio pasa intacto
    if ((int) mono.size() < n)
        return;

    const auto pos = leerPosicion (getPlayHead());
    const bool corre = pos.valida && pos.reproduciendo;

    // Sentencia (si el Detective la ejecutó)
    auto* plan = buzon.tomar();
    const bool suspendida = comisaria->sentenciaSuspendida (lugar);
    if (plan != nullptr && plan->s.activa && corre)
    {
        const auto& s = plan->s;
        const bool agudo = s.tipo == bus::sentEq && (s.condicion == bus::condEnEses || s.hiHz >= 9000.0f);
        const int64_t margen = s.condicion == bus::condEnEses ? (int64_t) (0.005 * sr) : 0;
        const float coef = s.condicion == bus::condEnEses ? 0.35f : 0.06f; // por cada 32 muestras
        const auto& iv = plan->intervalos;

        auto dentro = [&] (int64_t p)
        {
            if (s.condicion == bus::condSiempre)
                return true;
            auto it = std::upper_bound (iv.begin(), iv.end(), p + margen,
                                        [] (int64_t x, const bus::Intervalo& v) { return x < v.inicio; });
            if (it == iv.begin())
                return false;
            --it;
            return p <= it->fin + margen;
        };

        const int canales = std::min (buffer.getNumChannels(), (int) estado.size());
        for (int i0 = 0; i0 < n; i0 += 32)
        {
            const float objetivo = (! suspendida && dentro (pos.muestra + i0)) ? s.db : 0.0f;
            float nuevo = dbActual + (objetivo - dbActual) * coef;
            if (objetivo == 0.0f && std::abs (nuevo) < 0.02f)
                nuevo = 0.0f;
            if (nuevo != dbActual)
            {
                dbActual = nuevo;
                if (dbActual == 0.0f)
                    filtro.plano();
                else if (agudo)
                    filtro.estanteAgudo (sr, s.loHz, dbActual);
                else
                {
                    const double centro = std::sqrt ((double) s.loHz * s.hiHz);
                    const double q = juce::jlimit (0.4, 4.0, centro / std::max (1.0, (double) (s.hiHz - s.loHz)));
                    filtro.pico (sr, centro, q, dbActual);
                }
            }
            if (dbActual != 0.0f)
            {
                const int m = std::min (32, n - i0);
                if (s.tipo == bus::sentAngostar)
                {
                    // Sólo el lado (L-R) en la banda: lo que se cancela en mono queda más angosto.
                    if (canales >= 2)
                    {
                        // Si la banda cubre casi todo el espectro, el lado baja parejo (un pico no llega tan hondo).
                        const bool parejo = s.loHz <= 120.0f && s.hiHz >= 6000.0f;
                        const float g = juce::Decibels::decibelsToGain (dbActual);
                        auto* l = buffer.getWritePointer (0) + i0;
                        auto* r = buffer.getWritePointer (1) + i0;
                        for (int i = 0; i < m; ++i)
                        {
                            const float medio = 0.5f * (l[i] + r[i]);
                            const float d = 0.5f * (l[i] - r[i]);
                            const float costado = parejo ? g * d : estado[0].procesar (filtro, d);
                            l[i] = medio + costado;
                            r[i] = medio - costado;
                        }
                    }
                }
                else
                {
                    for (int c = 0; c < canales; ++c)
                    {
                        auto* d = buffer.getWritePointer (c) + i0;
                        for (int i = 0; i < m; ++i)
                            d[i] = estado[(size_t) c].procesar (filtro, d[i]);
                    }
                }
            }
        }
    }

    else if (dbActual != 0.0f)
    {
        dbActual = 0.0f;
        filtro.plano();
    }

    const float* x = aMono (buffer, mono);
    const float* costado = aLado (buffer, lado);
    float pico = 0.0f;
    for (int i = 0; i < n; ++i)
        pico = std::max (pico, std::abs (x[i]) + (costado != nullptr ? std::abs (costado[i]) : 0.0f));
    nivel.store (std::max (nivel.load() - 1.5f, juce::Decibels::gainToDecibels (pico, -100.0f)));

    if (comisaria->ok() && lugar >= 0)
        cuadrador.procesar (x, costado, n, pos.muestra, corre,
                            [this] (int64_t p, const float* reim, const float* reimLado, float pk)
                            { comisaria->escribirCuadro (lugar, p, reim, reimLado, pk); });
}

juce::String TestigoProcessor::textoSentencia() const
{
    if (! sentencia.activa)
        return T ("Sin sentencia. Sólo observa.");
    juce::String t = textoDb (sentencia.db) + " ";
    if (sentencia.tipo == bus::sentAngostar)
        t << T ("de ancho estéreo entre ") << textoHz (sentencia.loHz) << " y " << textoHz (sentencia.hiHz)
          << T (" (para que no se caiga en mono)");
    else if (sentencia.condicion == bus::condEnEses)
        t << T ("arriba de ") << textoHz (sentencia.loHz) << T (" en cada ese");
    else
    {
        t << T ("entre ") << textoHz (sentencia.loHz) << " y " << textoHz (sentencia.hiHz);
        if (sentencia.condicion == bus::condMientrasCanta)
            t << T (", mientras canta");
    }
    if (sentencia.condicion != bus::condSiempre && ! comisaria->victimaViva())
        t << T (" (falta la Víctima)");
    return t;
}

bool TestigoProcessor::sentenciaSuspendida() const
{
    return comisaria->sentenciaSuspendida (lugar);
}

void TestigoProcessor::apelar (bool escucharAntes)
{
    comisaria->suspenderSentencia (lugar, escucharAntes);
    sendChangeMessage();
}

void TestigoProcessor::anularSentencia()
{
    comisaria->escribirSentencia (lugar, {});
}

void TestigoProcessor::getStateInformation (juce::MemoryBlock& destino)
{
    juce::ValueTree v ("CULPABLE_TESTIGO");
    v.setProperty ("lugar", lugar, nullptr);
    v.setProperty ("posicion", posicion, nullptr);
    v.setProperty ("paso", paso, nullptr);
    v.setProperty ("tipo", tipoManual, nullptr);
    v.setProperty ("nombre", nombreManual, nullptr);
    // La sentencia viaja con el proyecto.
    v.setProperty ("sentActiva", sentencia.activa, nullptr);
    v.setProperty ("sentCond", sentencia.condicion, nullptr);
    v.setProperty ("sentLo", sentencia.loHz, nullptr);
    v.setProperty ("sentHi", sentencia.hiHz, nullptr);
    v.setProperty ("sentDb", sentencia.db, nullptr);
    v.setProperty ("sentTipo", sentencia.tipo, nullptr);
    juce::MemoryOutputStream out (destino, false);
    v.writeToStream (out);
}

void TestigoProcessor::setStateInformation (const void* datos, int tam)
{
    auto v = juce::ValueTree::readFromData (datos, (size_t) tam);
    if (! v.hasType ("CULPABLE_TESTIGO"))
        return;

    // Conservar el número de testigo entre sesiones, si está libre.
    const int preferido = (int) v.getProperty ("lugar", -1);
    if (preferido >= 0 && preferido != lugar && comisaria->ok())
    {
        const int nuevo = comisaria->reclamar (preferido);
        if (nuevo == preferido)
        {
            comisaria->liberar (lugar);
            lugar = nuevo;
        }
        else if (nuevo >= 0)
            comisaria->liberar (nuevo);
    }

    posicion = (int) v.getProperty ("posicion", (int) bus::posPista);
    paso = (int) v.getProperty ("paso", 1);
    tipoManual = (int) v.getProperty ("tipo", -1);
    nombreManual = v.getProperty ("nombre").toString();

    bus::DatosSentencia s;
    s.activa = (bool) v.getProperty ("sentActiva", false);
    s.condicion = (int) v.getProperty ("sentCond", 0);
    s.loHz = (float) v.getProperty ("sentLo", 0.0f);
    s.hiHz = (float) v.getProperty ("sentHi", 0.0f);
    s.db = (float) v.getProperty ("sentDb", 0.0f);
    s.tipo = (int) v.getProperty ("sentTipo", 0);
    if (s.activa)
        comisaria->escribirSentencia (lugar, s);
    publicarMeta();
    sendChangeMessage();
}

juce::AudioProcessorEditor* TestigoProcessor::createEditor()
{
    return new TestigoEditor (*this);
}

} // namespace culpable

#ifndef CULPABLE_BANCO
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new culpable::TestigoProcessor();
}
#endif
