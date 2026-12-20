#include "Comisaria.h"

#include <filesystem>

namespace culpable::bus
{

namespace
{
constexpr uint32_t kMagia = 0x43554c50; // "CULP"
constexpr uint32_t kVersion = 4;

juce::File archivoComisaria()
{
   #if JUCE_WINDOWS
    auto carpeta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Culpable");
   #else
    // Ruta fija: el directorio temporal de JUCE en Mac cambia según el DAW y acá
    // necesitamos que todos los procesos encuentren el mismo archivo.
    auto carpeta = juce::File ("/tmp/culpable");
   #endif
    carpeta.createDirectory();
    return carpeta.getChildFile ("comisaria-v" + juce::String (kVersion) + ".bin");
}

template <typename Fn>
void escribirConSeq (std::atomic<uint32_t>& seq, Fn&& fn)
{
    seq.fetch_add (1, std::memory_order_acq_rel); // impar: escribiendo
    std::atomic_thread_fence (std::memory_order_release);
    fn();
    std::atomic_thread_fence (std::memory_order_release);
    seq.fetch_add (1, std::memory_order_release); // par: listo
}

template <typename Fn>
bool leerConSeq (const std::atomic<uint32_t>& seq, Fn&& fn, uint32_t* seqLeida = nullptr)
{
    for (int intento = 0; intento < 4; ++intento)
    {
        const auto s1 = seq.load (std::memory_order_acquire);
        if ((s1 & 1u) != 0)
            continue;
        fn();
        std::atomic_thread_fence (std::memory_order_acquire);
        if (seq.load (std::memory_order_relaxed) == s1)
        {
            if (seqLeida != nullptr)
                *seqLeida = s1;
            return true;
        }
    }
    return false;
}
} // namespace

std::shared_ptr<Comisaria> Comisaria::obtener()
{
    static std::mutex m;
    static std::weak_ptr<Comisaria> unica;
    std::lock_guard<std::mutex> l (m);
    auto c = unica.lock();
    if (c == nullptr)
    {
        c = std::make_shared<Comisaria>();
        unica = c;
    }
    return c;
}

Comisaria::Comisaria()
{
    juce::InterProcessLock candado ("culpable-comisaria");
    const juce::InterProcessLock::ScopedLockType l (candado);

    const auto f = archivoComisaria();
    const auto tam = (std::uintmax_t) sizeof (Memoria);

    std::error_code ec;
    if (! f.existsAsFile())
        f.create();
    if (std::filesystem::file_size (f.getFullPathName().toStdString(), ec) != tam)
        std::filesystem::resize_file (f.getFullPathName().toStdString(), tam, ec);

    archivo = std::make_unique<juce::MemoryMappedFile> (f, juce::MemoryMappedFile::readWrite, false);
    if (archivo->getData() == nullptr || archivo->getSize() < sizeof (Memoria))
    {
        archivo.reset();
        return;
    }

    mem = static_cast<Memoria*> (archivo->getData());
    if (mem->magia != kMagia || mem->version != kVersion)
    {
        std::memset ((void*) mem, 0, sizeof (Memoria));
        mem->magia = kMagia;
        mem->version = kVersion;
        mem->inicializada.store (1);
    }
}

Comisaria::~Comisaria() = default;

int64_t Comisaria::ahoraMs()
{
    return (int64_t) juce::Time::currentTimeMillis();
}

int Comisaria::reclamar (int preferido)
{
    if (mem == nullptr)
        return -1;

    const auto ahora = ahoraMs();
    auto intentar = [&] (int i) -> bool
    {
        auto& lugar = mem->lugares[i];
        auto vieja = lugar.ficha.load();
        const bool libre = vieja == 0 || (ahora - lugar.latidoMs.load()) > kVidaMs * 3;
        if (! libre)
            return false;

        auto nueva = (uint32_t) juce::Random::getSystemRandom().nextInt (0x7ffffffe) + 1u;
        if (! lugar.ficha.compare_exchange_strong (vieja, nueva))
            return false;

        miFicha[i] = nueva;
        lugar.latidoMs.store (ahora);
        lugar.ultimoCuadro.store (std::numeric_limits<int64_t>::min());
        escribirConSeq (lugar.sentSeq, [&] { lugar.sentActiva = 0; lugar.sentDb = 0; });
        lugar.sentSuspendida.store (0);
        return true;
    };

    if (preferido >= 0 && preferido < kSlots && intentar (preferido))
        return preferido;

    for (int i = 0; i < kSlots; ++i)
        if (intentar (i))
            return i;

    return -1;
}

void Comisaria::liberar (int i)
{
    if (mem == nullptr || i < 0 || i >= kSlots)
        return;
    auto& lugar = mem->lugares[i];
    auto esperada = miFicha[i];
    escribirConSeq (lugar.metaSeq, [&] { lugar.rol = rolLibre; });
    lugar.ficha.compare_exchange_strong (esperada, 0u);
    miFicha[i] = 0;
}

void Comisaria::latido (int i)
{
    if (mem != nullptr && i >= 0 && i < kSlots)
        mem->lugares[i].latidoMs.store (ahoraMs(), std::memory_order_relaxed);
}

void Comisaria::escribirMeta (int i, int rol, int posicion, int paso, const juce::String& nombre, double sr, int tipo)
{
    if (mem == nullptr || i < 0 || i >= kSlots)
        return;
    auto& lugar = mem->lugares[i];
    escribirConSeq (lugar.metaSeq, [&]
    {
        lugar.rol = rol;
        lugar.posicion = posicion;
        lugar.paso = paso;
        lugar.tipo = tipo;
        lugar.sampleRate = sr;
        std::memset (lugar.nombre, 0, sizeof (lugar.nombre));
        nombre.copyToUTF8 (lugar.nombre, sizeof (lugar.nombre) - 1);
    });
}

Meta Comisaria::leerMeta (int i) const
{
    Meta m;
    if (mem == nullptr || i < 0 || i >= kSlots)
        return m;

    const auto& lugar = mem->lugares[i];
    if (lugar.ficha.load() == 0)
        return m;

    char nombre[64] {};
    leerConSeq (lugar.metaSeq, [&]
    {
        m.rol = lugar.rol;
        m.posicion = lugar.posicion;
        m.paso = lugar.paso;
        m.tipo = lugar.tipo;
        m.sampleRate = lugar.sampleRate;
        std::memcpy (nombre, lugar.nombre, sizeof (nombre));
    });
    nombre[63] = 0;
    m.nombre = juce::String::fromUTF8 (nombre);
    m.vivo = m.rol != rolLibre && (ahoraMs() - lugar.latidoMs.load()) < kVidaMs;
    return m;
}

void Comisaria::escribirCuadro (int i, int64_t pos, const float* reim, const float* reimLado, float pico) noexcept
{
    if (mem == nullptr || i < 0 || i >= kSlots)
        return;
    auto& lugar = mem->lugares[i];
    const auto indice = pos / kSalto;
    auto& c = lugar.cuadros[indiceAnillo (indice)];
    escribirConSeq (c.seq, [&]
    {
        c.pos = pos;
        c.pico = pico;
        for (int k = 0; k < kBins; ++k)
        {
            c.re[k] = reim[2 * k];
            c.im[k] = reim[2 * k + 1];
        }
        c.tieneLado = reimLado != nullptr ? 1 : 0;
        if (reimLado != nullptr)
        {
            for (int k = 0; k < kBinsLado; ++k)
            {
                c.ladoRe[k] = reimLado[2 * k];
                c.ladoIm[k] = reimLado[2 * k + 1];
            }
        }
    });
    lugar.ultimoCuadro.store (indice, std::memory_order_release);
}

bool Comisaria::leerCuadro (int i, int64_t indice, float* re, float* im) const noexcept
{
    Extra nada;
    return leerCuadro (i, indice, re, im, nada);
}

bool Comisaria::leerCuadro (int i, int64_t indice, float* re, float* im, Extra& extra) const noexcept
{
    if (mem == nullptr || i < 0 || i >= kSlots)
        return false;
    const auto& c = mem->lugares[i].cuadros[indiceAnillo (indice)];
    int64_t pos = 0;
    const bool ok = leerConSeq (c.seq, [&]
    {
        pos = c.pos;
        extra.pico = c.pico;
        extra.tieneLado = c.tieneLado != 0;
        std::memcpy (re, c.re, sizeof (float) * kBins);
        std::memcpy (im, c.im, sizeof (float) * kBins);
        if (extra.tieneLado && extra.ladoRe != nullptr && extra.ladoIm != nullptr)
        {
            std::memcpy (extra.ladoRe, c.ladoRe, sizeof (float) * kBinsLado);
            std::memcpy (extra.ladoIm, c.ladoIm, sizeof (float) * kBinsLado);
        }
    });
    return ok && pos == indice * kSalto;
}

int64_t Comisaria::ultimoCuadro (int i) const noexcept
{
    if (mem == nullptr || i < 0 || i >= kSlots)
        return std::numeric_limits<int64_t>::min();
    return mem->lugares[i].ultimoCuadro.load (std::memory_order_acquire);
}

void Comisaria::publicarTabla (Tabla& t, const std::vector<Intervalo>& v)
{
    if (mem == nullptr)
        return;
    escribirConSeq (t.seq, [&]
    {
        t.cantidad = (int32_t) std::min<size_t> (v.size(), kMaxIntervalos);
        for (int k = 0; k < t.cantidad; ++k)
            t.iv[k] = v[(size_t) k];
    });
}

bool Comisaria::leerTabla (const Tabla& t, std::vector<Intervalo>& destino, uint32_t& seqVista) const
{
    if (mem == nullptr)
        return false;
    const auto actual = t.seq.load (std::memory_order_acquire);
    if (actual == seqVista || (actual & 1u) != 0)
        return false;

    std::vector<Intervalo> copia;
    uint32_t leida = 0;
    const bool ok = leerConSeq (t.seq, [&]
    {
        const int n = juce::jlimit (0, kMaxIntervalos, (int) t.cantidad);
        copia.assign (t.iv, t.iv + n);
    }, &leida);

    if (! ok)
        return false;
    destino = std::move (copia);
    seqVista = leida;
    return true;
}

void Comisaria::escribirSentencia (int i, const DatosSentencia& s)
{
    if (mem == nullptr || i < 0 || i >= kSlots)
        return;
    auto& lugar = mem->lugares[i];
    escribirConSeq (lugar.sentSeq, [&]
    {
        lugar.sentActiva = s.activa ? 1 : 0;
        lugar.sentCondicion = s.condicion;
        lugar.sentLoHz = s.loHz;
        lugar.sentHiHz = s.hiHz;
        lugar.sentDb = s.db;
        lugar.sentTipo = s.tipo;
    });
    lugar.sentSuspendida.store (0);
}

DatosSentencia Comisaria::leerSentencia (int i, uint32_t& seqVista, bool& cambio) const
{
    DatosSentencia s;
    cambio = false;
    if (mem == nullptr || i < 0 || i >= kSlots)
        return s;
    const auto& lugar = mem->lugares[i];
    uint32_t leida = 0;
    if (leerConSeq (lugar.sentSeq, [&]
        {
            s.activa = lugar.sentActiva != 0;
            s.condicion = lugar.sentCondicion;
            s.loHz = lugar.sentLoHz;
            s.hiHz = lugar.sentHiHz;
            s.db = lugar.sentDb;
            s.tipo = lugar.sentTipo;
        }, &leida))
    {
        cambio = leida != seqVista;
        seqVista = leida;
    }
    return s;
}

void Comisaria::suspenderSentencia (int i, bool suspendida)
{
    if (mem != nullptr && i >= 0 && i < kSlots)
        mem->lugares[i].sentSuspendida.store (suspendida ? 1 : 0);
}

bool Comisaria::sentenciaSuspendida (int i) const
{
    return mem != nullptr && i >= 0 && i < kSlots && mem->lugares[i].sentSuspendida.load() != 0;
}

void Comisaria::escribirEq (const eq::Propuesta& p)
{
    if (mem == nullptr)
        return;
    auto& e = mem->eqVictima;
    escribirConSeq (e.seq, [&]
    {
        e.activa = p.activa ? 1 : 0;
        e.personalidad = p.personalidad;
        e.cantidad = std::min ((int) p.movimientos.size(), SentenciaEq::kMax);
        for (int i = 0; i < e.cantidad; ++i)
        {
            const auto& m = p.movimientos[(size_t) i];
            e.mov[i] = { m.banda, m.hz, m.db, m.q };
        }
    });
    e.suspendida.store (0);
}

eq::Propuesta Comisaria::leerEq (uint32_t& seqVista, bool& cambio) const
{
    eq::Propuesta p;
    cambio = false;
    if (mem == nullptr)
        return p;
    const auto& e = mem->eqVictima;
    uint32_t leida = 0;
    if (leerConSeq (e.seq, [&]
        {
            p.activa = e.activa != 0;
            p.personalidad = e.personalidad;
            p.movimientos.clear();
            for (int i = 0; i < juce::jlimit (0, SentenciaEq::kMax, e.cantidad); ++i)
                p.movimientos.push_back ({ e.mov[i].banda, e.mov[i].hz, e.mov[i].db, e.mov[i].q });
        }, &leida))
    {
        cambio = leida != seqVista;
        seqVista = leida;
    }
    return p;
}

void Comisaria::suspenderEq (bool suspendida)
{
    if (mem != nullptr)
        mem->eqVictima.suspendida.store (suspendida ? 1 : 0);
}

bool Comisaria::eqSuspendida() const
{
    return mem != nullptr && mem->eqVictima.suspendida.load() != 0;
}

void Comisaria::latidoVictima()
{
    if (mem != nullptr)
        mem->victimaLatidoMs.store (ahoraMs());
}

bool Comisaria::victimaViva() const
{
    return mem != nullptr && (ahoraMs() - mem->victimaLatidoMs.load()) < kVidaMs;
}


void Comisaria::dictarCodigo (int genero)
{
    if (mem == nullptr)
        return;
    escribirConSeq (mem->codigo.seq, [&] { mem->codigo.genero = genero; });
    latidoCodigo();
}

void Comisaria::latidoCodigo()
{
    if (mem != nullptr)
        mem->codigo.latidoMs.store (ahoraMs());
}

int Comisaria::leerCodigo (uint32_t& seqVista, bool& cambio) const
{
    cambio = false;
    if (mem == nullptr)
        return 0;
    int g = 0;
    uint32_t leida = 0;
    if (leerConSeq (mem->codigo.seq, [&] { g = mem->codigo.genero; }, &leida))
    {
        cambio = leida != seqVista;
        seqVista = leida;
    }
    return g;
}

bool Comisaria::hayCodigoDictado() const
{
    return mem != nullptr && mem->codigo.seq.load() != 0
        && (ahoraMs() - mem->codigo.latidoMs.load()) < kVidaMs;
}

} // namespace culpable::bus
