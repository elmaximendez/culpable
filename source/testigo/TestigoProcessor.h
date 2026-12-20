#pragma once

#include "../core/Comisaria.h"
#include "../core/Cuadrador.h"

namespace culpable
{

/*  TESTIGO: último en cada pista, en los retornos de reverb y delay y, si se quiere,
    entre plugin y plugin de la cadena de la voz. No procesa nada por defecto: reporta
    lo que pasa en su pista a la Comisaría. Sólo cuando el Detective ejecuta una
    sentencia la aplica: un recorte de EQ (siempre, mientras la voz canta, o sólo en
    las eses), achicar el estéreo en una banda, dar vuelta la polaridad de un canal o
    bajarle el ataque a los golpes. */
class TestigoProcessor : public juce::AudioProcessor,
                         public juce::ChangeBroadcaster,
                         private juce::Timer
{
public:
    TestigoProcessor();
    ~TestigoProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Culpable Testigo"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    void updateTrackProperties (const TrackProperties&) override;

    // Hilo de mensajes
    int numero() const { return lugar + 1; }
    juce::String nombre() const;
    void setNombreManual (const juce::String& n);
    int posicion = bus::posPista;
    int paso = 1;
    void setPosicion (int pos, int pasoCadena);

    bool haySentencia() const { return sentencia.activa; }
    juce::String textoSentencia() const;
    bool sentenciaSuspendida() const;
    void apelar (bool escucharAntes);
    void anularSentencia();
    bool victimaConectada() const { return comisaria->victimaViva(); }
    float nivelDb() const { return nivel.load(); }

private:
    void timerCallback() override;
    void publicarMeta();

    struct Plan
    {
        bus::DatosSentencia s;
        std::vector<bus::Intervalo> intervalos; // eses o frases, según la condición
    };
    Buzon<Plan> buzon;
    void armarPlan();

    std::shared_ptr<bus::Comisaria> comisaria;
    int lugar = -1;
    juce::String nombreHost, nombreManual;
    Cuadrador cuadrador;
    std::vector<float> mono, lado;
    double sr = 48000.0;

    bus::DatosSentencia sentencia;
    uint32_t seqSentencia = 0, seqEses = 0, seqFrases = 0;
    std::vector<bus::Intervalo> eses, frases;

    std::array<EstadoBiquad, 8> estado {};
    Biquad filtro;
    float dbActual = 0.0f;
    float polaridad = 1.0f;
    float envRapida = 0.0f, envLenta = 0.0f, gananciaGolpe = 1.0f;
    float atRapida = 0.0f, relRapida = 0.0f, atLenta = 0.0f, relLenta = 0.0f, suavizadoGolpe = 0.0f;
    std::atomic<float> nivel { -100.0f };
    int contador = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TestigoProcessor)
};

} // namespace culpable
