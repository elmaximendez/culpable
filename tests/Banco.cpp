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
    std::vector<std::pair<int64_t, int64_t>> eses;
};

static Senales generar (double segundos)
{
    Senales s;
    const int n = (int) (segundos * kSr);
    s.voz.assign ((size_t) n, 0.0f);
    s.hats.assign ((size_t) n, 0.0f);
    s.pad.assign ((size_t) n, 0.0f);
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
    return s;
}

struct Sesion
{
    Cabezal cabezal;
    TestigoProcessor entradaVoz, hats, pad;
    VictimaProcessor victima;
    DetectiveProcessor detective;
    Biquad brillo;              // un "EQ" en la cadena de la voz que sube las eses
    std::array<EstadoBiquad, 2> estBrillo {};
    juce::AudioBuffer<float> bv { 2, kBloque }, bh { 2, kBloque }, bp { 2, kBloque }, bm { 2, kBloque };
    juce::MidiBuffer midi;

    Sesion()
    {
        for (juce::AudioProcessor* p : std::initializer_list<juce::AudioProcessor*> { &entradaVoz, &hats, &pad, &victima, &detective })
        {
            p->setPlayHead (&cabezal);
            p->setPlayConfigDetails (2, 2, kSr, kBloque);
            p->prepareToPlay (kSr, kBloque);
        }
        entradaVoz.setPosicion (bus::posCadenaVoz, 1);
        entradaVoz.setNombreManual ("Voz (entrada)");
        hats.setNombreManual ("Hi-hat");
        pad.setNombreManual ("Pad");
        victima.nombrePista = "Voz principal";
        brillo.estanteAgudo (kSr, 4500.0, 5.0);
    }

