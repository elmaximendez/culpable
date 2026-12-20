# Culpable

*Detective de la mezcla, con foco en la voz principal.*

Algo suena mal y no sabés qué es. Culpable investiga la mezcla como un caso policial y te devuelve los sospechosos, ordenados de más a menos culpable, con el arreglo concreto para cada uno. La voz principal es **la víctima**; el resto de las pistas son sospechosos.

Esta es la **v1**: sin ARA, con foco en **sibilancia y aspereza** de la voz. El concepto completo está en el documento del proyecto (`culpable.md`).

## Las tres piezas

| Plugin | Dónde va | Qué hace |
|---|---|---|
| **Culpable Victima** | Al final de la cadena de la voz principal | Modo investigación: escucha la toma entera, aprende el perfil de la voz, encuentra cada ese, cada vocal que raspa y cada respiración inflada, la alinea con la letra y arma la **Sala de evidencias**. |
| **Culpable Testigo** | Último en cada pista, en los retornos de reverb y delay, y (opcional) entre plugins de la cadena de la voz | No procesa nada. Reporta lo que pasa en su pista. Ejecuta recortes cuando el Detective dicta una sentencia. |
| **Culpable Detective** | En el master, **primero** en la cadena | Apretás **¡ALTO!** (o la tecla M, o el parámetro "Marcar" mapeado a una tecla del DAW) y analiza los últimos 2 segundos: escena del crimen, análisis forense, rueda de reconocimiento y veredicto. |

## Cómo se usa (v1)

1. Poné un **Testigo** último en cada pista y en los retornos de efectos. En la plaquita elegí la posición ("Pista", "Retorno de reverb o delay" o "Cadena de la voz: paso N").
2. Para la **cadena de custodia**, poné un Testigo **primero** en la cadena de la voz ("paso 1") y la **Víctima** al final. Si querés saber qué plugin rompió las eses, sumá Testigos entre plugin y plugin (paso 2, 3...).
3. En la Víctima pegá la letra, elegí el género (código penal) y apretá **Abrir el caso**. Reproducí la toma entera. Al parar, se abre el expediente.
4. En la **Sala de evidencias** cada ese es una bolsa con su fader. Ordenalas por peligro, escuchalas solas o en contexto (con el transporte parado), seleccioná varias (clic, Shift+clic, Cmd/Ctrl+clic) y bajalas juntas.
5. **Sentencia sugerida** pone cada fader según el género sin pasar la constitución. **Ejecutar sentencia** la aplica. **Apelar** compara antes y después al mismo volumen; **Deshacer** vuelve atrás.
6. En el master, el **Detective** te dice quién tiene la culpa de cada síntoma (barro, chillido, sibilancia, retumbe, tapa la voz, se cae en mono, pega en el limitador) y, con **Ejecutar sentencia**, aplica el arreglo en el Testigo de cada culpable: un recorte cortito en el hi-hat sólo cuando cae sobre una ese, achicar el estéreo de un sinte en la banda que se cancela, dar vuelta la polaridad de un canal o bajarle el ataque al bombo.

## Cómo funciona por dentro

