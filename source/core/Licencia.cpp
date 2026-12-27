#include "Licencia.h"

#include "Comun.h"

#include <juce_cryptography/juce_cryptography.h>

namespace culpable
{

namespace
{
juce::File& carpetaDePruebas()
{
    static juce::File f;
    return f;
}

const juce::String& idDelEquipo()
{
    static const juce::String id = []
    {
        auto s = juce::SystemStats::getUniqueDeviceID();
        return s.isNotEmpty() ? s : juce::SystemStats::getComputerName();
    }();
    return id;
}

constexpr const char* kVerificar = "https://api.gumroad.com/v2/licenses/verify";
} // namespace

Licencia::Licencia() : juce::Thread ("Culpable licencia")
{
    leerAhora();
}

Licencia::~Licencia()
{
    signalThreadShouldExit();
    {
        const juce::ScopedLock l (candadoConexion);
        if (conexion != nullptr)
            conexion->cancel();
    }
    stopThread (15000);
}

void Licencia::usarCarpeta (const juce::File& f) { carpetaDePruebas() = f; }

juce::File Licencia::archivo()
{
    auto base = carpetaDePruebas();
    if (base == juce::File())
    {
        base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        base = base.getChildFile ("Culpable");
    }
    return base.getChildFile ("licencia.json");
}

juce::String Licencia::firma (const juce::String& clave)
{
    const auto t = clave + "|" + idDelEquipo() + "|culpable-expediente-1";
    return juce::SHA256 (t.toUTF8()).toHexString();
}

void Licencia::leerAhora()
{
    const juce::ScopedLock l (candadoArchivo);
    const auto f = archivo();
    fechaVista = f.getLastModificationTime().toMilliseconds();
    const auto v = juce::JSON::parse (f.loadFileAsString());
    const auto clave = v.getProperty ("clave", {}).toString();
    estaActiva.store (clave.isNotEmpty() && v.getProperty ("firma", {}).toString() == firma (clave));
}

void Licencia::revisar()
{
    const auto ahora = juce::Time::getMillisecondCounter();
    if (ahora - ultimaRevision < 1000)
        return;
    ultimaRevision = ahora;

    bool cambio;
    {
        const juce::ScopedLock l (candadoArchivo);
        cambio = archivo().getLastModificationTime().toMilliseconds() != fechaVista;
    }
    if (cambio)
        leerAhora();
}

void Licencia::pedirActivacion (const juce::String& clave)
{
    if (ocupada.exchange (true))
        return;
    stopThread (15000); // si terminó recién, espera a que el hilo salga del todo
    clavePedida = clave;
    ultimo.store (Resultado::ninguno);
    if (! startThread())
    {
        ultimo.store (Resultado::sinConexion);
        ocupada.store (false);
    }
}

void Licencia::run()
{
    const auto r = activar (clavePedida, [this] (const juce::String& c, bool contar) { return consultar (kVerificar, c, contar); });
    ultimo.store (r);
    ocupada.store (false);
}

Licencia::Resultado Licencia::activar (const juce::String& claveCruda, const Consulta& consulta)
{
    const auto clave = claveCruda.removeCharacters (" \t\r\n").toUpperCase();
    if (clave.isEmpty())
        return Resultado::claveVacia;

    // Ya está activado en este equipo con esa clave: no se gasta otro lugar.
    leerAhora();
    if (activa() && juce::JSON::parse (archivo().loadFileAsString()).getProperty ("clave", {}).toString() == clave)
        return Resultado::activada;

    auto evaluar = [&] (bool contar) -> Resultado
    {
        const auto r = consulta (clave, contar);
        if (r.codigo == 0)
            return Resultado::sinConexion;
        const auto v = juce::JSON::parse (r.cuerpo);
        if (! v.isObject() || ! v.hasProperty ("success") || r.codigo >= 500)
            return Resultado::errorServidor;
        if (! (bool) v["success"])
            return Resultado::claveInvalida;

        const auto compra = v["purchase"];
        const bool disputada = (bool) compra["disputed"] && ! (bool) compra["dispute_won"];
        if ((bool) compra["refunded"] || (bool) compra["chargebacked"] || disputada)
            return Resultado::reembolsada;

        // Al consultar tiene que quedar un lugar; al contar, este equipo ya está sumado.
        return (int) v["uses"] <= (contar ? kEquipos : kEquipos - 1) ? Resultado::activada : Resultado::sinLugar;
    };

    // Primero sólo se pregunta: un intento rechazado no gasta un lugar.
    if (const auto r = evaluar (false); r != Resultado::activada)
        return r;

    // Si no se va a poder guardar, mejor saberlo antes de gastar el lugar.
    const auto f = archivo();
    if (! f.getParentDirectory().createDirectory() || ! f.getParentDirectory().hasWriteAccess())
        return Resultado::noSeGuardo;

    if (const auto r = evaluar (true); r != Resultado::activada)
        return r;

    auto* o = new juce::DynamicObject();
    const juce::var datos (o);
    o->setProperty ("clave", clave);
    o->setProperty ("firma", firma (clave));
    if (! f.replaceWithText (juce::JSON::toString (datos)))
        return Resultado::noSeGuardo;

    leerAhora();
    return activa() ? Resultado::activada : Resultado::noSeGuardo;
}

Licencia::Respuesta Licencia::consultar (const juce::String& direccion, const juce::String& clave, bool contar)
{
    const auto url = juce::URL (direccion)
                         .withParameter ("product_id", kProducto)
                         .withParameter ("license_key", clave)
                         .withParameter ("increment_uses_count", contar ? "true" : "false");

    juce::WebInputStream s (url, true);
    s.withConnectionTimeout (12000);
    {
        const juce::ScopedLock l (candadoConexion);
        if (threadShouldExit())
            return {};
        conexion = &s;
    }

    Respuesta r;
    if (s.connect (nullptr))
    {
        r.codigo = s.getStatusCode();
        r.cuerpo = s.readEntireStreamAsString();
    }

    const juce::ScopedLock l (candadoConexion);
    conexion = nullptr;
    return r;
}

juce::String Licencia::mensaje (Resultado r)
{
    switch (r)
    {
        case Resultado::ninguno:       return {};
        case Resultado::activada:      return T ("Listo, Culpable quedó activado en este equipo.");
        case Resultado::claveVacia:    return T ("Pegá la clave que te llegó con la compra.");
        case Resultado::claveInvalida: return T ("Esa clave no existe. Copiala de nuevo del mail de Gumroad.");
        case Resultado::reembolsada:   return T ("Esa compra fue devuelta o está en disputa, así que la clave ya no sirve.");
        case Resultado::sinLugar:      return T ("Esa clave ya se usó en 3 equipos. Respondé el mail de la compra y lo vemos.");
        case Resultado::sinConexion:   return T ("No pude conectarme. Revisá internet (o el firewall) y probá de nuevo.");
        case Resultado::errorServidor: return T ("Gumroad no respondió bien. Probá de nuevo en un rato.");
        case Resultado::noSeGuardo:    return T ("No pude guardar la activación. Revisá los permisos de tu usuario.");
    }
    return {};
}

} // namespace culpable
