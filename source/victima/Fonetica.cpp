#include "Fonetica.h"

#include <set>

namespace culpable
{

bool Fono::puedeSerEse() const
{
    return clase == ClaseFono::sibilante || clase == ClaseFono::africada || esDura();
}

bool Fono::esDura() const
{
    if (clase == ClaseFono::africada)
        return true;
    if (clase != ClaseFono::oclusiva)
        return false;
    const auto c = texto.isEmpty() ? (juce::juce_wchar) 0 : letras::sinTilde (texto[0]);
    return c == 't' || c == 'k' || c == 'c' || c == 'q' || c == 'x';
}

namespace
{
using Letras = std::vector<juce::juce_wchar>;

bool esVocal (juce::juce_wchar c)
{
    return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u';
}

juce::String textoDe (const Letras& l, int desde, int cuantas)
{
    juce::String t;
    for (int i = desde; i < desde + cuantas && i < (int) l.size(); ++i)
        t += juce::String::charToString (l[(size_t) i]);
    return t;
}

/** Agrega un fono; las vocales seguidas (diptongos, hiatos) y las consonantes
    repetidas ("ss", "ll", "rr") quedan en uno solo. */
void agregar (std::vector<Fono>& fonos, int palabra, ClaseFono clase, const juce::String& texto)
{
    if (! fonos.empty())
    {
        auto& ult = fonos.back();
        if (ult.palabra == palabra && ult.clase == clase
            && (clase == ClaseFono::vocal || ult.texto == texto || (clase == ClaseFono::sibilante && texto == "s" && ult.texto == "s")))
        {
            ult.texto += texto;
            return;
        }
    }
    fonos.push_back ({ clase, palabra, texto });
}

void espanol (const Letras& l, int w, std::vector<Fono>& f)
{
    const int n = (int) l.size();
    auto en = [&] (int i) -> juce::juce_wchar { return i >= 0 && i < n ? l[(size_t) i] : 0; };
    auto vocalAntes = [&] (int i) { return ! f.empty() && f.back().palabra == w && f.back().clase == ClaseFono::vocal && i > 0; };

    for (int i = 0; i < n; ++i)
    {
        const auto c = en (i), sig = en (i + 1);
        if (esVocal (c) || c == 0xfc /* ü */)
        {
            agregar (f, w, ClaseFono::vocal, textoDe (l, i, 1));
            continue;
        }
        switch (c)
        {
            case 'y':
                // "y" sola o al final de palabra es vocal; antes de vocal, consonante
                // (en el Río de la Plata suena "sh": una sibilante).
                if (esVocal (sig)) agregar (f, w, ClaseFono::sibilante, "y");
                else agregar (f, w, ClaseFono::vocal, "y");
                break;
            case 'h': break; // muda (la "ch" se resuelve en la c)
            case 'c':
                if (sig == 'h') { agregar (f, w, ClaseFono::africada, "ch"); ++i; }
                else if (sig == 'e' || sig == 'i') agregar (f, w, ClaseFono::sibilante, "c");
                else agregar (f, w, ClaseFono::oclusiva, "c");
                break;
            case 'q':
                agregar (f, w, ClaseFono::oclusiva, sig == 'u' ? "qu" : "q");
                if (sig == 'u') ++i;
                break;
            case 'g':
                if (sig == 'e' || sig == 'i') agregar (f, w, ClaseFono::fricativa, "g");
                else if (sig == 'u' && (en (i + 2) == 'e' || en (i + 2) == 'i')) { agregar (f, w, ClaseFono::oclusiva, "gu"); ++i; }
                else agregar (f, w, vocalAntes (i) && esVocal (sig) ? ClaseFono::liquida : ClaseFono::oclusiva, "g");
                break;
            case 'j': agregar (f, w, ClaseFono::fricativa, "j"); break;
            case 's': case 'z': agregar (f, w, ClaseFono::sibilante, textoDe (l, i, 1)); break;
            case 'x':
                agregar (f, w, ClaseFono::oclusiva, "x");
                agregar (f, w, ClaseFono::sibilante, "x");
                break;
            case 'b': case 'v': case 'd':
                // Entre vocales casi no se cierran: suenan sonoras, como una líquida.
                agregar (f, w, vocalAntes (i) && esVocal (sig) ? ClaseFono::liquida : ClaseFono::oclusiva, textoDe (l, i, 1));
                break;
            case 'p': case 't': case 'k': agregar (f, w, ClaseFono::oclusiva, textoDe (l, i, 1)); break;
            case 'f': agregar (f, w, ClaseFono::fricativa, "f"); break;
            case 'm': case 'n': case 0xf1 /* ñ */: agregar (f, w, ClaseFono::nasal, textoDe (l, i, 1)); break;
            case 'l':
                if (sig == 'l') { agregar (f, w, ClaseFono::sibilante, "ll"); ++i; }
                else agregar (f, w, ClaseFono::liquida, "l");
                break;
            case 'r': case 'w': agregar (f, w, ClaseFono::liquida, textoDe (l, i, 1)); break;
            default: break;
        }
    }
}

void ingles (const Letras& l0, int w, std::vector<Fono>& f)
{
    // Excepciones comunes en letras de canciones.
    const auto palabra = textoDe (l0, 0, (int) l0.size());
    if (palabra == "one") { agregar (f, w, ClaseFono::liquida, "o"); agregar (f, w, ClaseFono::vocal, "ne"); return; }
    if (palabra == "of") { agregar (f, w, ClaseFono::vocal, "o"); agregar (f, w, ClaseFono::fricativa, "f"); return; }

    Letras l;
    for (auto c : l0)
        if (c != '\'')
            l.push_back (c);
    int n = (int) l.size();
    // "e" final muda (love, time, place), salvo en palabras cortas (the, me, be).
    bool eMuda = n > 3 && l[(size_t) n - 1] == 'e' && ! esVocal (l[(size_t) n - 2]) && l[(size_t) n - 2] != 'l';
    auto en = [&] (int i) -> juce::juce_wchar { return i >= 0 && i < n ? l[(size_t) i] : 0; };
    auto empieza = [&] (int i, const char* t)
    {
        for (int k = 0; t[k] != 0; ++k)
            if (en (i + k) != (juce::juce_wchar) t[k])
                return false;
        return true;
    };

    for (int i = 0; i < n; ++i)
    {
        const auto c = en (i), sig = en (i + 1);
        if (eMuda && i == n - 1)
            break;
        if (esVocal (c) || (c == 'y' && i > 0 && ! esVocal (sig)))
        {
            agregar (f, w, ClaseFono::vocal, textoDe (l, i, 1));
            continue;
        }
        if (empieza (i, "tion") || empieza (i, "sion") || empieza (i, "ssion"))
        {
            const int largo = c == 's' && sig == 's' ? 5 : 4;
            agregar (f, w, ClaseFono::sibilante, textoDe (l, i, largo - 2));
            agregar (f, w, ClaseFono::vocal, "o");
            agregar (f, w, ClaseFono::nasal, "n");
            i += largo - 1;
            continue;
        }
        if (empieza (i, "ture")) { agregar (f, w, ClaseFono::africada, "t"); continue; }
        if (empieza (i, "ght")) { agregar (f, w, ClaseFono::oclusiva, "ght"); i += 2; continue; }
        if (empieza (i, "ough") && i + 4 == n) { agregar (f, w, ClaseFono::vocal, "ou"); i += 3; continue; }
        switch (c)
        {
            case 'y': agregar (f, w, ClaseFono::liquida, "y"); break;
            case 'h':
                if (i == 0 || esVocal (en (i - 1))) agregar (f, w, ClaseFono::fricativa, "h");
                break;
            case 'c':
                if (sig == 'h') { agregar (f, w, en (i + 2) == 'r' ? ClaseFono::oclusiva : ClaseFono::africada, "ch"); ++i; }
                else if (sig == 'k') { agregar (f, w, ClaseFono::oclusiva, "ck"); ++i; }
                else if (sig == 'e' || sig == 'i' || sig == 'y') agregar (f, w, ClaseFono::sibilante, "c");
                else agregar (f, w, ClaseFono::oclusiva, "c");
                break;
            case 's':
                if (sig == 'h') { agregar (f, w, ClaseFono::sibilante, "sh"); ++i; }
                else agregar (f, w, ClaseFono::sibilante, "s");
                break;
            case 'z': agregar (f, w, ClaseFono::sibilante, "z"); break;
            case 'x':
                if (i == 0) agregar (f, w, ClaseFono::sibilante, "x");
                else { agregar (f, w, ClaseFono::oclusiva, "x"); agregar (f, w, ClaseFono::sibilante, "x"); }
                break;
            case 't':
                if (sig == 'h') { agregar (f, w, ClaseFono::fricativa, "th"); ++i; }
                else if (sig == 'c' && en (i + 2) == 'h') { agregar (f, w, ClaseFono::africada, "tch"); i += 2; }
                else agregar (f, w, ClaseFono::oclusiva, "t");
                break;
            case 'p':
                if (sig == 'h') { agregar (f, w, ClaseFono::fricativa, "ph"); ++i; }
                else agregar (f, w, ClaseFono::oclusiva, "p");
                break;
            case 'w':
                if (sig == 'h') ++i;
                if (sig == 'r' && i == 0) break; // "wr": la w es muda
                agregar (f, w, ClaseFono::liquida, "w");
                break;
            case 'k':
                if (sig == 'n' && i == 0) break; // "kn": la k es muda
                agregar (f, w, ClaseFono::oclusiva, "k");
                break;
            case 'g':
                if (sig == 'h') { ++i; break; } // "gh" muda (though, high)
                if (sig == 'n' && i == 0) break;
                if ((sig == 'e' || sig == 'i' || sig == 'y') && i > 0) agregar (f, w, ClaseFono::africada, "g");
                else agregar (f, w, ClaseFono::oclusiva, "g");
                break;
            case 'j': agregar (f, w, ClaseFono::africada, "j"); break;
            case 'q':
                agregar (f, w, ClaseFono::oclusiva, "q");
                if (sig == 'u') { agregar (f, w, ClaseFono::liquida, "u"); ++i; }
                break;
            case 'f': case 'v': agregar (f, w, ClaseFono::fricativa, textoDe (l, i, 1)); break;
            case 'b': case 'd': agregar (f, w, ClaseFono::oclusiva, textoDe (l, i, 1)); break;
            case 'm':
                if (sig == 'b' && i + 2 == n) { agregar (f, w, ClaseFono::nasal, "mb"); ++i; break; }
                agregar (f, w, ClaseFono::nasal, "m");
                break;
            case 'n':
                if (sig == 'g') { agregar (f, w, ClaseFono::nasal, "ng"); ++i; break; }
                agregar (f, w, ClaseFono::nasal, "n");
                break;
            case 'l': case 'r': agregar (f, w, ClaseFono::liquida, textoDe (l, i, 1)); break;
            default: break;
        }
    }
}

const std::set<juce::String>& palabrasEspanol()
{
    static const std::set<juce::String> p { "de", "la", "que", "el", "en", "y", "los", "se", "no", "me", "te", "mi", "tu",
        "lo", "las", "por", "un", "una", "con", "para", "es", "si", "yo", "como", "mas", "pero", "ya", "todo", "esta",
        "cuando", "quiero", "amor", "vida", "corazon", "noche", "siempre", "nada", "sos", "vos", "estoy", "eres", "soy",
        "porque", "donde", "solo", "sin", "hay", "del", "al", "le", "nos", "tus", "mis", "ahora", "nunca", "ella", "el" };
    return p;
}

const std::set<juce::String>& palabrasIngles()
{
    static const std::set<juce::String> p { "the", "you", "i", "to", "and", "a", "me", "my", "it", "in", "is", "that",
        "your", "love", "on", "be", "all", "we", "for", "so", "dont", "can", "im", "what", "with", "this", "just", "know",
        "like", "baby", "oh", "of", "but", "when", "never", "feel", "got", "get", "want", "night", "heart", "time", "go",
        "never", "she", "he", "they", "are", "was", "will", "youre", "its", "now", "up", "down", "say", "tell" };
    return p;
}
} // namespace

Fonetica Fonetica::transcribir (const juce::String& texto)
{
    Fonetica r;
    auto lineasTexto = juce::StringArray::fromLines (texto);
    bool inglesAnterior = false;

    for (auto& linea : lineasTexto)
    {
        // Palabras de la línea (con el mismo criterio que Letra::analizar).
        juce::StringArray palabras;
        juce::String actual;
        bool marcasEspanol = false;
        for (auto p = linea.getCharPointer(); ! p.isEmpty(); ++p)
        {
            const auto c = *p;
            if (c == 0xf1 || c == 0xd1 || c == 0xbf || c == 0xa1 || (c >= 0xe1 && c <= 0xfa && c != 0xe7))
                marcasEspanol = true;
            if (letras::esLetra (c))
                actual += juce::String::charToString (c);
            else if (actual.isNotEmpty())
            {
                palabras.add (actual);
                actual.clear();
            }
        }
        if (actual.isNotEmpty())
            palabras.add (actual);
        if (palabras.isEmpty())
            continue;

        // Idioma de la línea
        int es = marcasEspanol ? 3 : 0, en = 0;
        std::vector<Letras> normalizadas;
        for (auto& w : palabras)
        {
            Letras l;
            juce::String plana;
            for (auto p = w.getCharPointer(); ! p.isEmpty(); ++p)
            {
                const auto c = *p;
                l.push_back (c == 0xd1 ? (juce::juce_wchar) 0xf1 : (c == 0xfc || c == 0xdc ? (juce::juce_wchar) 0xfc : letras::sinTilde (c)));
                if (c != '\'')
                    plana += juce::String::charToString (letras::sinTilde (c));
            }
            normalizadas.push_back (std::move (l));
            es += palabrasEspanol().count (plana) ? 1 : 0;
            en += palabrasIngles().count (plana) ? 1 : 0;
        }
        const bool enIngles = en > es || (en == es && inglesAnterior && en > 0);
        inglesAnterior = enIngles;

        for (int k = 0; k < palabras.size(); ++k)
        {
            const int w = r.palabras.size();
            r.palabras.add (palabras[k]);
            r.lineaDePalabra.push_back (r.lineas);
            r.palabraEnIngles.push_back (enIngles);
            if (enIngles)
                ingles (normalizadas[(size_t) k], w, r.fonos);
            else
                espanol (normalizadas[(size_t) k], w, r.fonos);
        }
        ++r.lineas;
    }
    return r;
}

juce::String Fonetica::resumen (int palabra) const
{
    static const char* letrasClase = "VNLSAFO";
    juce::String t;
    for (auto& f : fonos)
        if (f.palabra == palabra)
            t += juce::String::charToString ((juce::juce_wchar) letrasClase[(int) f.clase]);
    return t;
}

} // namespace culpable