- **Comisaría** (`source/core/Comisaria.*`): memoria compartida (archivo mapeado en `/tmp/culpable` o `%TEMP%\Culpable`) donde todas las instancias publican su espectro: el medio (L+R)/2 y, en 16 bits, el lateral (L−R)/2. Funciona aunque el DAW cargue cada plugin en un proceso distinto.
- **Sincronización**: cada instancia corta su audio en cuadros FFT alineados a la línea de tiempo del DAW (un cuadro termina en cada múltiplo de 1024 muestras), así el cuadro N de cada Testigo y del Detective son el mismo instante.
- **Porcentajes**: no se compara la energía de cada pista por separado. Se **proyecta** cada pista sobre el master en cada bin (`Re(X·M*) / |M|²`), así los porcentajes suman 100 y una pista que cancela aparece en negativo. Antes se estima el fader y el paneo de cada pista (mínimos cuadrados no negativos sobre los últimos ~4 s), porque el Testigo escucha antes del fader.
- **Se cae en mono**: al sumar a mono cada bin queda en |M|²; lo que no se cancela quedaría en max(|M|², |S|²). Un instrumento al centro o paneado a un costado no pierde nada; lo que se pierde por cancelación es max(0, |S|² − |M|²) (polaridad dada vuelta, ensanchadores con retardo). Se busca la octava que más pierde y se reparte esa pérdida entre las pistas con su medio y su lateral después del fader y del paneo (estimados por separado para L y R).
- **Pega en el limitador**: se reconstruye la forma de onda de los últimos 2 s (la parte central de cada cuadro, sin la ventana) del master y de cada pista. En las muestras que quedan a menos de 2 dB del pico se reparte el pico entre las pistas (Σ x·m / Σ m²): es exacto y suma 100.
- **Síntoma automático**: primero mira lo que está mal en cualquier género. Si alguna octava pierde 3 dB o más al sumar a mono, elige "Se cae en mono". Si los picos pasan 0 dBFS por 3 dB o más, elige "Pega en el limitador": el Detective va primero en el master, así que el limitador todavía no actuó y tendría que comerse eso de los golpes. Si pasan las dos cosas, gana la más grave. Si no, y la Víctima está en la voz, mira de quién es la banda de 1 a 4 kHz en los cuadros donde la voz canta (con la misma proyección de los porcentajes): si la voz tiene menos del 40%, elige "Tapa la voz". Si no, elige la banda (barro, chillido, sibilancia o retumbe) que más se pasa de la pendiente esperada para el código penal.
- **Eses**: la Víctima baja cada ese con ganancia de banda completa y fundidos de 3 ms (sin crossover ni EQ), así que si no tocás un fader el audio queda idéntico. La aspereza se trata con un EQ dinámico que actúa sólo en esa vocal.
- **Letra**: alineación forzada fono por fono. Cada línea se transcribe a clases de fonos (vocal, nasal, líquida, sibilante, africada, fricativa, oclusiva) con reglas de español rioplatense o de inglés, según la línea. Por cada cuadro de la toma se mide cuánto suena, cuánto aire agudo tiene frente al cuerpo de la voz y cuán periódico es (autocorrelación normalizada). Un Viterbi recorre la letra con duraciones mínimas por fono. Puede saltear fonos (una ese final que se aspira cuesta menos que una inicial) y líneas enteras que no están en la toma. Cada ese detectada queda con su palabra, y la consonante decide si es dura o suave. Si la letra no corresponde a la toma, se vuelve a la alineación por secuencia de antes.
- **Asfixia** (la voz sobrecomprimida): una respiración es un tramo sin voz (la autocorrelación no encuentra altura), de 120 a 900 ms, que termina justo donde arranca una frase y no venía cantando antes. Con la letra alineada se descartan las que caen dentro de una palabra (una "j", una "f"). Se mide su nivel contra el cuerpo de la voz y, por género, cuánto se tolera (Pop −14 dB, Trap −11, Acústico −16...). La sentencia la baja con ganancia de banda completa, como las eses, sin tocar el ataque de la frase y nunca más de 18 dB (borrarla suena a puerta de ruido). Además se mide cuánto se mueve el nivel cantado en ventanas de 250 ms (del 10% al 90%): menos de 6 dB es una voz que no respira. El compresor no lo puedo tocar, así que el informe sugiere menos ratio o compresión en paralelo.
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

- `CulpablePruebas`: letra, transcripción fonética, alineación con una toma sintética, detección de eses, asfixia (una toma natural y una comprimida), proyección y comisaría.
- `CulpableBanco`: una sesión simulada con Víctima, Testigos y Detective (sin DAW), que además guarda capturas de las tres ventanas.

## Pendiente (próximas versiones)

- ARA en la Víctima (v2): análisis instantáneo, reanálisis de lo editado y sentencias que se mueven con la región.
- Separación más fina de eses duras, y probar la alineación de la letra con tomas reales.
- Delitos que faltan: palabras asesinadas, desaparición en el estribillo, fuego amigo, suplantación, falso testimonio, prueba en el celular, abuso de autoridad.
- Modos Patrulla, Reconstrucción de los hechos y Tablero de corcho.
- Calibrar con tomas y mezclas reales los perfiles por género y los umbrales del síntoma automático (3 dB en mono, 3 dB sobre 0 dBFS, 40% de la voz) y de la asfixia (respiraciones por género, 6 dB de dinámica).

## Licencia de JUCE

JUCE se usa bajo AGPLv3 o licencia comercial. Para vender Culpable hace falta una licencia comercial de JUCE (la Starter es gratis por debajo de cierto nivel de facturación).
