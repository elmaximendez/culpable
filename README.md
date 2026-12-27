# Culpable

*Detective de la mezcla, con foco en la voz principal.*

Algo suena mal y no sabés qué es. Culpable investiga la mezcla como un caso policial y te devuelve los sospechosos, ordenados de más a menos culpable, con el arreglo concreto para cada uno. La voz principal es **la víctima**; el resto de las pistas son sospechosos.

Esta es la **v1.1**: sin ARA. La Víctima se ocupa de la **sibilancia y la aspereza** de la voz; el Detective investiga ocho síntomas de la mezcla y cinco delitos contra la voz, y suma tres modos (Patrulla, Reconstrucción de los hechos y Tablero de corcho). El concepto completo está en el documento del proyecto (`culpable.md`).

## Las tres piezas

| Plugin | Dónde va | Qué hace |
|---|---|---|
| **Culpable Victima** | Al final de la cadena de la voz principal | Modo investigación: escucha la toma entera, aprende el perfil de la voz, encuentra cada ese y cada vocal que raspa, la alinea con la letra y arma la **Sala de evidencias**. |
| **Culpable Testigo** | Último en cada pista, en los retornos de reverb y delay, y (opcional) entre plugins de la cadena de la voz | No procesa nada. Reporta lo que pasa en su pista. Ejecuta recortes cuando el Detective dicta una sentencia. |
| **Culpable Detective** | En el master, **primero** en la cadena | Apretás **¡ALTO!** (o la tecla M, o el parámetro "Marcar" mapeado a una tecla del DAW) y analiza los últimos 2 segundos: escena del crimen, análisis forense, rueda de reconocimiento y veredicto. Además patrulla el tema mientras suena, compara contra una foto y arma el tablero de corcho. |

## Cómo se usa

1. Poné un **Testigo** último en cada pista y en los retornos de efectos. En la plaquita elegí la posición ("Pista", "Retorno de reverb o delay", "Coros o dobles de la voz", "Beat (el instrumental entero)" o "Cadena de la voz: paso N").
   - Si trabajás con el **beat en una sola pista** y las voces aparte, poné un Testigo en el beat con la posición **Beat**. Como no se puede bajar un instrumento suelto, el Detective te dice qué suele haber en la banda que molesta (bombo y bajo, synths, hi-hats...) y los recortes que tocan la zona de la voz van **sólo mientras canta** y de a poco (hasta −6 dB): en las partes sin voz el beat queda intacto.
2. Para la **cadena de custodia**, poné un Testigo **primero** en la cadena de la voz ("paso 1") y la **Víctima** al final. Si querés saber qué plugin rompió las eses, sumá Testigos entre plugin y plugin (paso 2, 3...).
3. En la Víctima pegá la letra, elegí el género (código penal) y apretá **Abrir el caso**. Si hay un Detective en el master, el código penal se elige ahí y todas las Víctimas de la sesión lo siguen solas (en la Víctima el selector queda bloqueado mientras el Detective esté cargado). Reproducí la toma entera. Al parar, se abre el expediente.
4. En la **Sala de evidencias** cada ese es una bolsa con su fader. Ordenalas por peligro, escuchalas solas o en contexto (con el transporte parado), seleccioná varias (clic, Shift+clic, Cmd/Ctrl+clic) y bajalas juntas.
5. **Sentencia sugerida** pone cada fader según el género sin pasar la constitución. **Ejecutar sentencia** la aplica. **Apelar** compara antes y después al mismo volumen; **Deshacer** vuelve atrás.
6. En el master, el **Detective** te dice quién tiene la culpa de cada síntoma y, con **Ejecutar sentencia**, aplica el arreglo en el Testigo de cada culpable (por ejemplo, un recorte cortito en el hi-hat sólo cuando cae sobre una ese). La Víctima, además, avisa si la cadena de la voz comete **abuso de autoridad** (un plugin que aplasta las eses de más).

### El Detective, pestaña por pestaña

- **¡ALTO! · Interrogatorio**: elegís qué investigar, o lo dejás en automático.
  - *Síntomas de la mezcla*: barro, chillido, sibilancia, retumbe, tapa la voz, **se cae en mono** (qué pista se cancela al sumar a mono; la sentencia le angosta el estéreo en esa banda) y **pega en el limitador** (quién está en los golpes que más le pegan al limitador).
  - *Delitos contra la voz* (necesitan la Víctima): **asfixia** (cuánto espacio le queda a la voz contra lo que pide el género), **fuego amigo** (la reverb que tapa el arranque de las frases, con una sentencia que la baja mientras canta, y los coros o dobles corridos en milisegundos), **suplantación de identidad** (un instrumento que toca en el registro de la voz y se mueve con ella) y **prueba en el celular** (cómo suena por un parlante chico: qué desaparece y qué queda adelante).
