#include "VictimaProcessor.h"

#include "VictimaEditor.h"

namespace culpable
{

namespace
{
constexpr double kFadeEseSeg = 0.003;  // fundido de 3 ms en los bordes de cada ese
constexpr double kFadeAspSeg = 0.020;  // el EQ dinámico entra en 20 ms
constexpr double kMaxMinutosToma = 12.0;
constexpr int kVentanaAlterada = 64;   // bloques de 256 muestras (~0,34 s)
} // namespace

// ============================================================================
class VictimaProcessor::Hilo : public juce::Thread
{
public:
    explicit Hilo (VictimaProcessor& p) : juce::Thread ("Culpable forense"), dueno (p) {}

    void run() override
    {
        int vuelta = 0;
        while (! threadShouldExit())
        {
            drenar();
            if (investigando.load() && (++vuelta % 6) == 0)
                mirarCadena();
            if (pedido.exchange (false))
                analizar();
            wait (15);
        }
    }

    void empezar (const juce::String& letraCaso, const CodigoPenal& cod, std::optional<PerfilVoz> previoCaso)
    {
        std::lock_guard<std::mutex> l (m);
        tramos.clear();
        cadena.clear();
        leidoHasta.clear();
        letra = letraCaso;
        codigo = cod;
        previo = std::move (previoCaso);
        totalMuestras = 0;
        dueno.segundosGrabados.store (0.0);
        investigando.store (true);
    }

    void vigilar (std::vector<TramoHuella> h)
    {
        std::lock_guard<std::mutex> l (m);
        huella = std::move (h);
        std::fill (std::begin (ventana), std::end (ventana), (uint8_t) 0);
        enVentana = 0;
        bloqueActual = std::numeric_limits<int64_t>::min();
        vigilando.store (! huella.empty());
    }

    std::atomic<bool> investigando { false }, pedido { false }, vigilando { false };

private:
    void drenar()
    {
        for (;;)
        {
            int a1, n1, a2, n2;
            dueno.colaBloques.prepareToRead (1, a1, n1, a2, n2);
            if (n1 + n2 == 0)
                return;
            const auto b = dueno.bloques[(size_t) (n1 > 0 ? a1 : a2)];
            dueno.colaBloques.finishedRead (1);

            int s1, m1, s2, m2;
            dueno.colaMuestras.prepareToRead (b.n, s1, m1, s2, m2);
            temp.resize ((size_t) b.n);
            std::copy_n (dueno.muestras.data() + s1, m1, temp.data());
            std::copy_n (dueno.muestras.data() + s2, m2, temp.data() + m1);
            dueno.colaMuestras.finishedRead (m1 + m2);

            if (investigando.load())
                guardar (b.pos, temp.data(), m1 + m2);
            if (vigilando.load())
                compararHuella (b.pos, temp.data(), m1 + m2);
        }
    }

    void guardar (int64_t pos, const float* x, int n)
    {
        std::lock_guard<std::mutex> l (m);
        if (totalMuestras > (int64_t) (kMaxMinutosToma * 60.0 * dueno.sr))
            return;
        if (tramos.empty() || tramos.back().inicio + (int64_t) tramos.back().muestras.size() != pos)
        {
            // ¿Ya escuchamos este pedazo? (el usuario volvió atrás): no se duplica.
            for (auto& t : tramos)
                if (pos >= t.inicio && pos < t.inicio + (int64_t) t.muestras.size())
                    return;
            tramos.push_back ({ pos, {} });
            tramos.back().muestras.reserve ((size_t) (dueno.sr * 30.0));
        }
        tramos.back().muestras.insert (tramos.back().muestras.end(), x, x + n);
        totalMuestras += n;
        dueno.segundosGrabados.store ((double) totalMuestras / dueno.sr);
    }

    void compararHuella (int64_t pos, const float* x, int n)
    {
        constexpr int B = TramoHuella::kBloque;
        for (int i = 0; i < n; ++i)
        {
            const int64_t p = pos + i;
            const int64_t bloque = p >= 0 ? p / B : (p - B + 1) / B;
            if (bloque != bloqueActual)
            {
                if (bloqueActual != std::numeric_limits<int64_t>::min() && llenos == B)
                    cerrarBloque (bloqueActual);
                bloqueActual = bloque;
                llenos = 0;
                energia = 0;
            }
            energia += (double) x[i] * x[i];
            ++llenos;
        }
    }

    void cerrarBloque (int64_t bloque)
    {
        std::lock_guard<std::mutex> l (m);
        auto it = std::upper_bound (huella.begin(), huella.end(), bloque,
                                    [] (int64_t b, const TramoHuella& t) { return b < t.primerBloque; });
        if (it == huella.begin())
            return;
        --it;
        const auto k = bloque - it->primerBloque;
        if (k < 0 || k >= (int64_t) it->db.size())
            return;

        const float guardado = it->db[(size_t) k];
        const float ahora = juce::jlimit (-100.0f, 0.0f, aDb (energia / TramoHuella::kBloque));
        const bool hayVoz = std::max (guardado, ahora) > umbralVoz();
        const bool distinto = hayVoz && std::abs (guardado - ahora) > 6.0f;

        enVentana -= ventana[indiceVentana];
        ventana[indiceVentana] = distinto ? 1 : 0;
        enVentana += ventana[indiceVentana];
        indiceVentana = (indiceVentana + 1) % kVentanaAlterada;

        if (enVentana > kVentanaAlterada * 2 / 3 && ! dueno.alterada.load())
            dueno.alterada.store (true);
    }

