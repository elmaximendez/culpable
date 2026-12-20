#pragma once

#include "Investigacion.h"

#include <map>
#include <mutex>

namespace culpable
{

/*  PATRULLA: corre mientras suena el tema entero y arma el Expediente.

    Cada ~2 segundos de reproducción lee la Comisaría, mide cada síntoma y, si alguno
    se pasa, interroga a los sospechosos y anota un caso en la línea de tiempo
    ("Caso #12: barro en 01:02. Culpable: Pad"). Si en otra pasada por la misma parte
    el síntoma ya no está, el caso se cierra (CASO CERRADO).

    De paso guarda la huella de cada pista por tramo de 2 s (para "Reconstrucción de
    los hechos": qué cambió desde la foto) y cuánto chocan las pistas entre sí (para
    el Tablero de corcho). */

constexpr int kBandasHuella = 28; // tercios de octava de 31,5 Hz a 16 kHz
float centroBanda (int b);

struct Caso
{
    int numero = 0;
    Sintoma sintoma = Sintoma::barro;
    double inicio = 0, fin = 0; // segundos de línea de tiempo
    juce::String culpable;
    float porcentaje = 0;
    float excesoDb = 0;
    bool cerrado = false;
    int pasada = 0; // en qué pasada se vio por última vez
    Veredicto veredicto;
    std::vector<float> escena;
};

struct HuellaPista
{
    juce::String nombre;
    int lugar = -1;
    bool esVoz = false;
    float nivelDb = -120;
    float anchoDb = -60; // lado contra centro
    std::array<float, kBandasHuella> db {};
};

struct Tramo
{
    int64_t indice = 0; // posición / (kSalto * kCuadrosTramo)
    int64_t horaMs = 0; // cuándo se escuchó por última vez
    std::vector<HuellaPista> pistas;
    bool canta = false;
    float vozContraResto = 0; // dB, voz contra el instrumental entre 200 Hz y 5 kHz, mientras canta
    float instrumentalDb = -120;
};

struct Choque
{
    juce::String a, b;
    float puntaje = 0; // 0..1: qué parte de la banda comparten, en promedio
    float hz = 0;      // dónde chocan más
};

struct Cambio
{
    juce::String nombre;
    float nivelDb = 0, bandaDb = 0, bandaHz = 0, anchoDb = 0;
    float peso = 0; // para ordenar
    juce::String texto;
};

class Patrulla : private juce::Thread
{
public:
    static constexpr int kCuadrosTramo = 96; // ≈ 2 s a 48 kHz

    Patrulla (std::shared_ptr<bus::Comisaria> c, int lugarDetective);
    ~Patrulla() override;

    void arrancar() { startThread (juce::Thread::Priority::low); }
    void setGenero (int g) { genero.store (g); }
    void setActiva (bool a) { activa.store (a); }
    bool estaActiva() const { return activa.load(); }

    /** Un paso de patrulla, si hay audio nuevo. Lo llama el hilo; también se puede llamar a mano. */
    bool paso();

    // --- Expediente ---------------------------------------------------------
    std::vector<Caso> casos() const;
    int casosAbiertos() const;
    void borrarExpediente();
    /** "Desaparición en el estribillo": voz contra instrumental, partes fuertes contra suaves. */
    juce::String informeSecciones() const;
    float caidaEstribilloDb() const; // > 0: la voz se hunde en las partes fuertes

    // --- Reconstrucción de los hechos --------------------------------------
    void sacarFoto();
    bool hayFoto() const;
    int64_t horaFoto() const;
    std::vector<Cambio> queCambio (juce::String& informe) const;

    // --- Tablero de corcho --------------------------------------------------
    std::vector<HuellaPista> fichas() const; // última huella de cada pista
    std::vector<Choque> choques() const;     // de más a menos
    void borrarTablero();

    // Estado del proyecto
    juce::ValueTree aArbol() const;
    void desdeArbol (const juce::ValueTree&);

private:
    void run() override;
    void registrar (const Veredicto& v, double inicio, double fin, const std::vector<float>& escena);
    void cerrarCasos (Sintoma s, double inicio, double fin);
    void anotarTramo (const Ventana& w, const std::vector<std::vector<std::array<double, kBandasHuella>>>& bandas);
    void anotarChoques (const Ventana& w, const std::vector<std::vector<std::array<double, kBandasHuella>>>& bandas);

    std::shared_ptr<bus::Comisaria> comisaria;
    int lugarDet;
    std::atomic<int> genero { 0 };
    std::atomic<bool> activa { true };

    std::mutex pasoMutex;
    int64_t ultimoK = std::numeric_limits<int64_t>::min();
    int64_t ultimoTramo = std::numeric_limits<int64_t>::min();
    int pasada = 0;
    std::atomic<double> srVisto { 48000.0 };

    mutable std::mutex datos;
    std::vector<Caso> expediente;
    int contador = 0;
    std::map<int64_t, Tramo> tramos, foto;
    int64_t fotoMs = 0;
    std::map<juce::String, HuellaPista> ultimaHuella;
    struct Acumulado { double suma = 0; int pasos = 0; std::array<double, kBandasHuella> porBanda {}; };
    std::map<std::pair<juce::String, juce::String>, Acumulado> choquesAcum;

    JUCE_DECLARE_NON_COPYABLE (Patrulla)
};

} // namespace culpable