- **Patrulla · Expediente**: con "Patrullar mientras suena" el Detective escucha solo, cada ~2 s, y anota casos en el expediente con su culpable y su tramo del tema. Cuando volvés a pasar por esa parte y el síntoma ya no está, el caso queda **CERRADO**. "Interrogar este caso" abre el interrogatorio completo. El informe por sección mide la **desaparición en el estribillo**: cuánto se hunde la voz en las partes fuertes comparada con las suaves.
- **Reconstrucción de los hechos**: "Sacar foto" guarda cómo suena cada pista; después de tocar la mezcla, "¿Qué cambió?" te dice qué pista cambió de volumen, de color (la banda que más se movió) o de ancho estéreo.
- **Tablero de corcho**: una polaroid por pista con su huella espectral, la voz en el centro, y un hilo rojo entre las pistas que chocan (con la banda y el porcentaje que comparten).

El expediente, la foto y la pestaña elegida se guardan con el proyecto.

## Escena del crimen: la cadena en solapas

La Víctima, además de investigar, ahora arregla. Abajo de la línea de eses hay una **solapa por proceso** (EQ, Compresor, Saturación, Limitador). Cada solapa tiene su luz de encendido, se reordena con las flechas (el número dice su lugar en la cadena) y adentro se elige el modelo, cada uno con sus perillas. Los modelos copian cómo se comportan los clásicos, con nombres propios y sin marcas:

- **EQ:** *Lámpara* (pasivo de válvulas: pasos fijos, Realce y Atenuar graves a la vez, Aire, Calor de pares), *Consola* (Q proporcional y transformador con Mordida), *Gráfico* (10 bandas fijas por octava con Q proporcional), *Digital* (tres campanas con Q libre, pasa altos y pasa bajos, sin color) *Dinámico* (dos bandas que actúan sólo cuando esa zona se pasa del umbral; la curva se mueve en vivo), *Clase A* (inductores en pasos fijos, medios anchos y Hierro de transformador) y *Aire* (cinco bandas anchas fijas y un estante de aire muy ancho que llega hasta 40 kHz).
- **Compresor:** *FET* (rapidísimo, con mordida; con el ratio al máximo hace "todos los botones"), *Óptico* (lento, suelta según cuánto comprimió), *VCA* (limpio), *Válvula* (ratio variable, codo muy ancho), *Diodo* (codo blando, ataque medio y color de pares que crece con la compresión) y *Óptico val.* (óptico con válvula: suelta en dos tiempos, rápido y después con cola larga). Con **Foco** puede actuar sólo en una zona (graves, cuerpo, medios, presencia o aire).
- **Saturación:** Cinta, Válvula, Transistor y Excitador (satura sólo lo de arriba de 3 kHz y lo suma: brillo sin subir el EQ), con anti-aliasing por antiderivada (sin latencia).
- **Limitador:** Suave (codo ancho, suelta despacio) y Clip (redondea y nunca pasa el techo). Sin anticipación, así no agrega latencia.

**Antes / Después** compara la voz sin y con la cadena **al mismo volumen** (mide cuánto cambia el nivel y lo compensa), para que no engañe que suene más fuerte. **Proponer cadena** arma todo según cómo se mueve la voz antes de la cadena (compresor según la dinámica, un poco de cinta, limitador a −1 dB); **Volver** la deja como estaba.

**El Detective dicta el EQ.** Cuando el culpable de *Chillido*, *Barro* o *Retumbe* es la voz misma, la sentencia busca dónde sobresale y propone el ajuste ("Consola: medios agudos −3 dB en 4,2 kHz (Q 2)"). Si otras pistas *Tapan la voz*, también le propone a ella presencia y aire con la Lámpara. **Ejecutar sentencia** lo carga en la Víctima, **Apelar** lo compara con cómo estaba y **Deshacer** lo vuelve atrás.

**Dinámica por banda.** Mientras suena, la Víctima mide cuánto se mueve el nivel de la voz en cinco zonas (graves, cuerpo, medios, presencia, aire), sólo cuando canta. Cada banda sale **APLASTADA** (sobrecomprimida), **EN REGLA** o **SALTA** (le falta compresión), según lo esperado para una voz principal y el código penal del género. Si una zona se mueve mucho menos que la voz entera, avisa que algo la aplasta sólo a ella (un multibanda o un de-esser pasado). Los rangos esperados son valores iniciales para calibrar con tomas reales.