    float umbralVoz()
    {
        if (umbralCalculado)
            return umbral;
        std::vector<int8_t> todos;
        for (auto& t : huella)
            todos.insert (todos.end(), t.db.begin(), t.db.end());
        if (todos.empty())
            return -40.0f;
        auto k = todos.size() * 9 / 10;
        std::nth_element (todos.begin(), todos.begin() + (long) k, todos.end());
        umbral = (float) todos[k] - 25.0f;
        umbralCalculado = true;
        return umbral;
    }

    void mirarCadena()
    {
        auto& c = *dueno.comisaria;
        if (! c.ok())
            return;
        std::vector<float> re ((size_t) bus::kBins), im ((size_t) bus::kBins);
        for (int i = 0; i < bus::kSlots; ++i)
        {
            const auto meta = c.leerMeta (i);
            const bool propio = i == dueno.lugar;
            if (! meta.vivo || ! (propio || (meta.rol == bus::rolTestigo && meta.posicion == bus::posCadenaVoz)))
                continue;

            const auto ultimo = c.ultimoCuadro (i);
            if (ultimo == std::numeric_limits<int64_t>::min())
                continue;

            std::lock_guard<std::mutex> l (m);
            auto& med = cadena[i];
            med.lugar = i;
            med.paso = propio ? 1000 : std::max (1, meta.paso);
            med.nombre = propio ? T ("Víctima (salida)")
                                : T ("Testigo #") + juce::String (i + 1).paddedLeft ('0', 2) + T (" (paso ") + juce::String (med.paso) + ")";
            auto& desde = leidoHasta[i];
            const auto inicio = std::max (desde + 1, ultimo - (bus::kFrames - 12));
            for (auto k = inicio; k <= ultimo; ++k)
                if (c.leerCuadro (i, k, re.data(), im.data()))
                    med.cuadros[k] = Forense::medirCuadro (re.data(), im.data(), meta.sampleRate > 0 ? meta.sampleRate : dueno.sr);
            desde = ultimo;
        }
    }

    void analizar()
    {
        std::vector<Segmento> copia;
        std::vector<MedicionCadena> mediciones;
        juce::String l2;
        CodigoPenal cod;
        std::optional<PerfilVoz> prev;
        {
            std::lock_guard<std::mutex> l (m);
            copia = std::move (tramos);
            tramos.clear();
            for (auto& [k, v] : cadena)
                mediciones.push_back (v);
            l2 = letra;
            cod = codigo;
            prev = previo;
        }

        auto r = Forense::analizar (copia, dueno.sr, cod, prev, l2);
        auto informe = Forense::informeCadena (mediciones, r.evidencias, cod);

        std::lock_guard<std::mutex> l (dueno.resultadoMutex);
        dueno.resultadoListo = std::make_unique<ResultadoForense> (std::move (r));
        dueno.cadenaListo = informe;
    }

    VictimaProcessor& dueno;
    std::mutex m;
    std::vector<Segmento> tramos;
    std::map<int, MedicionCadena> cadena;
    std::map<int, int64_t> leidoHasta;
    juce::String letra;
    CodigoPenal codigo = codigosPenales()[0];
    std::optional<PerfilVoz> previo;
    int64_t totalMuestras = 0;
    std::vector<float> temp;

    std::vector<TramoHuella> huella;
    uint8_t ventana[kVentanaAlterada] {};
    int indiceVentana = 0, enVentana = 0, llenos = 0;
    int64_t bloqueActual = std::numeric_limits<int64_t>::min();
    double energia = 0;
    float umbral = -40.0f;
    bool umbralCalculado = false;
};

// ============================================================================
VictimaProcessor::VictimaProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Entrada", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Salida", juce::AudioChannelSet::stereo(), true)),
      parametros (*this, nullptr, "EQ", []
      {
          auto l = eq::crearParametros();
          cadena::agregarParametros (l);
          return l;
      }())
{
    lectorEq.conectar (parametros);
    lectorCadena.conectar (parametros);
    parametros.state.setProperty ("orden", cadena::ordenATexto (cadena::ordenPorDefecto()), nullptr);
    comisaria = bus::Comisaria::obtener();
    lugar = comisaria->reclamar (-1);
    hilo = std::make_unique<Hilo> (*this);
    hilo->startThread();
    startTimerHz (20);
}

VictimaProcessor::~VictimaProcessor()
{
    stopTimer();
    hilo->stopThread (2000);
    if (comisaria->ok() && comisaria->victimaViva())
    {
        comisaria->publicarTabla (comisaria->memoria()->eses, {});
        comisaria->publicarTabla (comisaria->memoria()->frases, {});
    }
    comisaria->liberar (lugar);
}

bool VictimaProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return l.getMainInputChannelSet() == out;
}

void VictimaProcessor::prepareToPlay (double sampleRate, int bloque)
{
    sr = sampleRate;
    mono.assign ((size_t) std::max (bloque, 32) * 2, 0.0f);
    gananciasBloque.assign ((size_t) std::max (bloque, 32) * 2, 1.0f);
    cuadrador.reiniciar();
    for (auto& e : eqEstado)
        e.reset();
    eqFiltro.plano();
    eqDbActual = 0;
    motorEq.preparar (sr, getTotalNumOutputChannels());
    compresor.preparar (sr, getTotalNumOutputChannels());
    saturador.preparar (sr, getTotalNumOutputChannels());
    limitador.preparar (sr, getTotalNumOutputChannels());
    seco.setSize (std::max (2, getTotalNumOutputChannels()), std::max (bloque, 32) * 2);
    monoSeco.assign ((size_t) std::max (bloque, 32) * 2, 0.0f);
    medidor.preparar (sr);
    medidorEntrada.preparar (sr);
    if (comisaria->ok())
        comisaria->escribirMeta (lugar, bus::rolVictima, bus::posPista, 0, nombrePista.isNotEmpty() ? nombrePista : T ("Voz principal"), sr);
}

void VictimaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals sinDenormales;
    const int n = buffer.getNumSamples();
    const int canales = std::min (buffer.getNumChannels(), (int) eqEstado.size());
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
    if (! licencia->activa())
        return; // sin activar, el audio pasa intacto

    const auto pos = leerPosicion (getPlayHead());
    const bool corre = pos.valida && pos.reproduciendo;
    reproduciendoAhora.store (corre, std::memory_order_relaxed);
    cabezalValido.store (pos.valida, std::memory_order_relaxed);
    if (pos.valida)
        posicionCabezal.store (pos.muestra, std::memory_order_relaxed);

    if ((int) gananciasBloque.size() < n)
        return; // bloque más grande de lo anunciado: no reservamos memoria en audio

    // 1) La toma (antes de cualquier sentencia) va al hilo forense.
    if (corre)
    {
        const float* x = aMono (buffer, mono);
        if (colaBloques.getFreeSpace() >= 1 && colaMuestras.getFreeSpace() >= n)
        {
            int a1, n1, a2, n2;
            colaMuestras.prepareToWrite (n, a1, n1, a2, n2);
            std::copy_n (x, n1, muestras.data() + a1);
            std::copy_n (x + n1, n2, muestras.data() + a2);
            colaMuestras.finishedWrite (n1 + n2);

            colaBloques.prepareToWrite (1, a1, n1, a2, n2);
            bloques[(size_t) (n1 > 0 ? a1 : a2)] = { pos.muestra, n };
            colaBloques.finishedWrite (1);
        }
        else
        {
            desborde.store (true);
        }
    }

    auto* plan = buzon.tomar();

    // 2) Escuchar una evidencia (sólo con el transporte parado).
    if (! corre && audicionActiva.load())
    {
        const juce::SpinLock::ScopedTryLockType l (candadoAudicion);
        buffer.clear();
        if (l.isLocked())
        {
            const int quedan = std::min (n, (int) audicion.size() - audicionLeida);
            for (int c = 0; c < buffer.getNumChannels(); ++c)
                for (int i = 0; i < quedan; ++i)
                    buffer.setSample (c, i, audicion[(size_t) (audicionLeida + i)] * audicionGanancia[(size_t) (audicionLeida + i)]);
            audicionLeida += std::max (0, quedan);
            if (audicionLeida >= (int) audicion.size())
                audicionActiva.store (false);
        }
        return;
    }
    if (corre && audicionActiva.load())
        audicionActiva.store (false);

    // 3) Sentencia
    const bool aplicar = corre && plan != nullptr && plan->activo && estadoActual.load() == Estado::casoAbierto;
    if (aplicar && antes.load())
    {
        buffer.applyGain (plan->compensacionAntes); // "Apelar": antes, al mismo volumen
    }
    else if (aplicar && ! plan->ev.empty())
    {
        const auto& ev = plan->ev;
        const int64_t fadeEse = std::max<int64_t> (1, (int64_t) (kFadeEseSeg * sr));
        const int64_t fadeAsp = std::max<int64_t> (1, (int64_t) (kFadeAspSeg * sr));
        const int64_t margen = std::max (fadeEse, fadeAsp);
        const int64_t p0 = pos.muestra;

        auto primero = std::lower_bound (ev.begin(), ev.end(), p0 - margen,
                                         [] (const Plan::Ev& e, int64_t p) { return e.fin < p; });
        const size_t desde = (size_t) std::distance (ev.begin(), primero);

        auto envolvente = [] (const Plan::Ev& e, int64_t p, int64_t fade) -> float
        {
            float w;
            if (p < e.ini) w = 1.0f - (float) (e.ini - p) / (float) fade;
            else if (p > e.fin) w = 1.0f - (float) (p - e.fin) / (float) fade;
            else w = 1.0f;
            w = juce::jlimit (0.0f, 1.0f, w);
            return 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * w);
        };

        bool hayEse = false;
        for (int i = 0; i < n; ++i)
        {
            const int64_t p = p0 + i;
            float g = 1.0f;
            for (size_t j = desde; j < ev.size() && ev[j].ini - margen <= p; ++j)
            {
                const auto& e = ev[j];
                if (e.aspereza || p < e.ini - fadeEse || p > e.fin + fadeEse)
                    continue;
                g = std::min (g, 1.0f + (e.g - 1.0f) * envolvente (e, p, fadeEse));
            }
            gananciasBloque[(size_t) i] = g;
            hayEse = hayEse || g < 0.9999f;
        }
        if (hayEse)
            for (int c = 0; c < buffer.getNumChannels(); ++c)
                juce::FloatVectorOperations::multiply (buffer.getWritePointer (c), gananciasBloque.data(), n);

        // EQ dinámico en las asperezas, actualizado cada 32 muestras.
        for (int i0 = 0; i0 < n; i0 += 32)
        {
            const int64_t p = p0 + i0;
            float objetivo = 0.0f, hz = eqHzActual;
            for (size_t j = desde; j < ev.size() && ev[j].ini - margen <= p; ++j)
            {
                const auto& e = ev[j];
                if (! e.aspereza || p < e.ini - fadeAsp || p > e.fin + fadeAsp)
                    continue;
                objetivo = std::min (objetivo, e.eqDb * envolvente (e, p, fadeAsp));
                hz = e.hz;
            }
            if (std::abs (objetivo - eqDbActual) > 0.01f || std::abs (hz - eqHzActual) > 1.0f)
            {
                eqDbActual = objetivo;
                eqHzActual = hz;
                if (std::abs (eqDbActual) < 0.01f)
                    eqFiltro.plano();
                else
                    eqFiltro.pico (sr, eqHzActual, 1.4, eqDbActual);
            }
            if (std::abs (eqDbActual) >= 0.01f)
            {
                const int m = std::min (32, n - i0);
                for (int c = 0; c < canales; ++c)
                {
                    auto* d = buffer.getWritePointer (c) + i0;
                    for (int i = 0; i < m; ++i)
                        d[i] = eqEstado[(size_t) c].procesar (eqFiltro, d[i]);
                }
            }
        }
    }

    // 4) Escena del crimen: la cadena (EQ, compresor, saturación, limitador) en el
    //    orden elegido. En "Apelar" del Detective, el EQ suena como estaba antes de su sentencia.
    if (seco.getNumSamples() >= n)
    {
        const int ch = std::min (buffer.getNumChannels(), seco.getNumChannels());
        for (int c = 0; c < ch; ++c)
            seco.copyFrom (c, 0, buffer, c, 0, n);
        juce::AudioBuffer<float> vistaSeco (seco.getArrayOfWritePointers(), ch, n);

        auto ajustes = lectorEq.leer();
        if (antesEqListo.load (std::memory_order_acquire) && comisaria->ok() && comisaria->eqSuspendida())
        {
            const juce::SpinLock::ScopedTryLockType l (candadoAntesEq);
            if (l.isLocked())
                ajustes = antesEq;
        }
        const auto cad = lectorCadena.leer();
        for (auto m : cadena::desempacar (ordenEmpacado.load (std::memory_order_relaxed)))
        {
            switch (m)
            {
                case cadena::modEq:         motorEq.procesar (buffer, ajustes); break;
                case cadena::modCompresor:  if (cad.comp.encendido) compresor.procesar (buffer, cad.comp); else compresor.reiniciar(); break;
                case cadena::modSaturacion: if (cad.sat.encendido) saturador.procesar (buffer, cad.sat); else saturador.reiniciar(); break;
                case cadena::modLimitador:  if (cad.lim.encendido) limitador.procesar (buffer, cad.lim); else limitador.reiniciar(); break;
                default: break;
            }
        }

        // Antes y después al mismo volumen: se mide cuánto cambia el nivel la cadena
        // (~3 s) y el "antes" se escucha con esa diferencia compensada.
        if (corre)
        {
            double ps = 0, pm = 0;
            for (int c = 0; c < ch; ++c)
            {
                const auto* x = seco.getReadPointer (c);
                const auto* y = buffer.getReadPointer (c);
                for (int i = 0; i < n; ++i)
                {
                    ps += (double) x[i] * x[i];
                    pm += (double) y[i] * y[i];
                }
            }
            const double k = std::exp (-(double) n / (3.0 * sr));
            potSeco = potSeco * k + ps * (1.0 - k);
            potMojado = potMojado * k + pm * (1.0 - k);
            if (potSeco > 1.0e-12 && potMojado > 1.0e-12)
                compCadenaDb.store (juce::jlimit (-18.0f, 18.0f, aDb (potMojado / potSeco)), std::memory_order_relaxed);
            medidorEntrada.procesar (aMono (vistaSeco, monoSeco), n);
        }
        if (antesCadena.load (std::memory_order_relaxed))
        {
            const float g = desdeDbAGanancia (compCadenaDb.load (std::memory_order_relaxed));
            for (int c = 0; c < ch; ++c)
            {
                buffer.copyFrom (c, 0, seco, c, 0, n);
                buffer.applyGain (c, 0, n, g);
            }
        }
    }

    // 5) Lo que sale de la voz va a la Comisaría para el Detective, y al medidor de dinámica.
    const float* salida = aMono (buffer, mono);
    if (corre)
        medidor.procesar (salida, n);
    if (comisaria->ok() && lugar >= 0)
    {
        cuadrador.procesar (salida, nullptr, n, pos.muestra, corre,
                            [this] (int64_t p, const float* reim, const float*, float pico) { comisaria->escribirCuadro (lugar, p, reim, nullptr, pico); });
    }
}

