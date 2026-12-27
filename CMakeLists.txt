cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS mínimo")
endif()

project(Culpable VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(CULPABLE_TESTS "Compilar las pruebas" ON)
set(CULPABLE_JUCE_DIR "" CACHE PATH "Carpeta local de JUCE (si está vacía se descarga JUCE 9.0.7)")

if(CULPABLE_JUCE_DIR)
    add_subdirectory(${CULPABLE_JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

set(CULPABLE_FORMATS VST3)
if(APPLE)
    list(APPEND CULPABLE_FORMATS AU)
endif()

# Inter (OFL, recursos/fuentes/OFL.txt), la letra de la web, recortada al español y con cifras tabulares
juce_add_binary_data(CulpableFuentes
    HEADER_NAME BinaryData.h
    NAMESPACE BinaryData
    SOURCES
        recursos/fuentes/Inter-Regular.ttf
        recursos/fuentes/Inter-Medium.ttf
        recursos/fuentes/Inter-SemiBold.ttf)
if(NOT MSVC)
    set_target_properties(CulpableFuentes PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

set(CULPABLE_CORE
    source/core/Comisaria.cpp
    source/core/Ecualizador.cpp
    source/core/Cadena.cpp
    source/core/Estilo.cpp
    source/core/Licencia.cpp
    source/core/PanelActivacion.cpp)

function(culpable_configurar destino)
    target_compile_definitions(${destino} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_include_directories(${destino} PRIVATE source)
    if(MSVC)
        target_compile_options(${destino} PRIVATE /utf-8)
    endif()
    target_link_libraries(${destino}
        PRIVATE juce::juce_audio_utils juce::juce_cryptography juce::juce_dsp CulpableFuentes
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endfunction()

# --- Víctima: al final de la cadena de la voz principal -----------------------
juce_add_plugin(CulpableVictima
    COMPANY_NAME "Culpable"
    PRODUCT_NAME "Culpable Victima"
    BUNDLE_ID "com.culpable.victima"
    PLUGIN_MANUFACTURER_CODE Culp
    PLUGIN_CODE Cvic
    FORMATS ${CULPABLE_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Analyzer
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(CulpableVictima PRIVATE ${CULPABLE_CORE}
    source/victima/Letra.cpp
    source/victima/Forense.cpp
    source/victima/VictimaProcessor.cpp
    source/victima/VictimaEditor.cpp
    source/victima/LineaDeEses.cpp
    source/victima/Dinamica.cpp
    source/victima/EscenaEq.cpp)
culpable_configurar(CulpableVictima)

# --- Testigo: último en cada pista, en retornos y entre plugins de la voz ----
juce_add_plugin(CulpableTestigo
    COMPANY_NAME "Culpable"
    PRODUCT_NAME "Culpable Testigo"
    BUNDLE_ID "com.culpable.testigo"
    PLUGIN_MANUFACTURER_CODE Culp
    PLUGIN_CODE Ctes
    FORMATS ${CULPABLE_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Analyzer
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(CulpableTestigo PRIVATE ${CULPABLE_CORE}
    source/testigo/TestigoProcessor.cpp
    source/testigo/TestigoEditor.cpp)
culpable_configurar(CulpableTestigo)

# --- Detective: en el master ------------------------------------------------
juce_add_plugin(CulpableDetective
    COMPANY_NAME "Culpable"
    PRODUCT_NAME "Culpable Detective"
    BUNDLE_ID "com.culpable.detective"
    PLUGIN_MANUFACTURER_CODE Culp
    PLUGIN_CODE Cdet
    FORMATS ${CULPABLE_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Analyzer
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(CulpableDetective PRIVATE ${CULPABLE_CORE}
    source/detective/Investigacion.cpp
    source/detective/Patrulla.cpp
    source/detective/DetectiveProcessor.cpp
    source/detective/DetectiveEditor.cpp
    source/detective/DetectiveVistas.cpp)
culpable_configurar(CulpableDetective)

# --- Pruebas ---------------------------------------------------------------
if(CULPABLE_TESTS)
    juce_add_console_app(CulpablePruebas PRODUCT_NAME "CulpablePruebas")
    target_sources(CulpablePruebas PRIVATE
        tests/Pruebas.cpp
        source/core/Licencia.cpp
        source/core/Comisaria.cpp
        source/core/Ecualizador.cpp
        source/core/Cadena.cpp
        source/victima/Dinamica.cpp
        source/victima/Letra.cpp
        source/victima/Forense.cpp
        source/detective/Investigacion.cpp
        source/detective/Patrulla.cpp)
    culpable_configurar(CulpablePruebas)
    target_compile_definitions(CulpablePruebas PRIVATE JUCE_USE_CURL=0)
endif()

# Banco de pruebas: sesión simulada con los tres plugins (sin DAW) y capturas.
if(CULPABLE_TESTS)
    juce_add_gui_app(CulpableBanco PRODUCT_NAME "CulpableBanco")
    target_sources(CulpableBanco PRIVATE
        tests/Banco.cpp
        ${CULPABLE_CORE}
        source/victima/Letra.cpp
        source/victima/Forense.cpp
        source/victima/VictimaProcessor.cpp
        source/victima/VictimaEditor.cpp
        source/victima/LineaDeEses.cpp
        source/victima/Dinamica.cpp
        source/victima/EscenaEq.cpp
        source/testigo/TestigoProcessor.cpp
        source/testigo/TestigoEditor.cpp
        source/detective/Investigacion.cpp
        source/detective/Patrulla.cpp
        source/detective/DetectiveProcessor.cpp
        source/detective/DetectiveEditor.cpp
        source/detective/DetectiveVistas.cpp)
    culpable_configurar(CulpableBanco)
    target_compile_definitions(CulpableBanco PRIVATE CULPABLE_BANCO=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    # Usa main() de consola también en Windows
    set_target_properties(CulpableBanco PROPERTIES WIN32_EXECUTABLE FALSE)
endif()
