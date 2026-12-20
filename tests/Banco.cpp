// Banco de pruebas: una sesión simulada con Víctima, Testigos y Detective, como si
// estuvieran en un DAW (mismo reloj de línea de tiempo), más capturas de las ventanas.
#include "core/Cuadrador.h"
#include "detective/DetectiveEditor.h"
#include "detective/DetectiveProcessor.h"
#include "testigo/TestigoEditor.h"
#include "testigo/TestigoProcessor.h"
#include "victima/VictimaEditor.h"
#include "victima/VictimaProcessor.h"

#include <iostream>

using namespace culpable;

static int fallas = 0;
#define CHEQUEAR(cond, msg) do { if (! (cond)) { ++fallas; std::cout << "  FALLA: " << msg << "\n"; } else std::cout << "  ok: " << msg << "\n"; } while (0)

struct Cabezal : juce::AudioPlayHead
{
    int64_t muestra = 0;
    bool sonando = false;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setTimeInSamples (muestra);
        p.setTimeInSeconds ((double) muestra / 48000.0);
        p.setIsPlaying (sonando);
        return p;
    }
};

constexpr double kSr = 48000.0;
constexpr int kBloque = 512;

struct Senales
{
    std::vector<float> voz, hats, pad;
    std::vector<float> bombo, anchoL, anchoR; // en silencio salvo que se pidan
    std::vector<std::pair<int64_t, int64_t>> eses;
};

static Senales generar (double segundos, bool bombo = false, bool ancho = false, bool tapa = false)
{
    Senales s;
    const int n = (int) (segundos * kSr);
    s.voz.assign ((size_t) n, 0.0f);
    s.hats.assign ((size_t) n, 0.0f);
    s.pad.assign ((size_t) n, 0.0f);
    s.bombo.assign ((size_t) n, 0.0f);
    s.anchoL.assign ((size_t) n, 0.0f);
    s.anchoR.assign ((size_t) n, 0.0f);
    juce::Random r (11);

    juce::IIRFilter hp1, hp2, hh1, hh2, bp;
    hp1.setCoefficients (juce::IIRCoefficients::makeHighPass (kSr, 5000.0));
    hp2.setCoefficients (juce::IIRCoefficients::makeHighPass (kSr, 5000.0));
    hh1.setCoefficients (juce::IIRCoefficients::makeHighPass (kSr, 7000.0));
    hh2.setCoefficients (juce::IIRCoefficients::makeHighPass (kSr, 7000.0));
    bp.setCoefficients (juce::IIRCoefficients::makeBandPass (kSr, 900.0, 0.5));

    // Voz: arranca a 0,5 s; vocal 0,35 s + ese 0,11 s + pausa 0,12 s
    int i = (int) (0.5 * kSr);
    double fase = 0;
    while (i < n - (int) (0.6 * kSr))
    {
        for (int k = 0; k < (int) (0.35 * kSr); ++k, ++i)
        {
            fase += 180.0 / kSr;
            float x = 0;
            for (int h = 1; h <= 20; ++h)
                x += (float) std::sin (juce::MathConstants<double>::twoPi * fase * h) / (float) h;
            s.voz[(size_t) i] = 0.2f * x;
        }
        const int ese = (int) (0.11 * kSr);
        s.eses.emplace_back (i, i + ese);
        for (int k = 0; k < ese; ++k, ++i)
        {
            const float env = std::sin (juce::MathConstants<float>::pi * (float) k / (float) ese);
            s.voz[(size_t) i] = 0.8f * env * hp2.processSingleSampleRaw (hp1.processSingleSampleRaw (r.nextFloat() * 2.0f - 1.0f));
        }
        i += (int) (0.12 * kSr);
    }

    // Hi-hat: un golpe cada 0,145 s (cae seguido sobre las eses)
    for (int g = 0; g < n; g += (int) (0.145 * kSr))
        for (int k = 0; k < (int) (0.04 * kSr) && g + k < n; ++k)
            s.hats[(size_t) (g + k)] = 1.2f * std::exp (-(float) k / (0.01f * (float) kSr)) * hh2.processSingleSampleRaw (hh1.processSingleSampleRaw (r.nextFloat() * 2.0f - 1.0f));

    for (int k = 0; k < n; ++k)
        s.pad[(size_t) k] = 0.15f * bp.processSingleSampleRaw (r.nextFloat() - 0.5f);

    // Pad que tapa la voz: además suena fuerte entre 1 y 4 kHz.
    if (tapa)
    {
        juce::IIRFilter t1;
        t1.setCoefficients (juce::IIRCoefficients::makeBandPass (kSr, 2000.0, 0.7));
        for (int k = 0; k < n; ++k)
            s.pad[(size_t) k] += 1.0f * t1.processSingleSampleRaw (r.nextFloat() - 0.5f);
    }

    // Bombo: un golpe grave cada 0,5 s, con un ataque que manda los picos del master.
    if (bombo)
        for (int g = (int) (0.25 * kSr); g < n; g += (int) (0.5 * kSr))
        {
            double fase = 0;
            for (int k = 0; k < (int) (0.25 * kSr) && g + k < n; ++k)
            {
                const double t = (double) k / kSr;
                fase += (50.0 + 90.0 * std::exp (-t / 0.02)) / kSr;
                s.bombo[(size_t) (g + k)] = (float) (0.95 * std::exp (-t / 0.07) * std::sin (juce::MathConstants<double>::twoPi * fase));
            }
        }

    // Sinte ancho: el canal derecho quedó con la polaridad dada vuelta (y un poco más bajo).
    if (ancho)
    {
        juce::IIRFilter a1, a2;
        a1.setCoefficients (juce::IIRCoefficients::makeBandPass (kSr, 400.0, 0.7));
        a2.setCoefficients (juce::IIRCoefficients::makeBandPass (kSr, 1500.0, 0.7));
        for (int k = 0; k < n; ++k)
        {
            const float x = 3.0f * a1.processSingleSampleRaw (r.nextFloat() - 0.5f) + 1.8f * a2.processSingleSampleRaw (r.nextFloat() - 0.5f);
            s.anchoL[(size_t) k] = x;
            s.anchoR[(size_t) k] = -0.85f * x;
        }
    }
    return s;
}