// ----------------------------------------------------------------------------
void VictimaProcessor::timerCallback()
{
    licencia->revisar();
    buzon.vaciarBasura();

    if (comisaria->ok() && lugar >= 0)
    {
        comisaria->latido (lugar);
        if (estadoActual.load() == Estado::casoAbierto)
            comisaria->latidoVictima();
        if (++contadorPublicacion % 100 == 0) // cada 5 s
        {
            comisaria->escribirMeta (lugar, bus::rolVictima, bus::posPista, 0, nombrePista.isNotEmpty() ? nombrePista : T ("Voz principal"), sr);
            publicarEnComisaria();
        }
    }

    revisarSentenciaEq();
    revisarCodigoPenal();
    medidorEntrada.recoger();
    if (medidor.recoger() && ++contadorDinamica % 10 == 0) // cada ~0,5 s mientras suena
    {
        informeDinamica = medidor.informe (codigo());
        informeEntrada = medidorEntrada.informe (codigo());
        sendChangeMessage();
    }

    const auto est = estadoActual.load();
    if (est == Estado::investigando)
    {
        // Cuando el transporte se para después de escuchar la toma, se cierra solo.
        if (reproduciendoAhora.load())
            ultimoSonando = juce::Time::getMillisecondCounter();
        else if (segundosGrabados.load() > 3.0 && juce::Time::getMillisecondCounter() - (juce::uint32) ultimoSonando > 600)
            cerrarInvestigacion();
        sendChangeMessage();
    }

    std::unique_ptr<ResultadoForense> r;
    juce::String cadenaTexto;
    {
        std::lock_guard<std::mutex> l (resultadoMutex);
        r = std::move (resultadoListo);
        cadenaTexto = cadenaListo;
    }
    if (r != nullptr)
    {
        textoCadena = cadenaTexto;
        recibirResultado (std::move (*r));
    }

    if (alterada.load() != alteradaAvisada)
    {
        alteradaAvisada = alterada.load();
        sendChangeMessage();
    }
}

