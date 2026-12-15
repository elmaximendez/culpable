#pragma once

#include <juce_data_structures/juce_data_structures.h>

namespace culpable
{

/** Preferencias globales de Culpable (por ejemplo, "No volver a mostrar"). */
inline juce::PropertiesFile& ajustes()
{
    static juce::ApplicationProperties props;
    static bool listo = []
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "Culpable";
        o.filenameSuffix = ".settings";
        o.folderName = "Culpable";
        o.osxLibrarySubFolder = "Application Support";
        o.storageFormat = juce::PropertiesFile::storeAsXML;
        props.setStorageParameters (o);
        return true;
    }();
    juce::ignoreUnused (listo);
    return *props.getUserSettings();
}

} // namespace culpable
