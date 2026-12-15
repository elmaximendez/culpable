#include "Letra.h"

namespace culpable
{

namespace
{
juce::juce_wchar sinTilde (juce::juce_wchar c)
{
    // minúscula sin depender del locale del sistema
    if (c >= 'A' && c <= 'Z') c += 32;
    else if (c >= 0xc0 && c <= 0xde && c != 0xd7) c += 32;
    switch (c)
    {
        case 0xe1: case 0xe0: case 0xe4: case 0xe2: return 'a';
        case 0xe9: case 0xe8: case 0xeb: case 0xea: return 'e';
        case 0xed: case 0xec: case 0xef: case 0xee: return 'i';
        case 0xf3: case 0xf2: case 0xf6: case 0xf4: return 'o';
        case 0xfa: case 0xf9: case 0xfc: case 0xfb: return 'u';
        case 0xe7: return 's'; // ç
        default: return c;
    }
}

bool esLetra (juce::juce_wchar c)
{
    // iswalpha depende del locale: con "C" no reconoce á, ñ, ü...
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '\''
        || (c >= 0xc0 && c <= 0x24f && c != 0xd7 && c != 0xf7);
}
} // namespace

Letra Letra::analizar (const juce::String& texto)
{
    Letra l;

    // Palabras
    juce::String actual;
    for (auto p = texto.getCharPointer(); ! p.isEmpty(); ++p)
    {
        const auto c = *p;
        if (esLetra (c))
            actual += juce::String::charToString (c);
        else if (actual.isNotEmpty())
        {
            l.palabras.add (actual);
            actual.clear();
        }
    }
    if (actual.isNotEmpty())
        l.palabras.add (actual);

    // Consonantes que pueden sonar como "ese"
    for (int w = 0; w < l.palabras.size(); ++w)
    {
        juce::Array<juce::juce_wchar> letras;
        for (auto p = l.palabras[w].getCharPointer(); ! p.isEmpty(); ++p)
            letras.add (sinTilde (*p));

        auto en = [&] (int i) -> juce::juce_wchar { return i >= 0 && i < letras.size() ? letras[i] : 0; };
        auto agregar = [&] (const char* t, bool dura)
        {
            if (! l.consonantes.empty())
            {
                const auto& ult = l.consonantes.back();
                if (ult.palabra == w && ult.dura == dura && ult.texto == t)
                    return; // "ss", "tt": una sola
            }
            l.consonantes.push_back ({ w, juce::String (t), dura });
        };

        for (int i = 0; i < letras.size(); ++i)
        {
            const auto c = en (i), sig = en (i + 1);
            switch (c)
            {
                case 's':
                    if (sig == 'h') { agregar ("sh", false); ++i; }
                    else agregar ("s", false);
                    break;
                case 'z': agregar ("z", false); break;
                case 'x': agregar ("x", false); break;
                case 'c':
                    if (sig == 'h') { agregar ("ch", true); ++i; }
                    else if (sig == 'e' || sig == 'i' || sig == 'y') agregar ("c", false);
                    else agregar ("c", true);
                    break;
                case 't':
                    if (sig == 'h') { ++i; } // "th": fricativa suave, casi nunca molesta
                    else agregar ("t", true);
                    break;
                case 'k': agregar ("k", true); break;
                case 'q': agregar ("q", true); break;
                default: break;
            }
        }
    }
    return l;
}

std::vector<int> alinearConLetra (const std::vector<bool>& eventosDuros, const Letra& letra)
{
    const int E = (int) eventosDuros.size();
    const int C = (int) letra.consonantes.size();
    std::vector<int> resultado ((size_t) E, -1);
    if (E == 0 || C == 0)
        return resultado;

    constexpr float costoCambio = 0.8f;     // ese suave detectada sobre consonante dura o al revés
    constexpr float costoSaltarSuave = 0.7f;// una s de la letra que no sonó (o se aspiró)
    constexpr float costoSaltarDura = 0.25f;// las t y k casi nunca molestan: es normal saltarlas
    constexpr float costoSaltarEvento = 1.0f;

    const size_t ancho = (size_t) C + 1;
    std::vector<float> costo (((size_t) E + 1) * ancho, 0.0f);
    std::vector<uint8_t> desde (((size_t) E + 1) * ancho, 0);
    auto at = [&] (int i, int j) -> size_t { return (size_t) i * ancho + (size_t) j; };

    for (int j = 1; j <= C; ++j)
    {
        costo[at (0, j)] = costo[at (0, j - 1)] + (letra.consonantes[(size_t) j - 1].dura ? costoSaltarDura : costoSaltarSuave);
        desde[at (0, j)] = 2;
    }
    for (int i = 1; i <= E; ++i)
    {
        costo[at (i, 0)] = costo[at (i - 1, 0)] + costoSaltarEvento;
        desde[at (i, 0)] = 1;
    }

    for (int i = 1; i <= E; ++i)
    {
        for (int j = 1; j <= C; ++j)
        {
            const auto& cons = letra.consonantes[(size_t) j - 1];
            // Desempate: la letra se reparte más o menos pareja en el tiempo, así que
            // se prefiere que el evento i caiga en una posición proporcional de la letra.
            const float desvio = std::abs ((float) i / (float) E - (float) j / (float) C);
            const float coincidir = costo[at (i - 1, j - 1)] + (cons.dura == eventosDuros[(size_t) i - 1] ? 0.0f : costoCambio)
                                  + 0.05f * desvio;
            const float saltarEvento = costo[at (i - 1, j)] + costoSaltarEvento;
            const float saltarLetra = costo[at (i, j - 1)] + (cons.dura ? costoSaltarDura : costoSaltarSuave);

            float mejor = coincidir;
            uint8_t de = 0;
            if (saltarEvento < mejor) { mejor = saltarEvento; de = 1; }
            if (saltarLetra < mejor) { mejor = saltarLetra; de = 2; }
            costo[at (i, j)] = mejor;
            desde[at (i, j)] = de;
        }
    }

    int i = E, j = C;
    while (i > 0 && j > 0)
    {
        const auto de = desde[at (i, j)];
        if (de == 0)
        {
            resultado[(size_t) i - 1] = j - 1;
            --i;
            --j;
        }
        else if (de == 1)
            --i;
        else
            --j;
    }
    return resultado;
}

} // namespace culpable