struct Sesion
{
    Cabezal cabezal;
    TestigoProcessor entradaVoz, hats, pad, bombo, ancho;
    VictimaProcessor victima;
    DetectiveProcessor detective;
    Biquad brillo;              // un "EQ" en la cadena de la voz que sube las eses
    std::array<EstadoBiquad, 2> estBrillo {};
    juce::AudioBuffer<float> bv { 2, kBloque }, bh { 2, kBloque }, bp { 2, kBloque }, bb { 2, kBloque }, ba { 2, kBloque }, bm { 2, kBloque };
    std::vector<float> picoMaster; // max(|L|, |R|) del master, muestra por muestra, desde el último tocar()
    int64_t inicioPicos = 0;
    juce::MidiBuffer midi;

    Sesion()
    {
        for (juce::AudioProcessor* p : std::initializer_list<juce::AudioProcessor*> { &entradaVoz, &hats, &pad, &bombo, &ancho, &victima, &detective })
        {
            p->setPlayHead (&cabezal);
            p->setPlayConfigDetails (2, 2, kSr, kBloque);
            p->prepareToPlay (kSr, kBloque);
        }
        entradaVoz.setPosicion (bus::posCadenaVoz, 1);
        entradaVoz.setNombreManual ("Voz (entrada)");
        hats.setNombreManual ("Hi-hat");
        pad.setNombreManual ("Pad");
        bombo.setNombreManual ("Bombo");
        ancho.setNombreManual ("Sinte ancho");
        victima.nombrePista = "Voz principal";
        brillo.estanteAgudo (kSr, 4500.0, 5.0);
    }