    /** Reproduce [desde, hasta) segundos. Devuelve la salida de la Víctima y la de los hats. */
    void tocar (const Senales& s, double desde, double hasta, std::vector<float>* salidaVoz = nullptr,
                std::vector<float>* salidaHats = nullptr, double marcarEn = -1.0)
    {
        cabezal.sonando = true;
        for (int64_t p = (int64_t) (desde * kSr); p + kBloque <= (int64_t) (hasta * kSr); p += kBloque)
        {
            cabezal.muestra = p;
            for (int c = 0; c < 2; ++c)
            {
                bv.copyFrom (c, 0, s.voz.data() + p, kBloque);
                bh.copyFrom (c, 0, s.hats.data() + p, kBloque);
                bp.copyFrom (c, 0, s.pad.data() + p, kBloque);
            }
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

            if (salidaVoz != nullptr)
                salidaVoz->insert (salidaVoz->end(), bv.getReadPointer (0), bv.getReadPointer (0) + kBloque);
            if (salidaHats != nullptr)
                salidaHats->insert (salidaHats->end(), bh.getReadPointer (0), bh.getReadPointer (0) + kBloque);

            for (int c = 0; c < 2; ++c)
            {
                bm.copyFrom (c, 0, bv, c, 0, kBloque);
                bm.addFrom (c, 0, bh, c, 0, kBloque, 0.8f); // fader del hi-hat
                bm.addFrom (c, 0, bp, c, 0, kBloque);
            }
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
            for (juce::AudioProcessor* p : std::initializer_list<juce::AudioProcessor*> { &entradaVoz, &victima, &hats, &pad, &detective })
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

    std::cout << "Detective: escucha larga (Analizar / Terminar)\n";
    {
        se.detective.empezarAnalisis();
        CHEQUEAR (se.detective.analizando(), "empieza a escuchar");
        for (double t = 0.5; t < 8.4; t += 1.0)
        {
            se.tocar (s, t, std::min (8.5, t + 1.0));
            se.detective.recogerCuadros();
        }
        se.detective.terminarAnalisis();
        const auto& vl = se.detective.veredicto();
        CHEQUEAR (vl.ok && se.detective.segundosAnalizados() > 7.0,
                  "veredicto con " + juce::String (se.detective.segundosAnalizados(), 1) + " s escuchados " + vl.error);
        bool hats = false, voz = false;
        for (auto& x : vl.sospechosos)
        {
            std::cout << "  " << x.meta.nombre << ": " << x.porcentaje << "% " << nombrePapel (x.papel) << "\n";
            hats = hats || (x.meta.nombre == "Hi-hat" && x.porcentaje > 10);
            voz = voz || (x.meta.rol == bus::rolVictima && x.porcentaje > 10);
        }
        CHEQUEAR (hats && voz, "escuchando todo el tema también acusa a la voz y al hi-hat");
        CHEQUEAR (! se.detective.escena().empty(), "la escena muestra todo lo escuchado");
    }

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

    std::cout << "El Detective dicta el EQ de la voz\n";
    {
        se.detective.deshacer();
        se.detective.sintoma = (int) Sintoma::chillido;
        se.tocar (s, 1.0, 5.0, nullptr, nullptr, 4.5);
        Sesion::bombear (50);
        const auto& vc = se.detective.veredicto();
        const Sospechoso* voz = nullptr;
        for (auto& x : vc.sospechosos)
        {
            std::cout << "  " << x.meta.nombre << ": " << x.porcentaje << "% " << nombrePapel (x.papel) << " | " << x.sentencia << "\n";
            if (x.meta.rol == bus::rolVictima)
                voz = &x;
        }
        CHEQUEAR (voz != nullptr && voz->eq.activa && voz->eq.personalidad == eq::consola,
                  "chillido en la voz: la sentencia propone un corte con la Consola");
        se.detective.ejecutarSentencia();
        for (int k = 0; k < 20; ++k) Sesion::bombear (20);
        const auto a = se.victima.ajustesEq();
        CHEQUEAR (a.encendido && a.personalidad == eq::consola && a.con.maDb < -1.0f && a.con.maHz > 2000.0f && a.con.maHz < 5000.0f,
                  "Ejecutar sentencia carga el EQ en la Víctima: " + se.victima.sentenciaEqDetective());
        se.detective.apelar (true);
        CHEQUEAR (se.victima.eqEnApelacion(), "Apelar: la Víctima escucha el EQ como estaba");
        se.detective.apelar (false);
        CHEQUEAR (se.victima.dinamica().segundosVoz > 3.0, "mide la dinámica por banda mientras suena ("
                  + juce::String (se.victima.dinamica().segundosVoz, 1) + " s de voz)");
        std::cout << se.victima.dinamica().texto << "\n";
    }

    std::cout << "La cadena: proponer, antes y después, orden\n";
    {
        se.tocar (s, 0.5, 8.0);
        for (int k = 0; k < 20; ++k) Sesion::bombear (20);
        se.victima.proponerCadena();
        std::cout << "  " << se.victima.textoPropuesta() << "\n";
        const auto c = se.victima.ajustesCadena();
        CHEQUEAR (c.lim.encendido && se.victima.puedeDeshacerPropuesta(), "propone la cadena entera desde la dinámica");
        std::vector<float> conCadena, sinCadena;
        se.tocar (s, 1.0, 8.0, &conCadena);
        se.victima.setAntesCadena (true);
        se.tocar (s, 1.0, 8.0, &sinCadena);
        se.victima.setAntesCadena (false);
        auto energia = [] (const std::vector<float>& x) { double e = 0; for (auto v : x) e += (double) v * v; return aDb (e); };
        const float diferencia = energia (sinCadena) - energia (conCadena);
        CHEQUEAR (std::abs (diferencia) < 1.5f, T ("Antes y Después suenan al mismo volumen (") + textoDb (diferencia, 1, true) + ")");
        auto o = se.victima.orden();
        std::swap (o[1], o[3]);
        se.victima.setOrden (o);
        juce::MemoryBlock estado;
        se.victima.getStateInformation (estado);
        VictimaProcessor copia;
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        CHEQUEAR (copia.orden() == o && copia.ajustesCadena() == se.victima.ajustesCadena(), "el orden y la cadena vuelven con el proyecto");
        std::swap (o[1], o[3]);
        se.victima.setOrden (o);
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
                  "las eses vuelven con el proyecto (" + juce::String ((int) estado.getSize() / 1024) + " KB)");
    }

    std::cout << "Capturas\n";
    {
        se.victima.sobrio = true;
        se.detective.sobrio = true;
        se.tocar (s, 1.0, 5.0);
        std::unique_ptr<juce::AudioProcessorEditor> ev (se.victima.createEditor());
        std::unique_ptr<juce::AudioProcessorEditor> et (se.hats.createEditor());
        std::unique_ptr<juce::AudioProcessorEditor> ed (se.detective.createEditor());
        for (int k = 0; k < 40; ++k) Sesion::bombear (25);
        capturar (*ev, carpeta.getChildFile ("victima.png"));

        // La Lámpara con un ajuste de brillo
        {
            auto a = se.victima.ajustesEq();
            auto otra = a;
            otra.personalidad = eq::lampara;
            otra.lam.gravesPaso = 2;
            otra.lam.realce = 4.0f;
            otra.lam.atenuar = 5.0f;
            otra.lam.mediosPaso = 7;
            otra.lam.mediosDb = 2.0f;
            otra.lam.airePaso = 4;
            otra.lam.aire = 4.0f;
            otra.lam.calor = 3.5f;
            eq::escribirTodo (se.victima.parametros, otra);
            for (int k = 0; k < 10; ++k) Sesion::bombear (25);
            capturar (*ev, carpeta.getChildFile ("victima-lampara.png"));
            otra.personalidad = eq::grafico;
            otra.gra.db = { 0, -2, 0, -3, 0, 1.5f, 3, 2, 0, 2.5f };
            eq::escribirTodo (se.victima.parametros, otra);
            for (int k = 0; k < 10; ++k) Sesion::bombear (25);
            capturar (*ev, carpeta.getChildFile ("victima-grafico.png"));
            otra.personalidad = eq::claseA;
            otra.ca.pasaAltosPaso = 2;
            otra.ca.gravesPaso = 1;
            otra.ca.gravesDb = -3.0f;
            otra.ca.mediosPaso = 3;
            otra.ca.mediosDb = 4.0f;
            otra.ca.agudosDb = 2.0f;
            otra.ca.hierro = 4.0f;
            eq::escribirTodo (se.victima.parametros, otra);
            for (int k = 0; k < 10; ++k) Sesion::bombear (25);
            capturar (*ev, carpeta.getChildFile ("victima-clasea.png"));
            otra.personalidad = eq::aire;
            otra.ai.db = { 0, -1.5f, -2.0f, 0, 1.0f };
            otra.ai.airePaso = 3;
            otra.ai.aireDb = 6.0f;
            eq::escribirTodo (se.victima.parametros, otra);
            for (int k = 0; k < 10; ++k) Sesion::bombear (25);
            capturar (*ev, carpeta.getChildFile ("victima-aire.png"));
            eq::escribirTodo (se.victima.parametros, a);
            for (int k = 0; k < 4; ++k) Sesion::bombear (25);
        }
        // Las otras solapas
        if (auto* ve = dynamic_cast<VictimaEditor*> (ev.get()))
        {
            auto& escena = ve->escenaDelCrimen();
            se.tocar (s, 1.0, 3.0);
            const std::pair<int, const char*> solapas[] = { { cadena::modCompresor, "victima-compresor.png" },
                                                            { cadena::modSaturacion, "victima-saturacion.png" },
                                                            { cadena::modLimitador, "victima-limitador.png" } };
            for (auto [m, archivo] : solapas)
            {
                escena.elegirSolapa (m);
                for (int k = 0; k < 10; ++k) Sesion::bombear (25);
                capturar (*ev, carpeta.getChildFile (archivo));
            }
            // Los modelos nuevos de compresor y saturación
            {
                const auto antes = se.victima.ajustesCadena();
                auto otra = antes;
                otra.comp.encendido = true;
                otra.comp.modelo = cadena::diodo;
                otra.comp.umbralDb = -28;
                otra.comp.ratio = 4;
                otra.sat.encendido = true;
                otra.sat.caracter = cadena::excitador;
                otra.sat.drive = 5;
                cadena::escribirTodo (se.victima.parametros, otra);
                escena.elegirSolapa (cadena::modCompresor);
                for (int k = 0; k < 10; ++k) Sesion::bombear (25);
                capturar (*ev, carpeta.getChildFile ("victima-diodo.png"));
                escena.elegirSolapa (cadena::modSaturacion);
                for (int k = 0; k < 10; ++k) Sesion::bombear (25);
                capturar (*ev, carpeta.getChildFile ("victima-excitador.png"));
                cadena::escribirTodo (se.victima.parametros, antes);
            }
            escena.elegirSolapa (cadena::modEq);
        }
        capturar (*et, carpeta.getChildFile ("testigo.png"));
        capturar (*ed, carpeta.getChildFile ("detective.png"));

        // El Detective mientras escucha (con animaciones)
        se.detective.sobrio = false;
        se.detective.empezarAnalisis();
        for (double t = 1.0; t < 4.0; t += 1.0)
        {
            se.tocar (s, t, t + 1.0);
            se.detective.recogerCuadros();
        }
        for (int k = 0; k < 40; ++k) Sesion::bombear (25);
        capturar (*ed, carpeta.getChildFile ("detective-escuchando.png"));
        se.detective.terminarAnalisis();
    }

    std::cout << "Deshacer la sentencia de EQ\n";
    {
        se.detective.deshacer();
        for (int k = 0; k < 20; ++k) Sesion::bombear (20);
        const auto a = se.victima.ajustesEq();
        CHEQUEAR (a.personalidad == eq::lampara && std::abs (a.con.maDb) < 0.01f && se.victima.sentenciaEqDetective().isEmpty(),
                  "Deshacer vuelve el EQ de la Víctima a como estaba");
    }

    sesion.reset();
    std::cout << (fallas == 0 ? "\nTODO OK\n" : "\nHAY FALLAS: " + std::to_string (fallas) + "\n");
    return fallas == 0 ? 0 : 1;
}