void VictimaProcessor::revisarCodigoPenal()
{
    if (! comisaria->ok())
        return;
    bool cambio = false;
    const int g = comisaria->leerCodigo (seqCodigoVista, cambio);
    const bool dictado = comisaria->hayCodigoDictado();
    if (dictado != codigoDictado)
    {
        codigoDictado = dictado;
        sendChangeMessage();
    }
    // Con un Detective en el master, la Víctima sigue su código penal.
    if (dictado && juce::jlimit (0, 5, g) != genero)
        cambiarGenero (g);
}

void VictimaProcessor::revisarSentenciaEq()
{
    if (! comisaria->ok())
        return;
    bool cambio = false;
    const auto p = comisaria->leerEq (seqEqVista, cambio);
    if (! cambio)
        return;

    if (p.activa)
    {
        // Una sentencia nueva: se guarda cómo estaba (si ya había una, se conserva el "antes" original).
        if (! hayAntesEq)
        {
            const juce::SpinLock::ScopedLockType l (candadoAntesEq);
            antesEq = lectorEq.leer();
            hayAntesEq = true;
            antesEqListo.store (true, std::memory_order_release);
        }
        eq::escribirTodo (parametros, eq::aplicar (antesEq, p));
        textoSentenciaEq = p.describir();
    }
    else if (hayAntesEq)
    {
        // El Detective deshizo: vuelve como estaba.
        antesEqListo.store (false, std::memory_order_release);
        eq::Ajustes previo;
        {
            const juce::SpinLock::ScopedLockType l (candadoAntesEq);
            previo = antesEq;
            hayAntesEq = false;
        }
        eq::escribirTodo (parametros, previo);
        textoSentenciaEq.clear();
    }
    sendChangeMessage();
}

void VictimaProcessor::medirDinamicaDeNuevo()
{
    medidor.reiniciar();
    medidorEntrada.reiniciar();
    informeDinamica = medidor.informe (codigo());
    informeEntrada = medidorEntrada.informe (codigo());
    sendChangeMessage();
}

void VictimaProcessor::setOrden (const cadena::Orden& o)
{
    ordenEmpacado.store (cadena::empacar (o));
    parametros.state.setProperty ("orden", cadena::ordenATexto (o), nullptr);
    sendChangeMessage();
}

void VictimaProcessor::proponerCadena()
{
    informeEntrada = medidorEntrada.informe (codigo());
    const auto p = Dinamica::proponer (informeEntrada, lectorCadena.leer());
    propuestaTexto = p.texto;
    if (p.lista)
    {
        if (! hayAntesPropuesta)
        {
            antesPropuesta = lectorCadena.leer();
            ordenAntesPropuesta = orden();
            hayAntesPropuesta = true;
        }
        cadena::escribirTodo (parametros, p.ajustes);
        setOrden (p.orden);
    }
    sendChangeMessage();
}

void VictimaProcessor::deshacerPropuesta()
{
    if (! hayAntesPropuesta)
        return;
    cadena::escribirTodo (parametros, antesPropuesta);
    setOrden (ordenAntesPropuesta);
    hayAntesPropuesta = false;
    propuestaTexto.clear();
    sendChangeMessage();
}

void VictimaProcessor::abrirCaso()
{
    pararEscucha();
    alterada.store (false);
    hilo->vigilar ({});
    ejecutada = false;
    reconstruirPlan();
    std::optional<PerfilVoz> previo = PerfilVoz::cargar (artista);
    if (! previo && perfilVoz.tomasAnalizadas > 0)
        previo = perfilVoz;
    hilo->empezar (letra, codigo(), previo);
    ultimoSonando = juce::Time::getMillisecondCounter();
    estadoActual.store (Estado::investigando);
    textoInforme = T ("MODO INVESTIGACIÓN. Dale play a la toma entera, de principio a fin. "
                      "Cuando pares, abro el expediente.");
    sendChangeMessage();
}

void VictimaProcessor::cerrarInvestigacion()
{
    if (estadoActual.load() != Estado::investigando)
        return;
    hilo->investigando.store (false);
    estadoActual.store (Estado::analizando);
    textoInforme = T ("Analizando la evidencia...");
    hilo->pedido.store (true);
    hilo->notify();
    sendChangeMessage();
}