    /** Reproduce [desde, hasta) segundos. Devuelve la salida de la Víctima y la de los hats. */
    void tocar (const Senales& s, double desde, double hasta, std::vector<float>* salidaVoz = nullptr,
                std::vector<float>* salidaHats = nullptr, double marcarEn = -1.0)
    {
        cabezal.sonando = true;
        picoMaster.clear();
        inicioPicos = (int64_t) (desde * kSr);
        for (int64_t p = (int64_t) (desde * kSr); p + kBloque <= (int64_t) (hasta * kSr); p += kBloque)
        {
            cabezal.muestra = p;
            for (int c = 0; c < 2; ++c)
            {
                bv.copyFrom (c, 0, s.voz.data() + p, kBloque);
                bh.copyFrom (c, 0, s.hats.data() + p, kBloque);
                bp.copyFrom (c, 0, s.pad.data() + p, kBloque);
                bb.copyFrom (c, 0, s.bombo.data() + p, kBloque);
            }
            ba.copyFrom (0, 0, s.anchoL.data() + p, kBloque);
            ba.copyFrom (1, 0, s.anchoR.data() + p, kBloque);
            entradaVoz.processBlock (bv, midi);
            for (int c = 0; c < 2; ++c)
            {
                auto* d = bv.getWritePointer (c);
                for (int i = 0; i < kBloque; ++i)
                    d[i] = estBrillo[(size_t) c].procesar (brillo, d[i]);
            }
            victima.processBlock (bv, midi);
            hats.processBlock (bh, midi);
            pad.processBlock (bp, midi);
            bombo.processBlock (bb, midi);
            ancho.processBlock (ba, midi);

            if (salidaVoz != nullptr)
                salidaVoz->insert (salidaVoz->end(), bv.getReadPointer (0), bv.getReadPointer (0) + kBloque);
            if (salidaHats != nullptr)
                salidaHats->insert (salidaHats->end(), bh.getReadPointer (0), bh.getReadPointer (0) + kBloque);

            for (int c = 0; c < 2; ++c)
            {
                bm.copyFrom (c, 0, bv, c, 0, kBloque);
                bm.addFrom (c, 0, bh, c, 0, kBloque, 0.8f); // fader del hi-hat
                bm.addFrom (c, 0, bp, c, 0, kBloque);
                bm.addFrom (c, 0, bb, c, 0, kBloque);
                bm.addFrom (c, 0, ba, c, 0, kBloque, c == 0 ? 0.9f : 0.6f); // fader y paneo a la izquierda
            }
            for (int i = 0; i < kBloque; ++i)
                picoMaster.push_back (std::max (std::abs (bm.getSample (0, i)), std::abs (bm.getSample (1, i))));
            detective.processBlock (bm, midi);

            if (marcarEn > 0 && (double) p / kSr >= marcarEn)
            {
                detective.marcar();
                marcarEn = -1;
            }
            if ((p / kBloque) % 64 == 0)
                bombear (5);
        }
        cabezal.sonando = false;
    }

    void parar (int ms)
    {
        cabezal.sonando = false;
        for (int k = 0; k < ms / 10; ++k)
        {
            for (juce::AudioProcessor* p : std::initializer_list<juce::AudioProcessor*> { &entradaVoz, &victima, &hats, &pad, &bombo, &ancho, &detective })
            {
                juce::AudioBuffer<float> b (2, kBloque);
                b.clear();
                p->processBlock (b, midi);
            }
            bombear (10);
        }
    }

    static void bombear (int ms)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (ms);
    }
};

static double energiaEn (const std::vector<float>& x, int64_t desde, const std::vector<std::pair<int64_t, int64_t>>& tramos, double hasta)
{
    double e = 0;
    for (auto [a, b] : tramos)
        for (auto p = a; p < b; ++p)
            if (p >= desde && (double) p / kSr < hasta && p - desde < (int64_t) x.size())
                e += (double) x[(size_t) (p - desde)] * x[(size_t) (p - desde)];
    return e;
}

