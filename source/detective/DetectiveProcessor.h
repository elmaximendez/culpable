#pragma once

#include "../core/Comisaria.h"
#include "../core/Cuadrador.h"
#include "Investigacion.h"

namespace culpable
{

/*  DETECTIVE: va en el master (primero en la cadena del master, para que lo que
    escucha sea la suma de las pistas). Recibe a todos los Testigos y, cuando se
    marca un momento, analiza los últimos 2 segundos y arma el ranking de culpables. */
class DetectiveProcessor : public juce::AudioProcessor,
                           public juce::ChangeBroadcaster,
                           private juce::Timer
{
public:
    DetectiveProcessor();
    ~DetectiveProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Culpable Detective"; }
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

    // Hilo de mensajes
    void empezarAnalisis();
    void terminarAnalisis();
    void alternarAnalisis() { analizando() ? terminarAnalisis() : empezarAnalisis(); }
    bool analizando() const { return escuchando; }
    double segundosAnalizados() const { return inter.expediente().segundos(); }
    /** Lee los cuadros nuevos de la Comisaría (lo llama el timer; público para el banco de pruebas). */
    void recogerCuadros();
    void marcar();                 // análisis rápido de los últimos 2 s (banco de pruebas)
    const Veredicto& veredicto() const { return ultimo; }
    int numeroEvidencia() const { return evidencia; }
    std::vector<float> escena() const; // forma de onda congelada (picos)
    int testigosConectados() const;

    void ejecutarSentencia();
    bool sentenciaEjecutada() const { return ! ejecutadas.empty() || eqEjecutado; }
    void apelar (bool escucharAntes);
    bool escuchandoAntes() const { return antes.load(); }
    float compensacionAntesDb() const { return compensacionDb; }
    void deshacer();

    int sintoma = -1; // Sintoma::automatico
    int genero = 0; // código penal: se dicta a todas las Víctimas de la sesión
    bool sobrio = false;

    static constexpr int kCubeta = 256;
    static constexpr int kCubetas = 512;

private:
    void timerCallback() override;
    void juzgarAhora();

    std::shared_ptr<bus::Comisaria> comisaria;
    int lugar = -1;
    int generoDictado = -1;
    Cuadrador cuadrador;
    std::vector<float> mono;
    double sr = 48000.0;

    juce::AudioParameterBool* parametroMarcar = nullptr;
    bool marcaAnterior = false;
    std::atomic<bool> pedidoMarca { false };

    // Forma de onda del master, por cubetas de 256 muestras alineadas al tiempo.
    std::array<std::atomic<float>, kCubetas> picos {};
    std::array<std::atomic<int64_t>, kCubetas> indices {};
    int64_t cubetaActual = std::numeric_limits<int64_t>::min();
    float picoActual = 0.0f;
    std::vector<float> escenaCongelada;

    Interrogatorio inter;
    std::atomic<int64_t> inicioTramo { std::numeric_limits<int64_t>::min() };
    int64_t muestraEsperada = std::numeric_limits<int64_t>::min();
    bool escuchando = false;
    int ticksSinJuzgar = 0;
    int cuadrosNuevos = 0;

    Veredicto ultimo;
    int evidencia = 0;
    std::vector<std::pair<int, bus::DatosSentencia>> ejecutadas;
    bool eqEjecutado = false; // le dictó un EQ a la Víctima
    std::atomic<bool> antes { false };
    std::atomic<float> gananciaAntes { 1.0f };
    float compensacionDb = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DetectiveProcessor)
};

} // namespace culpable