void VictimaProcessor::cancelarInvestigacion()
{
    hilo->investigando.store (false);
    estadoActual.store (caso.empty() ? Estado::sinCaso : Estado::casoAbierto);
    if (! caso.empty())
        hilo->vigilar (huella);
    textoInforme = resumen();
    sendChangeMessage();
}

void VictimaProcessor::recibirResultado (ResultadoForense r)
{
    caso = std::move (r.evidencias);
    ++version;
    frases = std::move (r.frases);
    huella = std::move (r.huella);
    const auto artistaAnterior = artista;
    perfilVoz = r.perfil;
    perfilVoz.artista = artistaAnterior;
    if (artista.isNotEmpty())
        perfilVoz.guardar();

    deshacerGanancias.clear();
    ejecutada = false;
    antes.store (false);
    alterada.store (false);
    estadoActual.store (Estado::casoAbierto);
    hilo->vigilar (huella);
    reconstruirPlan();
    publicarEnComisaria();

    textoInforme = resumen();
    if (r.eventosAlineados == 0 && letra.trim().isNotEmpty())
        textoInforme << T ("\nNo pude alinear la letra con las eses.");
    sendChangeMessage();
}

juce::String VictimaProcessor::resumen() const
{
    if (caso.empty())
        return estadoActual.load() == Estado::casoAbierto ? T ("Expediente abierto: no encontré eses ni asperezas en esta toma.")
                                                         : T ("Sin caso abierto. Apretá \"Abrir el caso\" y reproducí la toma entera.");
    int suaves = 0, duras = 0, asp = 0, peligrosas = 0;
    for (auto& e : caso)
    {
        if (e.tipo == TipoEvidencia::suave) ++suaves;
        else if (e.tipo == TipoEvidencia::dura) ++duras;
        else ++asp;
        if (e.peligroDb > 0.0f) ++peligrosas;
    }
    juce::String t;
    t << T ("EXPEDIENTE: ") << (suaves + duras) << T (" eses (") << suaves << T (" suaves, ") << duras << T (" duras) y ")
      << asp << T (" asperezas. ") << peligrosas << T (" se pasan de lo que tolera el código penal (") << codigo().nombre
      << T (").\nPerfil de la víctima: eses en ") << textoHz (perfilVoz.essHz) << T (", raspa cerca de ") << textoHz (perfilVoz.asperezaHz) << ".";
    if (ejecutada)
        t << T ("\nSENTENCIA EN EJECUCIÓN.");
    return t;
}

void VictimaProcessor::cambiarGenero (int g)
{
    genero = juce::jlimit (0, 5, g);
    for (auto& e : caso)
        Forense::dictarSugerencia (e, codigo());
    if (estadoActual.load() == Estado::casoAbierto)
        textoInforme = resumen();
    informeDinamica = medidor.informe (codigo());
    informeEntrada = medidorEntrada.informe (codigo());
    sendChangeMessage();
}

// ----------------------------------------------------------------------------
void VictimaProcessor::guardarParaDeshacer()
{
    deshacerGanancias.clear();
    for (auto& e : caso)
        deshacerGanancias.push_back (e.gananciaDb);
}

void VictimaProcessor::setGanancia (int i, float db)
{
    if (i < 0 || i >= (int) caso.size())
        return;
    auto& e = caso[(size_t) i];
    const float maximo = e.tipo == TipoEvidencia::aspereza ? 12.0f : 24.0f;
    e.gananciaDb = juce::jlimit (-maximo, 0.0f, db);
    reconstruirPlan();
}

void VictimaProcessor::moverGanancias (const std::vector<int>& indices, float delta)
{
    for (auto i : indices)
        if (i >= 0 && i < (int) caso.size())
        {
            auto& e = caso[(size_t) i];
            const float maximo = e.tipo == TipoEvidencia::aspereza ? 12.0f : 24.0f;
            e.gananciaDb = juce::jlimit (-maximo, 0.0f, e.gananciaDb + delta);
        }
    reconstruirPlan();
    sendChangeMessage();
}

void VictimaProcessor::sentenciaSugerida()
{
    guardarParaDeshacer();
    for (auto& e : caso)
    {
        Forense::dictarSugerencia (e, codigo());
        e.gananciaDb = e.sugeridaDb;
    }
    reconstruirPlan();
    sendChangeMessage();
}

void VictimaProcessor::ejecutarSentencia()
{
    ejecutada = true;
    antes.store (false);
    reconstruirPlan();
    textoInforme = resumen();
    sendChangeMessage();
}

void VictimaProcessor::apelar (bool escucharAntes)
{
    antes.store (escucharAntes);
    sendChangeMessage();
}

void VictimaProcessor::deshacer()
{
    if (deshacerGanancias.size() == caso.size())
        for (size_t i = 0; i < caso.size(); ++i)
            caso[i].gananciaDb = deshacerGanancias[i];
    else
        for (auto& e : caso)
            e.gananciaDb = 0.0f;
    deshacerGanancias.clear();
    ejecutada = false;
    antes.store (false);
    reconstruirPlan();
    textoInforme = resumen();
    sendChangeMessage();
}