static void capturar (juce::Component& c, const juce::File& destino)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    juce::PNGImageFormat png;
    destino.deleteFile();
    juce::FileOutputStream out (destino);
    png.writeImageToStream (img, out);
    std::cout << "  captura: " << destino.getFullPathName() << "\n";
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto carpeta = juce::File (argc > 1 ? juce::String (argv[1]) : juce::String ("/tmp/culpable-capturas"));
    carpeta.createDirectory();

    const auto s = generar (9.0);
    auto sesion = std::make_unique<Sesion>();
    auto& se = *sesion;
    Sesion::bombear (100);

    std::cout << "Modo investigacion\n";
    se.victima.letra = T ("si se sabe sos ese sur sal sed son sin");
    se.victima.artista = "Banco";
    se.victima.abrirCaso();
    se.tocar (s, 0.0, 8.5);
    se.parar (1500);
    for (int k = 0; k < 200 && se.victima.estado() != VictimaProcessor::Estado::casoAbierto; ++k)
        Sesion::bombear (20);
    CHEQUEAR (se.victima.estado() == VictimaProcessor::Estado::casoAbierto, "la investigación se cierra sola al parar");
    int eses = 0;
    for (auto& e : se.victima.evidencias())
        if (e.tipo != TipoEvidencia::aspereza) ++eses;
    CHEQUEAR (eses == (int) s.eses.size(), "encuentra " + juce::String (eses) + " de " + juce::String ((int) s.eses.size()) + " eses");
    std::cout << se.victima.informe() << "\n" << se.victima.informeCadena() << "\n";
    CHEQUEAR (se.victima.informeCadena().contains ("suben"), "cadena de custodia: detecta que el EQ sube las eses");

    std::cout << "Sentencia en la Victima\n";
    se.victima.sentenciaSugerida();
    se.victima.ejecutarSentencia();
    Sesion::bombear (50);
    std::vector<float> antes, despues;
    // "antes": la entrada de la víctima tal cual (sin sentencia) se mide con Apelar
    se.victima.apelar (true);
    se.tocar (s, 1.0, 8.0, &antes);
    se.victima.apelar (false);
    se.tocar (s, 1.0, 8.0, &despues);
    const double eA = energiaEn (antes, (int64_t) kSr, s.eses, 8.0) / std::pow (10.0, se.victima.compensacionAntesDb() / 10.0);
    const double eD = energiaEn (despues, (int64_t) kSr, s.eses, 8.0);
    const float bajaDb = aDb (eD) - aDb (eA);
    CHEQUEAR (bajaDb < -2.0f, "las eses bajan " + textoDb (bajaDb) + " con la sentencia");
    double fueraA = 0, fueraD = 0;
    for (size_t k = 0; k < antes.size(); ++k)
    {
        const int64_t p = (int64_t) kSr + (int64_t) k;
        bool enEse = false;
        for (auto [a, b] : s.eses) enEse = enEse || (p >= a - 400 && p < b + 400);
        if (! enEse) { fueraA += (double) antes[k] * antes[k]; fueraD += (double) despues[k] * despues[k]; }
    }
    CHEQUEAR (std::abs (aDb (fueraD) - aDb (fueraA) + se.victima.compensacionAntesDb()) < 0.2f,
              "fuera de las eses el audio queda igual (transparente)");

    std::cout << "Detective: sibilancia con complices\n";
    se.detective.sintoma = (int) Sintoma::sibilancia;
    se.tocar (s, 1.0, 5.0, nullptr, nullptr, 4.5);
    Sesion::bombear (50);
    const auto& v = se.detective.veredicto();
    CHEQUEAR (v.ok, "veredicto " + v.error);
    float suma = 0;
    bool hatsAcusado = false, vozAcusada = false;
    for (auto& x : v.sospechosos)
    {
        suma += x.porcentaje;
        std::cout << "  " << x.meta.nombre << ": " << x.porcentaje << "% fader=" << x.ganancia << " " << nombrePapel (x.papel) << " | " << x.sentencia << "\n";
        if (x.meta.nombre == "Hi-hat" && x.porcentaje > 10) hatsAcusado = true;
        if (x.meta.rol == bus::rolVictima && x.porcentaje > 10) vozAcusada = true;
    }
    CHEQUEAR (std::abs (suma + v.sinTestigo - 100.0f) < 0.5f && std::abs (v.sinTestigo) < 5.0f, "los porcentajes suman 100");
    CHEQUEAR (hatsAcusado && vozAcusada, "acusa a la voz y al hi-hat como cómplice");
    bool entradaNoCuenta = true;
    for (auto& x : v.sospechosos)
        if (x.meta.nombre == "Voz (entrada)") entradaNoCuenta = false;
    CHEQUEAR (entradaNoCuenta, "el testigo de la cadena de la voz no se cuenta dos veces");

    std::cout << "Ejecutar sentencia del Detective en el Testigo del hi-hat\n";
    se.detective.ejecutarSentencia();
    for (int k = 0; k < 20; ++k) Sesion::bombear (20);
    CHEQUEAR (se.hats.haySentencia(), "el Testigo recibe la sentencia: " + se.hats.textoSentencia());
    std::vector<float> hatsAntes, hatsDespues;
    se.detective.apelar (true);
    se.tocar (s, 1.0, 8.0, nullptr, &hatsAntes);
    se.detective.apelar (false);
    se.tocar (s, 1.0, 8.0, nullptr, &hatsDespues);
    const float bajaHats = aDb (energiaEn (hatsDespues, (int64_t) kSr, s.eses, 8.0)) - aDb (energiaEn (hatsAntes, (int64_t) kSr, s.eses, 8.0));
    std::vector<std::pair<int64_t, int64_t>> fuera;
    for (size_t k = 0; k + 1 < s.eses.size(); ++k)
        fuera.emplace_back (s.eses[k].second + 2400, s.eses[k + 1].first - 2400);
    const float cambioFuera = aDb (energiaEn (hatsDespues, (int64_t) kSr, fuera, 8.0)) - aDb (energiaEn (hatsAntes, (int64_t) kSr, fuera, 8.0));
    CHEQUEAR (bajaHats < -1.0f, "el hi-hat baja " + textoDb (bajaHats) + " sólo cuando cae sobre una ese");
    CHEQUEAR (std::abs (cambioFuera) < 0.5f, "fuera de las eses el hi-hat no cambia (" + textoDb (cambioFuera) + ")");

    std::cout << "Detective: se cae en mono\n";
    {
        // Sin nada en contrafase, la mezcla aguanta.
        se.detective.sintoma = (int) Sintoma::caeEnMono;
        se.tocar (s, 1.0, 5.0, nullptr, nullptr, 4.5);
        Sesion::bombear (50);
        const auto& sano = se.detective.veredicto();
        bool algunaSentencia = false;
        for (auto& x : sano.sospechosos)
            algunaSentencia = algunaSentencia || x.datos.activa;
        CHEQUEAR (sano.ok && sano.perdidaMonoDb < 2.0f && ! algunaSentencia,
                  "con todo al centro la mezcla aguanta en mono (pierde " + textoDb (sano.perdidaMonoDb) + ")");

        const auto s2 = generar (9.0, false, true);
        se.tocar (s2, 1.0, 5.0, nullptr, nullptr, 4.5);
        Sesion::bombear (50);
        const auto& v2 = se.detective.veredicto();
        std::cout << v2.informe << "\n";
        const Sospechoso* primero = v2.sospechosos.empty() ? nullptr : &v2.sospechosos.front();
        CHEQUEAR (v2.ok && v2.perdidaMonoDb > 6.0f, "detecta la cancelación en mono (" + textoDb (v2.perdidaMonoDb) + ", "
                  + textoHz (v2.info.loHz) + "–" + textoHz (v2.info.hiHz) + ")");
        CHEQUEAR (primero != nullptr && primero->meta.nombre == "Sinte ancho" && primero->papel == Papel::culpable
                  && primero->porcentaje > 70.0f, "acusa al sinte con la polaridad dada vuelta ("
                  + (primero != nullptr ? juce::String (juce::roundToInt (primero->porcentaje)) : juce::String()) + "%)");
        CHEQUEAR (primero != nullptr && primero->datos.activa && primero->datos.tipo == bus::tipoPolaridad,
                  "la sentencia es dar vuelta la polaridad");

        se.detective.ejecutarSentencia();
        for (int k = 0; k < 20; ++k) Sesion::bombear (20);
        CHEQUEAR (se.ancho.haySentencia(), "el Testigo del sinte recibe la sentencia: " + se.ancho.textoSentencia());
        se.tocar (s2, 1.0, 5.0, nullptr, nullptr, 4.5);
        Sesion::bombear (50);
        CHEQUEAR (se.detective.veredicto().perdidaMonoDb < 2.0f,
                  "después de la sentencia aguanta en mono (pierde " + textoDb (se.detective.veredicto().perdidaMonoDb) + ")");
        se.detective.deshacer();
        for (int k = 0; k < 10; ++k) Sesion::bombear (20);
    }

    std::cout << "Detective: pega en el limitador\n";
    {
        const auto s3 = generar (9.0, true, false);
        se.detective.sintoma = (int) Sintoma::limitador;
        se.tocar (s3, 1.0, 5.0, nullptr, nullptr, 4.5);
        Sesion::bombear (50);
        const auto& v3 = se.detective.veredicto();
        std::cout << v3.informe << "\n";
        const auto posFin = v3.posFin;
        auto picoReal = [&] (const std::vector<float>& picos, int64_t inicio)
        {
            float m = 0;
            for (int64_t p = posFin - (int64_t) (2.0 * kSr); p < posFin; ++p)
                if (p - inicio >= 0 && p - inicio < (int64_t) picos.size())
                    m = std::max (m, picos[(size_t) (p - inicio)]);
            return juce::Decibels::gainToDecibels (m, -100.0f);
        };
        const float real = picoReal (se.picoMaster, se.inicioPicos);
        CHEQUEAR (v3.ok && std::abs (v3.picoDb - real) < 1.0f, "mide el pico del master (" + juce::String (v3.picoDb, 1)
                  + " dBFS; real " + juce::String (real, 1) + ")");
        const Sospechoso* primero = v3.sospechosos.empty() ? nullptr : &v3.sospechosos.front();
        float suma3 = 0;
        for (auto& x : v3.sospechosos)
            suma3 += x.porcentaje;
        CHEQUEAR (primero != nullptr && primero->meta.nombre == "Bombo" && primero->papel == Papel::culpable,
                  "acusa al bombo (" + (primero != nullptr ? juce::String (juce::roundToInt (primero->porcentaje)) : juce::String()) + "% de los picos)");
        CHEQUEAR (std::abs (suma3 + v3.sinTestigo - 100.0f) < 0.5f && std::abs (v3.sinTestigo) < 5.0f, "los porcentajes de los picos suman 100");
        CHEQUEAR (primero != nullptr && primero->datos.activa && primero->datos.tipo == bus::tipoTransitorios,
                  "la sentencia es bajarle el ataque");

        se.detective.ejecutarSentencia();
        for (int k = 0; k < 20; ++k) Sesion::bombear (20);
        se.detective.sintoma = (int) Sintoma::limitador;
        se.tocar (s3, 1.0, 5.0, nullptr, nullptr, 4.5);
        Sesion::bombear (50);
        const float despues = picoReal (se.picoMaster, se.inicioPicos);
        CHEQUEAR (despues < real - 1.0f, "con la sentencia el pico del master baja " + textoDb (despues - real));
        se.detective.deshacer();
        for (int k = 0; k < 10; ++k) Sesion::bombear (20);
        se.detective.sintoma = (int) Sintoma::sibilancia;
    }

    std::cout << "Detective: síntoma automático\n";
    {
        se.detective.sintoma = (int) Sintoma::automatico;
        auto mirar = [&] (const Senales& mezcla, Sintoma esperado, bool soloEspectral, const char* que)
        {
            se.tocar (mezcla, 1.0, 5.0, nullptr, nullptr, 4.5);
            Sesion::bombear (50);
            const auto& va = se.detective.veredicto();
            std::cout << "  " << va.informe.upToFirstOccurrenceOf ("\n", false, false) << " (mono " << textoDb (va.perdidaMonoDb)
                      << ", pico " << juce::String (va.picoDb, 1) << " dBFS, cresta " << textoDb (va.crestaDb)
                      << ", voz " << juce::roundToInt (va.vozEnSuBanda) << "% de 1 a 4 kHz)\n";
            const bool bien = soloEspectral ? va.sintoma != Sintoma::caeEnMono && va.sintoma != Sintoma::limitador
                                            : va.sintoma == esperado;
            CHEQUEAR (va.ok && va.sintomaAutomatico && bien, juce::String (que) + ": " + va.info.nombre);
        };
        mirar (s, Sintoma::barro, true, "mezcla sana, elige una banda del espectro");
        mirar (generar (9.0, false, true), Sintoma::caeEnMono, false, "sinte en contrafase");
        mirar (generar (9.0, true, false), Sintoma::limitador, false, "bombo que pasa 0 dBFS");
        mirar (generar (9.0, false, false, true), Sintoma::tapaLaVoz, false, "pad fuerte en 1 a 4 kHz");
        const auto& vt = se.detective.veredicto();
        const Sospechoso* primero = vt.sospechosos.empty() ? nullptr : &vt.sospechosos.front();
        for (auto& x : vt.sospechosos)
            if (x.meta.rol != bus::rolVictima && primero != nullptr && primero->meta.rol == bus::rolVictima)
                primero = &x; // la voz es la víctima, no la culpable
        CHEQUEAR (primero != nullptr && primero->meta.nombre == "Pad" && primero->papel == Papel::culpable && primero->datos.activa,
                  "acusa al pad: " + (primero != nullptr ? primero->sentencia : juce::String()));
        se.detective.sintoma = (int) Sintoma::sibilancia;
    }

    std::cout << "Evidencia alterada\n";
    {
        Senales otra = s;
        for (size_t k = (size_t) (2.0 * kSr); k < (size_t) (5.0 * kSr); ++k)
            otra.voz[k] *= 0.1f; // otra toma, mucho más baja
        se.tocar (otra, 1.0, 5.5);
        for (int k = 0; k < 10; ++k) Sesion::bombear (20);
        CHEQUEAR (se.victima.evidenciaAlterada(), "detecta que la voz cambió");
    }

    std::cout << "Estado guardado\n";
    {
        juce::MemoryBlock estado;
        se.victima.getStateInformation (estado);
        VictimaProcessor copia;
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        CHEQUEAR (copia.evidencias().size() == se.victima.evidencias().size() && ! copia.evidencias().front().clip.empty(),
                  "la Sala de evidencias vuelve con el proyecto (" + juce::String ((int) estado.getSize() / 1024) + " KB)");
    }

    std::cout << "Capturas\n";
    {
        se.victima.sobrio = true;
        se.detective.sobrio = true;
        se.tocar (s, 1.0, 5.0, nullptr, nullptr, 4.5);
        std::unique_ptr<juce::AudioProcessorEditor> ev (se.victima.createEditor());
        std::unique_ptr<juce::AudioProcessorEditor> et (se.hats.createEditor());
        std::unique_ptr<juce::AudioProcessorEditor> ed (se.detective.createEditor());
        for (int k = 0; k < 40; ++k) Sesion::bombear (25);
        capturar (*ev, carpeta.getChildFile ("victima.png"));
        capturar (*et, carpeta.getChildFile ("testigo.png"));
        capturar (*ed, carpeta.getChildFile ("detective.png"));
        ed.reset();

        se.detective.sintoma = (int) Sintoma::caeEnMono;
        se.tocar (generar (9.0, false, true), 1.0, 5.0, nullptr, nullptr, 4.5);
        std::unique_ptr<juce::AudioProcessorEditor> edMono (se.detective.createEditor());
        for (int k = 0; k < 40; ++k) Sesion::bombear (25);
        capturar (*edMono, carpeta.getChildFile ("detective-mono.png"));
        edMono.reset();

        se.detective.sintoma = (int) Sintoma::limitador;
        se.tocar (generar (9.0, true, false), 1.0, 5.0, nullptr, nullptr, 4.5);
        std::unique_ptr<juce::AudioProcessorEditor> edPicos (se.detective.createEditor());
        for (int k = 0; k < 40; ++k) Sesion::bombear (25);
        capturar (*edPicos, carpeta.getChildFile ("detective-limitador.png"));
    }

    sesion.reset();
    std::cout << (fallas == 0 ? "\nTODO OK\n" : "\nHAY FALLAS: " + std::to_string (fallas) + "\n");
    return fallas == 0 ? 0 : 1;
}
