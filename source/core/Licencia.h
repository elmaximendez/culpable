#pragma once

#include <juce_core/juce_core.h>

#include <atomic>
#include <functional>
#include <memory>

namespace culpable
{

/*  LICENCIA: la clave que Gumroad le manda a quien compra Culpable.

    Se activa una vez, desde cualquiera de los tres plugins, y vale para los tres en ese
    equipo. Se conecta a Gumroad sólo al activar; después lee un archivo local atado al
    equipo y funciona sin internet. Cada clave sirve para kEquipos equipos.

    Sin activar, los plugins dejan pasar el audio intacto pero no procesan ni analizan:
    un proyecto abierto en un equipo sin licencia nunca queda mudo.

    Se usa con juce::SharedResourcePointer<Licencia>. */
class Licencia : private juce::Thread
{
public:
    static constexpr int kEquipos = 3;
    static constexpr const char* kProducto = "fr24l7y3TnQRA7WCHVyTtA==";
    static constexpr const char* kDondeComprar = "https://melodist4284.gumroad.com/l/culpable";

    enum class Resultado
    {
        ninguno,
        activada,
        claveVacia,
        claveInvalida,
        reembolsada,
        sinLugar,     // ya se usó en kEquipos equipos
        sinConexion,
        errorServidor,
        noSeGuardo
    };

    /** Lo que contesta el servidor. codigo 0: no hubo conexión. */
    struct Respuesta { int codigo = 0; juce::String cuerpo; };
    /** Consulta una clave; si "contar" es true, Gumroad suma un uso. */
    using Consulta = std::function<Respuesta (const juce::String& clave, bool contar)>;

    Licencia();
    ~Licencia() override;

    /** Se puede leer desde el hilo de audio. */
    bool activa() const noexcept { return estaActiva.load (std::memory_order_relaxed); }

    /** Vuelve a leer el archivo si cambió (otro plugin u otro proceso activó).
        Se llama desde los timers; como mucho mira el disco una vez por segundo. */
    void revisar();

    /** Activa en segundo plano. El resultado queda en resultado() cuando trabajando() es false. */
    void pedirActivacion (const juce::String& clave);
    bool trabajando() const noexcept { return ocupada.load(); }
    Resultado resultado() const noexcept { return ultimo.load(); }
    static juce::String mensaje (Resultado r);

    /** La activación en sí (bloquea mientras espera al servidor). */
    Resultado activar (const juce::String& clave, const Consulta& consulta);

    /** Consulta real por HTTP. */
    Respuesta consultar (const juce::String& direccion, const juce::String& clave, bool contar);

    /** Sólo para las pruebas: otra carpeta, para no tocar la licencia del equipo. */
    static void usarCarpeta (const juce::File& f);
    static juce::File archivo();
    void leerAhora();

private:
    void run() override;
    static juce::String firma (const juce::String& clave);

    std::atomic<bool> estaActiva { false }, ocupada { false };
    std::atomic<Resultado> ultimo { Resultado::ninguno };
    juce::String clavePedida;

    juce::CriticalSection candadoArchivo;
    juce::int64 fechaVista = -1;
    juce::uint32 ultimaRevision = 0;

    juce::CriticalSection candadoConexion;
    juce::WebInputStream* conexion = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Licencia)
};

} // namespace culpable