## Cómo funciona por dentro

- **Comisaría** (`source/core/Comisaria.*`): memoria compartida (archivo mapeado en `/tmp/culpable` o `%TEMP%\Culpable`) donde todas las instancias publican su espectro. Funciona aunque el DAW cargue cada plugin en un proceso distinto.
- **Sincronización**: cada instancia corta su audio en cuadros FFT alineados a la línea de tiempo del DAW (un cuadro termina en cada múltiplo de 1024 muestras), así el cuadro N de cada Testigo y del Detective son el mismo instante.
- **Porcentajes**: no se compara la energía de cada pista por separado. Se **proyecta** cada pista sobre el master en cada bin (`Re(X·M*) / |M|²`), así los porcentajes suman 100 y una pista que cancela aparece en negativo. Antes se estima el fader y el paneo de cada pista (mínimos cuadrados no negativos sobre los últimos ~4 s), porque el Testigo escucha antes del fader.
- **Eses**: la Víctima baja cada ese con ganancia de banda completa y fundidos de 3 ms (sin crossover ni EQ), así que si no tocás un fader el audio queda idéntico. La aspereza se trata con un EQ dinámico que actúa sólo en esa vocal.
- **Letra**: se alinea por secuencia (programación dinámica entre las consonantes que pueden sonar como ese y los eventos detectados). Es una aproximación: la alineación forzada fonema a fonema queda para una próxima versión.
- **Evidencia alterada**: la Víctima guarda una huella de nivel cada 256 muestras y la compara con lo que suena; si cambia, avisa.

## Compilar

Requiere CMake 3.22+ y un compilador C++20. JUCE 9.0.7 se descarga solo.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

- **Mac**: genera VST3 y AU universales (arm64 + x86_64), en `build/*_artefacts/Release/`. Copialos a `~/Library/Audio/Plug-Ins/VST3` y `~/Library/Audio/Plug-Ins/Components`.
- **Windows**: genera VST3. Copialos a `C:\Program Files\Common Files\VST3`.
- **GitHub Actions** compila Mac, Windows y Linux en cada push y deja los plugins como artefactos descargables (pestaña *Actions*). Los binarios de Mac no están firmados: la primera vez puede hacer falta `xattr -dr com.apple.quarantine <plugin>`.

### Pruebas

- `CulpablePruebas`: letra, detección de eses, proyección, comisaría, retraso entre pistas, mono, limitador, abuso de autoridad, EQ (respuesta medida con senos, saturación, sentencias) y dinámica por banda.
- `CulpableBanco`: dos sesiones simuladas con Víctima, Testigos y Detective (sin DAW). La segunda es un tema con verso y estribillo (voz, synth, reverb, coros corridos, una pista ensanchada que se cancela en mono, bombo y guitarras) que pasa por todos los síntomas, delitos y modos. Guarda capturas de las ventanas (`CulpableBanco <carpeta>`).

## Pendiente (próximas versiones)

- ARA en la Víctima (v2): análisis instantáneo, reanálisis de lo editado y sentencias que se mueven con la región.
- Alineación fonética real de la letra (español e inglés) y separación más fina de eses duras.
- Delitos que faltan: palabras asesinadas (necesita la alineación fonética) y falso testimonio.
- Calibrar los perfiles por género y los umbrales de los síntomas nuevos con tomas y mezclas reales. Todo lo nuevo está probado en el banco simulado, no todavía en un DAW.

## Activación

Quien compra recibe una clave de Gumroad. Se activa una vez, desde cualquiera de los tres plugins, y vale para los tres (`source/core/Licencia.*`, `source/core/PanelActivacion.*`).

- Cada clave sirve para **3 equipos**. Se conecta a Gumroad sólo al activar; después funciona sin internet.
- Sin activar, el audio pasa intacto, pero los plugins no procesan ni analizan.
- La activación queda en `%APPDATA%\Culpable\licencia.json` (Windows) o `~/Library/Application Support/Culpable/licencia.json` (Mac), atada a ese equipo.
- En Gumroad, el contenido del producto tiene que tener el bloque **License key** (Content → Insert → License key). El `product_id` está en `Licencia.h`.
- Una compra devuelta o en disputa no se puede activar. Si ya estaba activada, ese equipo sigue funcionando.
- Las pruebas usan un Gumroad de mentira y una carpeta temporal: no gastan usos ni tocan la licencia del equipo.

## Licencia de JUCE

JUCE se usa bajo AGPLv3 o licencia comercial. Para vender Culpable hace falta una licencia comercial de JUCE (la Starter es gratis por debajo de cierto nivel de facturación).
