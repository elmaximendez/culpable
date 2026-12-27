#pragma once

#include "../core/Comisaria.h"
#include "../core/Cuadrador.h"
#include "../core/Licencia.h"
#include "../core/Perfiles.h"
#include "../core/Ecualizador.h"
#include "Dinamica.h"
#include "Forense.h"

#include <mutex>

namespace culpable
{

/*  VÍCTIMA: va al final de la cadena de la voz principal.

    Modo investigación (v1, sin ARA): el usuario aprieta "Abrir el caso" y reproduce
    la toma entera. Culpable la escucha, aprende el perfil de la voz, encuentra cada
    ese y cada vocal que raspa, la alinea con la letra pegada y arma la Sala de
    evidencias. Las sentencias (bajar cada ese con ganancia de banda completa, sin
    crossover, y EQ dinámico en las asperezas) sólo se aplican después de apretar
    "Ejecutar sentencia". */

class VictimaProcessor : public juce::AudioProcessor,
                         public juce::ChangeBroadcaster,
                         private juce::Timer
{
public:
    enum class Estado
    {
        sinCaso,
        investigando,
        analizando,
        casoAbierto
    };

    VictimaProcessor();
    ~VictimaProcessor() override;

    // --- AudioProcessor -----------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Culpable Victima"; }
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

    // --- Caso (hilo de mensajes) --------------------------------------------
    Estado estado() const { return estadoActual; }
    void abrirCaso();
    void cerrarInvestigacion();
    void cancelarInvestigacion();
    double segundosEscuchados() const { return segundosGrabados.load(); }
    bool estaSonando() const { return reproduciendoAhora.load(); }
    /** Dónde está el cabezal del DAW (muestras de línea de tiempo), sonando o parado. */
    int64_t cabezal() const { return posicionCabezal.load (std::memory_order_relaxed); }
    bool hayCabezal() const { return cabezalValido.load (std::memory_order_relaxed); }
    /** Nivel de la toma entera, para dibujar la línea de tiempo. */
    const std::vector<TramoHuella>& huellaToma() const { return huella; }

    std::vector<Evidencia>& evidencias() { return caso; }
    const PerfilVoz& perfil() const { return perfilVoz; }
    const juce::String& informe() const { return textoInforme; }
    const juce::String& informeCadena() const { return textoCadena; }

    void setGanancia (int indice, float db);
    void moverGanancias (const std::vector<int>& indices, float deltaDb);
    void sentenciaSugerida();
    void ejecutarSentencia();
    bool sentenciaEjecutada() const { return ejecutada; }
    void apelar (bool escucharAntes);
    bool escuchandoAntes() const { return antes.load(); }
    float compensacionAntesDb() const { return compensacionDb; }
    bool puedeDeshacer() const { return ! deshacerGanancias.empty(); }
    void deshacer();

    void escuchar (int indice, bool enContexto);
    void pararEscucha();
    bool escuchando() const { return audicionActiva.load(); }

    bool evidenciaAlterada() const { return alterada.load(); }
    int versionCaso() const { return version; }

    juce::String letra, artista;
    int genero = 0;
    bool sobrio = false;
    juce::String nombrePista;

    const CodigoPenal& codigo() const { return codigosPenales()[(size_t) juce::jlimit (0, 5, genero)]; }
    void cambiarGenero (int g);
    /** true mientras hay un Detective en el master dictando el código penal. */
    bool codigoDelDetective() const { return codigoDictado; }
    juce::String resumen() const;

    // --- Escena del crimen: EQ con personalidades -------------------------------
    juce::AudioProcessorValueTreeState parametros;
    eq::Ajustes ajustesEq() const { return lectorEq.leer(); }
    /** Lo que dictó el Detective y está cargado en el EQ (vacío si no hay). */
    const juce::String& sentenciaEqDetective() const { return textoSentenciaEq; }
    bool eqEnApelacion() const { return comisaria->ok() && hayAntesEq && comisaria->eqSuspendida(); }

    // --- La cadena (solapas) ----------------------------------------------------
    cadena::Ajustes ajustesCadena() const { return lectorCadena.leer(); }
    cadena::Orden orden() const { return cadena::desempacar (ordenEmpacado.load()); }
    void setOrden (const cadena::Orden& o);
    float reduccionCompresorDb() const { return compresor.reduccionDb(); }
    float reduccionLimitadorDb() const { return limitador.reduccionDb(); }
    float gananciaDinamicaEq (int i) const { return motorEq.gananciaDinamica (i); }

    /** Antes y después de toda la cadena, al mismo volumen. */
    void setAntesCadena (bool a) { antesCadena.store (a); sendChangeMessage(); }
    bool antesDeLaCadena() const { return antesCadena.load(); }
    float compensacionCadenaDb() const { return compCadenaDb.load(); }

    /** Propone la cadena entera según cómo se mueve la voz antes de la cadena. */
    void proponerCadena();
    void deshacerPropuesta();
    bool puedeDeshacerPropuesta() const { return hayAntesPropuesta; }
    const juce::String& textoPropuesta() const { return propuestaTexto; }

    // --- Dinámica por banda -----------------------------------------------------
    /** Cómo se mueve lo que sale (después de la cadena). */
    const Dinamica::Informe& dinamica() const { return informeDinamica; }
    /** Cómo llega (antes de la cadena): con esto se propone. */
    const Dinamica::Informe& dinamicaEntrada() const { return informeEntrada; }
    void medirDinamicaDeNuevo();

private:
    void revisarSentenciaEq();
    void timerCallback() override;
    void reconstruirPlan();
    void publicarEnComisaria();
    void recibirResultado (ResultadoForense r);
    void guardarParaDeshacer();

    // Hilo forense: vacía la cola de audio, guarda la toma mientras se investiga,
    // mira la cadena de custodia y vigila si la evidencia cambió.
    class Hilo;
    friend class Hilo;
    std::unique_ptr<Hilo> hilo;

    // Cola audio -> hilo forense
    struct Bloque { int64_t pos; int n; };
    juce::AbstractFifo colaBloques { 4096 }, colaMuestras { 1 << 20 };
    std::vector<Bloque> bloques = std::vector<Bloque> (4096);
    std::vector<float> muestras = std::vector<float> ((size_t) (1 << 20));
    std::atomic<bool> desborde { false };

    // Plan de sentencia para el hilo de audio
    struct Plan
    {
        struct Ev
        {
            int64_t ini, fin;
            float g;        // ganancia lineal (eses)
            float eqDb, hz; // aspereza
            bool aspereza;
        };
        std::vector<Ev> ev;
        bool activo = false;
        float compensacionAntes = 1.0f;
    };
    Buzon<Plan> buzon;

    // Escucha de una evidencia (sólo con el transporte parado)
    juce::SpinLock candadoAudicion;
    std::vector<float> audicion;
    int64_t audicionInicio = 0;
    int audicionLeida = 0;
    std::atomic<bool> audicionActiva { false };
    std::vector<float> audicionGanancia;

    // Estado general
    std::atomic<bool> reproduciendoAhora { false };
    std::atomic<int64_t> posicionCabezal { 0 };
    std::atomic<bool> cabezalValido { false };
    std::atomic<bool> antes { false };
    std::atomic<bool> alterada { false };
    std::atomic<double> segundosGrabados { 0.0 };
    std::atomic<Estado> estadoActual { Estado::sinCaso };
    double sr = 48000.0;
    int64_t ultimoSonando = 0;

    std::vector<Evidencia> caso;
    PerfilVoz perfilVoz;
    std::vector<bus::Intervalo> frases;
    std::vector<TramoHuella> huella;
    juce::String textoInforme, textoCadena;
    bool ejecutada = false;
    float compensacionDb = 0;
    std::vector<float> deshacerGanancias;

    std::mutex resultadoMutex;
    std::unique_ptr<ResultadoForense> resultadoListo;
    juce::String cadenaListo;

    // Comisaría
    std::shared_ptr<bus::Comisaria> comisaria;
    int lugar = -1, lugarPreferido = -1;
    Cuadrador cuadrador;
    std::vector<float> mono;
    std::vector<float> gananciasBloque;
    std::array<EstadoBiquad, 8> eqEstado {};
    Biquad eqFiltro;
    float eqDbActual = 0, eqHzActual = 3000;
    int contadorPublicacion = 0;

    eq::Lector lectorEq;
    eq::Motor motorEq;
    juce::SpinLock candadoAntesEq;
    eq::Ajustes antesEq;          // cómo estaba el EQ antes de la sentencia del Detective
    bool hayAntesEq = false;
    std::atomic<bool> antesEqListo { false };
    uint32_t seqEqVista = 0;
    uint32_t seqCodigoVista = 0;
    bool codigoDictado = false;
    void revisarCodigoPenal();
    juce::String textoSentenciaEq;

    Dinamica medidor, medidorEntrada;
    Dinamica::Informe informeDinamica, informeEntrada;

    cadena::Lector lectorCadena;
    cadena::Compresor compresor;
    cadena::Saturador saturador;
    cadena::Limitador limitador;
    std::atomic<uint32_t> ordenEmpacado { cadena::empacar (cadena::ordenPorDefecto()) };
    juce::AudioBuffer<float> seco;
    std::vector<float> monoSeco;
    std::atomic<bool> antesCadena { false };
    std::atomic<float> compCadenaDb { 0.0f };
    double potSeco = 0, potMojado = 0;

    cadena::Ajustes antesPropuesta;
    cadena::Orden ordenAntesPropuesta = cadena::ordenPorDefecto();
    bool hayAntesPropuesta = false;
    juce::String propuestaTexto;
    int contadorDinamica = 0;
    bool alteradaAvisada = false;
    int version = 0;

    juce::SharedResourcePointer<Licencia> licencia;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VictimaProcessor)
};

} // namespace culpable
