#pragma once

#include "Comun.h"

/*  La Comisaría: memoria compartida entre todas las instancias de Culpable de la
    máquina (Víctima, Testigos y Detective), aunque el DAW las cargue en procesos
    distintos. Es un archivo mapeado en memoria con un lugar por instancia.

    Sincronización: cada instancia corta su audio en cuadros alineados a la línea
    de tiempo del DAW (un cuadro termina en cada múltiplo de kSalto muestras). Como
    todas ven la misma posición de línea de tiempo (con la compensación de latencia
    del DAW), el cuadro N de un Testigo y el cuadro N del Detective corresponden al
    mismo audio y se pueden comparar bin por bin.
*/

namespace culpable::bus
{

constexpr int kOrdenFft = 11;
constexpr int kTamFft = 1 << kOrdenFft; // 2048
constexpr int kSalto = kTamFft / 2;     // 1024
constexpr int kBins = kTamFft / 2 + 1;  // 1025
constexpr int kFrames = 192;            // ~4 s a 48 kHz
constexpr int kSlots = 32;
constexpr int kMaxIntervalos = 4096;
constexpr int64_t kVidaMs = 3000;       // sin latido por más de esto = instancia muerta

enum Rol : int32_t
{
    rolLibre = 0,
    rolTestigo = 1,
    rolVictima = 2,
    rolDetective = 3
};

enum Posicion : int32_t
{
    posPista = 0,     // último en la cadena de una pista
    posCadenaVoz = 1, // dentro de la cadena de la voz principal (paso 1, 2, ...)
    posRetorno = 2    // en un retorno de reverb o delay
};

enum Condicion : int32_t
{
    condSiempre = 0,
    condMientrasCanta = 1,
    condEnEses = 2
};

/** Qué hace una sentencia en el Testigo. */
enum TipoSentencia : int32_t
{
    tipoEq = 0,          // EQ en una banda (con su condición)
    tipoLados = 1,       // achica el estéreo en una banda (EQ sólo del lateral, L−R)
    tipoPolaridad = 2,   // da vuelta la polaridad del canal derecho
    tipoTransitorios = 3 // le baja el ataque a los golpes
};

struct Cuadro
{
    std::atomic<uint32_t> seq;
    uint32_t reservado;
    int64_t pos; // posición de línea de tiempo donde termina el cuadro
    float re[kBins]; // medio: (L+R)/2 (o el promedio de todos los canales)
    float im[kBins];
    // Lateral (L−R)/2, en 16 bits con una escala por cuadro: alcanza para saber
    // qué se cancela en mono sin duplicar el tamaño de la comisaría.
    float escalaLado;
    int32_t reservadoLado;
    int16_t lado[2 * kBins];
};

struct Intervalo
{
    int64_t inicio, fin;
};

struct Tabla
{
    std::atomic<uint32_t> seq;
    int32_t cantidad;
    Intervalo iv[kMaxIntervalos];
};

struct Lugar
{
    std::atomic<uint32_t> ficha; // 0 = libre
    uint32_t reservado0;
    std::atomic<int64_t> latidoMs;

    std::atomic<uint32_t> metaSeq;
    int32_t rol, posicion, paso, reservado1;
    char nombre[64];
    double sampleRate;

    std::atomic<int64_t> ultimoCuadro; // índice (pos / kSalto) del último cuadro escrito

    // Sentencia que dicta el Detective y ejecuta el Testigo.
    std::atomic<uint32_t> sentSeq;
    int32_t sentActiva, sentCondicion;
    float sentLoHz, sentHiHz, sentDb;
    int32_t sentTipo;
    std::atomic<int32_t> sentSuspendida; // Apelar: escuchar "antes"

    Cuadro cuadros[kFrames];
};

struct Memoria
{
    uint32_t magia, version;
    std::atomic<uint32_t> inicializada;
    uint32_t reservado;
    std::atomic<int64_t> victimaLatidoMs;
    Tabla eses;   // dónde están las eses de la voz (las publica la Víctima)
    Tabla frases; // dónde canta la voz
    Lugar lugares[kSlots];
};

struct Meta
{
    bool vivo = false;
    int rol = rolLibre, posicion = posPista, paso = 0;
    juce::String nombre;
    double sampleRate = 0;
};

struct DatosSentencia
{
    bool activa = false;
    int tipo = tipoEq;
    int condicion = condSiempre;
    float loHz = 0, hiHz = 0, db = 0;
};

class Comisaria
{
public:
    /** Una sola por proceso; se comparte entre las instancias del mismo binario. */
    static std::shared_ptr<Comisaria> obtener();

    Comisaria();
    ~Comisaria();

    bool ok() const noexcept { return mem != nullptr; }
    Memoria* memoria() noexcept { return mem; }

    /** Reclama un lugar; intenta primero el preferido (para conservar el número de testigo). */
    int reclamar (int preferido);
    void liberar (int lugar);
    void latido (int lugar);

    void escribirMeta (int lugar, int rol, int posicion, int paso, const juce::String& nombre, double sr);
    Meta leerMeta (int lugar) const;

    /** reim: salida intercalada de juce::dsp::FFT::performRealOnlyForwardTransform (el medio).
        reimLado: lo mismo para el lateral; nullptr si la pista es mono. */
    void escribirCuadro (int lugar, int64_t pos, const float* reim, const float* reimLado = nullptr) noexcept;
    bool leerCuadro (int lugar, int64_t indice, float* re, float* im,
                     float* ladoRe = nullptr, float* ladoIm = nullptr) const noexcept;
    int64_t ultimoCuadro (int lugar) const noexcept;

    void publicarTabla (Tabla& t, const std::vector<Intervalo>& v);
    /** Devuelve true si la tabla cambió desde seqVista (y la copia). */
    bool leerTabla (const Tabla& t, std::vector<Intervalo>& destino, uint32_t& seqVista) const;

    void escribirSentencia (int lugar, const DatosSentencia& s);
    DatosSentencia leerSentencia (int lugar, uint32_t& seqVista, bool& cambio) const;
    void suspenderSentencia (int lugar, bool suspendida);
    bool sentenciaSuspendida (int lugar) const;

    void latidoVictima();
    bool victimaViva() const;

    static int64_t ahoraMs();
    static int indiceAnillo (int64_t indice) noexcept
    {
        return (int) (((indice % kFrames) + kFrames) % kFrames);
    }

private:
    std::unique_ptr<juce::MemoryMappedFile> archivo;
    Memoria* mem = nullptr;
    uint32_t miFicha[kSlots] {};

    JUCE_DECLARE_NON_COPYABLE (Comisaria)
};

} // namespace culpable::bus