void VictimaProcessor::reconstruirPlan()
{
    auto plan = std::make_unique<Plan>();
    plan->activo = ejecutada;
    for (auto& e : caso)
    {
        if (e.gananciaDb > -0.05f)
            continue;
        Plan::Ev ev {};
        ev.ini = e.inicio;
        ev.fin = e.fin;
        ev.aspereza = e.tipo == TipoEvidencia::aspereza;
        ev.g = ev.aspereza ? 1.0f : desdeDbAGanancia (e.gananciaDb);
        ev.eqDb = ev.aspereza ? e.gananciaDb : 0.0f;
        ev.hz = e.frecuenciaHz > 0 ? e.frecuenciaHz : perfilVoz.asperezaHz;
        plan->ev.push_back (ev);
    }
    std::sort (plan->ev.begin(), plan->ev.end(), [] (const Plan::Ev& a, const Plan::Ev& b) { return a.fin < b.fin; });

    // Compensación para "Apelar": el "antes" suena con el mismo volumen que el "después".
    double e0 = 0, e1 = 0;
    for (auto& t : huella)
        for (size_t k = 0; k < t.db.size(); ++k)
        {
            const double pot = std::pow (10.0, t.db[k] / 10.0);
            const int64_t centro = (t.primerBloque + (int64_t) k) * TramoHuella::kBloque + TramoHuella::kBloque / 2;
            float g = 1.0f;
            for (auto& ev : plan->ev)
                if (! ev.aspereza && centro >= ev.ini && centro <= ev.fin)
                    g = std::min (g, ev.g);
            e0 += pot;
            e1 += pot * g * g;
        }
    compensacionDb = (e0 > 0 && e1 > 0) ? aDb (e1) - aDb (e0) : 0.0f;
    plan->compensacionAntes = desdeDbAGanancia (compensacionDb);

    buzon.enviar (std::move (plan));
}

void VictimaProcessor::publicarEnComisaria()
{
    if (! comisaria->ok() || estadoActual.load() != Estado::casoAbierto)
        return;
    std::vector<bus::Intervalo> eses;
    for (auto& e : caso)
        if (e.tipo != TipoEvidencia::aspereza)
            eses.push_back ({ e.inicio, e.fin });
    comisaria->publicarTabla (comisaria->memoria()->eses, eses);
    comisaria->publicarTabla (comisaria->memoria()->frases, frases);
    comisaria->latidoVictima();
}

// ----------------------------------------------------------------------------
void VictimaProcessor::escuchar (int i, bool enContexto)
{
    if (i < 0 || i >= (int) caso.size() || reproduciendoAhora.load())
        return;
    const auto& e = caso[(size_t) i];
    if (e.clip.empty())
        return;

    // Sola: sólo la ese (con 15 ms de aire). En contexto: el recorte entero.
    int64_t desde = e.clipInicio, hasta = e.clipInicio + (int64_t) e.clip.size();
    if (! enContexto)
    {
        const auto aire = (int64_t) (0.015 * sr);
        desde = std::max (desde, e.inicio - aire);
        hasta = std::min (hasta, e.fin + aire);
    }

    std::vector<float> a, g;
    for (auto p = desde; p < hasta; ++p)
    {
        a.push_back ((float) e.clip[(size_t) (p - e.clipInicio)] / 32767.0f);
        // Se escucha con el fader actual, así se oye la sentencia antes de ejecutarla.
        float gan = 1.0f;
        if (e.tipo != TipoEvidencia::aspereza && p >= e.inicio && p <= e.fin)
            gan = desdeDbAGanancia (e.gananciaDb);
        g.push_back (gan);
    }
    // Fundidos de 5 ms para que no haga clic.
    const int f = std::min ((int) a.size() / 2, (int) (0.005 * sr));
    for (int k = 0; k < f; ++k)
    {
        const float w = (float) k / (float) f;
        a[(size_t) k] *= w;
        a[a.size() - 1 - (size_t) k] *= w;
    }

    const juce::SpinLock::ScopedLockType l (candadoAudicion);
    audicion = std::move (a);
    audicionGanancia = std::move (g);
    audicionInicio = desde;
    audicionLeida = 0;
    audicionActiva.store (true);
}

void VictimaProcessor::pararEscucha()
{
    audicionActiva.store (false);
}

// ----------------------------------------------------------------------------
void VictimaProcessor::updateTrackProperties (const TrackProperties& p)
{
    if (p.name.has_value())
    {
        const auto nombre = *p.name;
        juce::MessageManager::callAsync ([this, nombre] { nombrePista = nombre; });
    }
}

void VictimaProcessor::getStateInformation (juce::MemoryBlock& destino)
{
    juce::ValueTree v ("CULPABLE_VICTIMA");
    v.setProperty ("version", 1, nullptr);
    v.setProperty ("letra", letra, nullptr);
    v.setProperty ("artista", artista, nullptr);
    v.setProperty ("genero", genero, nullptr);
    v.setProperty ("sobrio", sobrio, nullptr);
    v.setProperty ("ejecutada", ejecutada, nullptr);
    v.setProperty ("lugar", lugar, nullptr);
    v.setProperty ("casoAbierto", estadoActual.load() == Estado::casoAbierto, nullptr);
    v.setProperty ("informeCadena", textoCadena, nullptr);
    v.appendChild (perfilVoz.aArbol(), nullptr);
    v.appendChild (parametros.copyState(), nullptr);

    juce::ValueTree evs ("EVIDENCIAS");
    for (auto& e : caso)
    {
        juce::ValueTree x ("EV");
        x.setProperty ("n", e.numero, nullptr);
        x.setProperty ("tipo", (int) e.tipo, nullptr);
        x.setProperty ("ini", (juce::int64) e.inicio, nullptr);
        x.setProperty ("fin", (juce::int64) e.fin, nullptr);
        x.setProperty ("nivel", e.nivelRelDb, nullptr);
        x.setProperty ("peligro", e.peligroDb, nullptr);
        x.setProperty ("hz", e.frecuenciaHz, nullptr);
        x.setProperty ("sug", e.sugeridaDb, nullptr);
        x.setProperty ("gan", e.gananciaDb, nullptr);
        x.setProperty ("palabra", e.palabra, nullptr);
        x.setProperty ("cons", e.letraConsonante, nullptr);
        x.setProperty ("clipIni", (juce::int64) e.clipInicio, nullptr);
        x.setProperty ("clip", juce::var (juce::MemoryBlock (e.clip.data(), e.clip.size() * sizeof (int16_t))), nullptr);
        evs.appendChild (x, nullptr);
    }
    v.appendChild (evs, nullptr);

    juce::MemoryOutputStream frasesBin, huellaBin;
    for (auto& f : frases)
    {
        frasesBin.writeInt64 (f.inicio);
        frasesBin.writeInt64 (f.fin);
    }
    for (auto& h : huella)
    {
        huellaBin.writeInt64 (h.primerBloque);
        huellaBin.writeInt ((int) h.db.size());
        huellaBin.write (h.db.data(), h.db.size());
    }
    v.setProperty ("frases", juce::var (frasesBin.getMemoryBlock()), nullptr);
    v.setProperty ("huella", juce::var (huellaBin.getMemoryBlock()), nullptr);

    juce::MemoryOutputStream out (destino, false);
    juce::GZIPCompressorOutputStream gz (out);
    v.writeToStream (gz);
}

void VictimaProcessor::setStateInformation (const void* datos, int tam)
{
    auto v = juce::ValueTree::readFromGZIPData (datos, (size_t) tam);
    if (! v.hasType ("CULPABLE_VICTIMA"))
        return;

    letra = v.getProperty ("letra").toString();
    artista = v.getProperty ("artista").toString();
    genero = (int) v.getProperty ("genero", 0);
    sobrio = (bool) v.getProperty ("sobrio", false);
    ejecutada = (bool) v.getProperty ("ejecutada", false);
    textoCadena = v.getProperty ("informeCadena").toString();
    perfilVoz = PerfilVoz::desdeArbol (v.getChildWithName ("PERFIL"));
    if (auto p = v.getChildWithName (parametros.state.getType()); p.isValid())
    {
        parametros.replaceState (p.createCopy());
        ordenEmpacado.store (cadena::empacar (cadena::ordenDesdeTexto (parametros.state.getProperty ("orden").toString())));
    }

    lugarPreferido = (int) v.getProperty ("lugar", -1);
    if (lugarPreferido >= 0 && lugarPreferido != lugar && comisaria->ok())
    {
        const int nuevo = comisaria->reclamar (lugarPreferido);
        if (nuevo == lugarPreferido)
        {
            comisaria->liberar (lugar);
            lugar = nuevo;
        }
        else if (nuevo >= 0)
            comisaria->liberar (nuevo);
    }

    caso.clear();
    ++version;
    for (auto x : v.getChildWithName ("EVIDENCIAS"))
    {
        Evidencia e;
        e.numero = x.getProperty ("n");
        e.tipo = (TipoEvidencia) (int) x.getProperty ("tipo");
        e.inicio = (juce::int64) x.getProperty ("ini");
        e.fin = (juce::int64) x.getProperty ("fin");
        e.nivelRelDb = x.getProperty ("nivel");
        e.peligroDb = x.getProperty ("peligro");
        e.frecuenciaHz = x.getProperty ("hz");
        e.sugeridaDb = x.getProperty ("sug");
        e.gananciaDb = x.getProperty ("gan");
        e.palabra = x.getProperty ("palabra").toString();
        e.letraConsonante = x.getProperty ("cons").toString();
        e.clipInicio = (juce::int64) x.getProperty ("clipIni");
        if (auto* mb = x.getProperty ("clip").getBinaryData())
        {
            e.clip.resize (mb->getSize() / sizeof (int16_t));
            std::memcpy (e.clip.data(), mb->getData(), e.clip.size() * sizeof (int16_t));
        }
        caso.push_back (std::move (e));
    }

    frases.clear();
    if (auto* mb = v.getProperty ("frases").getBinaryData())
    {
        juce::MemoryInputStream in (*mb, false);
        while (in.getNumBytesRemaining() >= 16)
        {
            bus::Intervalo f;
            f.inicio = in.readInt64();
            f.fin = in.readInt64();
            frases.push_back (f);
        }
    }
    huella.clear();
    if (auto* mb = v.getProperty ("huella").getBinaryData())
    {
        juce::MemoryInputStream in (*mb, false);
        while (in.getNumBytesRemaining() >= 12)
        {
            TramoHuella h;
            h.primerBloque = in.readInt64();
            const int n = in.readInt();
            if (n < 0 || n > in.getNumBytesRemaining())
                break;
            h.db.resize ((size_t) n);
            in.read (h.db.data(), n);
            huella.push_back (std::move (h));
        }
    }

    const bool abierto = (bool) v.getProperty ("casoAbierto", false);
    estadoActual.store (abierto ? Estado::casoAbierto : Estado::sinCaso);
    if (abierto)
        hilo->vigilar (huella);
    reconstruirPlan();
    publicarEnComisaria();
    textoInforme = resumen();
    sendChangeMessage();
}

juce::AudioProcessorEditor* VictimaProcessor::createEditor()
{
    return new VictimaEditor (*this);
}

} // namespace culpable

#ifndef CULPABLE_BANCO
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new culpable::VictimaProcessor();
}
#endif
