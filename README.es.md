# God of War Collection para Nintendo Switch 2

Juega **God of War I y II** de forma nativa en una Switch 2 con kaiHEN usando tu propia copia de la colección de PlayStation Vita.

> [!TIP]
> **[Abre la última versión](https://github.com/Hope-Goblin/GowCollectionNx2/releases/latest)** y descarga **`GowCollectionNx2-1.6-SD.zip`** en **Assets**.
> El ZIP incluye los dos lanzadores y sus archivos. **No tienes que compilar nada.** Solo necesitas una copia descifrada de la colección de PS Vita para ambos juegos.

*[In English](README.md)*

## Tutorial

Si ya juegas en esta tarjeta, [haz una copia de seguridad de tus partidas](#actualizar) antes de actualizar.

1. **Extrae el ZIP en la raíz de tu tarjeta SD con formato exFAT** y al menos **4 GB libres**. Combina las carpetas si el sistema te lo pide. Debes ver `/switch/` y `/gow-game/` al mismo nivel.
2. **Copia la carpeta `PCSA00126` completa, ya extraída y descifrada, dentro de `/gow-game/`.** Usa tu propia copia de God of War Collection para PS Vita, versión **1.00** de Estados Unidos. Comprueba que exista `/gow-game/PCSA00126/System.psarc`.
3. **Mantén presionado R** mientras inicias un juego instalado para abrir el Homebrew Menu. Elige **God of War I** o **God of War II** y selecciona **Jugar**.

### ¿Dónde va cada cosa?

| Carpeta de la tarjeta SD | Contenido |
| --- | --- |
| `/gow-game/` | **Tu copia de PS Vita.** Coloca `PCSA00126` junto a `GAME FILES GO HERE.txt` y déjala en la tarjeta. Ambos juegos leen los datos directamente de esa carpeta. |
| `/switch/` | **Los archivos del port.** Deja `GodOfWar1.nro`, `GodOfWar2.nro` y `gow-nx-sw2/` tal como quedaron al extraer el ZIP. |

Si un ZIP anterior dejó una nota en `gow1/` o `gow2/`, puedes ignorarla. Solo necesitas una copia de `PCSA00126`.

| ![God of War](docs/menu1.jpg) | ![God of War II](docs/menu2.jpg) |
|---|---|

[Requisitos del juego](#qué-juego-necesitas) · [Carpeta del juego](#preparar-la-carpeta-del-juego-por-tu-cuenta) · [Actualizar](#actualizar) · [Solución de problemas](#algo-salió-mal) · [Preguntas](#preguntas) · [Gracias](#gracias)

## Qué incluye

- Los dos juegos, cada uno con su ícono y su pantalla de inicio, en inglés, español y francés.
- Hasta 60 cuadros por segundo, con resolución automática (de 720 a 1440 líneas) o fija en 1080p, 1440p o 4K.
- Los shaders se preparan antes de empezar, así que no hay que compilar nada mientras juegas.
- Indicaciones en pantalla con los botones de la Switch y trofeos.
- Barras de vida de los enemigos, remates automáticos, suavizado de bordes y contador de FPS opcionales.
- Aviso de versiones nuevas, desactivado de forma predeterminada.

## Qué juego necesitas

Necesitas tu propia copia de la colección, ya extraída y descifrada (unos 3 GB). La misma carpeta sirve para los dos juegos.

| | Versión compatible |
|---|---|
| Juego | God of War Collection |
| Consola | PlayStation Vita |
| Región | Estados Unidos |
| Title ID | `PCSA00126` |
| Versión | 1.00 |
| Content ID | `UP9000-PCSA00126_00-GOWCUS030100SHIP` |

Las versiones de Vita de otras regiones, la colección de PS3 y los originales de PS2 son incompatibles. Los juegos no pueden abrir directamente archivos `.pkg`, `.vpk` ni `.iso`. Este proyecto no proporciona herramientas ni claves para descifrar juegos.

## Preparar la carpeta del juego por tu cuenta

Comprueba que tu copia incluya estos archivos y carpetas. Conserva también el resto del contenido.

```
gow-game/
  PCSA00126/
    System.psarc
    exec/gow1_psp2_SCEA.psarc
    exec/gow2_psp2_SCEA.psarc
    exec/_movies/
    sce_sys/
```

- Copia la carpeta completa y **no extraigas los archivos `.psarc`**. Los juegos los abren directamente.
- La carpeta ya debe estar descifrada. Para comprobarlo en Windows, pon tu propia ruta en este comando de PowerShell:

  ```powershell
  -join [char[]][IO.File]::ReadAllBytes("C:\ruta\a\PCSA00126\System.psarc")[0..3]
  ```

  Debe mostrar `PSAR`. Cualquier otro resultado significa que la copia sigue cifrada o está dañada, y no funcionará.
- **No borres `PCSA00126` de la tarjeta SD**, aunque los juegos ya funcionen. La leen cada vez que juegas. Cuando compruebes que la tarjeta funciona, puedes borrar el duplicado del PC, pero conserva una copia de seguridad del juego en algún lugar.

## Actualizar

1. Haz una copia de seguridad de las dos carpetas de partidas guardadas de la tarjeta SD, `/switch/gow-nx-sw2/gow1/data/` y `/switch/gow-nx-sw2/gow2/data/`.
2. Extrae el archivo **`-SD.zip`** de la [última versión](https://github.com/Hope-Goblin/GowCollectionNx2/releases/latest) en la raíz de la tarjeta. Combina las carpetas y reemplaza los archivos que tengan el mismo nombre. Conserva la carpeta del juego y tus partidas en su ubicación actual.

Para cambiar de tarjeta, repite el [tutorial](#tutorial) y restaura las dos carpetas de partidas guardadas en las mismas rutas.

Activa **Buscar versiones nuevas** en las opciones de la pantalla de inicio para consultar GitHub cada vez que abras el juego. Solo verás un aviso. Tú decides cuándo descargar e instalar las actualizaciones.

## ¿Algo salió mal?

| Qué ves | Qué hacer |
|---|---|
| Los juegos no aparecen en el Homebrew Menu | Comprueba que `GodOfWar1.nro` y `GodOfWar2.nro` estén directamente dentro de `/switch/`. |
| El programa no encuentra tu copia | Revisa la [versión del juego](#qué-juego-necesitas) y la ruta `/gow-game/PCSA00126/System.psarc`. Si hay dos carpetas `PCSA00126` una dentro de la otra, sube la de adentro un nivel. |
| **Esta copia del juego está cifrada** | Pon una copia descifrada de `PCSA00126` en lugar de la que está en `/gow-game/`. El mismo mensaje aparece si el archivo del juego está dañado. |
| **Falta memoria** | Mantén presionado **R** al iniciar un juego instalado. Abrir el Homebrew Menu desde el álbum deja muy poca memoria. |
| **Faltan tus archivos del juego**, **El archivo del juego está dañado** o **Vuelve a crear tu archivo del juego** | [Haz una copia de seguridad de tus partidas](#actualizar) y vuelve a extraer el ZIP completo. Incluye `game.bin`, `shaders.pak`, `hlevars.txt` y `data/` para ambos juegos. Puedes omitir el paso de crear los archivos en el PC que menciona el mensaje de error. |
| **kaiHEN no pudo cargar el juego** | Actualiza kaiHEN, reinicia la consola e inténtalo de nuevo. |
| El juego se traba o se cierra | Abre un issue con los archivos `log.txt` y `boot.txt` de `/switch/gow-nx-sw2/gow1/` o `/switch/gow-nx-sw2/gow2/`. |

Por favor, nunca adjuntes archivos del juego a un issue. Esto incluye `game.bin`, `shaders.pak` y el contenido de `PCSA00126`.

## Preguntas

**¿Necesito compilar algo o preparar archivos ELF por separado?**

No. El mismo ZIP sirve para instalar por primera vez y para actualizar. Solo tienes que añadir tu propia carpeta `PCSA00126` ya descifrada.

**¿Qué puedo compartir?**

Comparte la [página de descargas](https://github.com/Hope-Goblin/GowCollectionNx2/releases/latest). Conserva en privado tus archivos del juego y tus partidas.

**¿Dónde están mis partidas guardadas?**

Cada juego tiene su propia carpeta `data`. En [Actualizar](#actualizar) encontrarás ambas rutas y cómo hacer una copia de seguridad.

**¿Dónde escriben datos los juegos?**

Los juegos escriben dentro de `/switch/gow-nx-sw2/` en la tarjeta SD. Como con cualquier aplicación homebrew, los usas bajo tu propia responsabilidad.

**¿Puedo donar?**

Gracias, pero no hace falta. Cada vez que abres un juego, te propone algo amable que hacer en su lugar. Hay treinta ideas.

## Para curiosos (en inglés)

- [Cómo funcionan el código y los shaders de la Vita en la Switch 2](docs/HOW-IT-WORKS.md)
- [Compilación opcional y personalización de la pantalla de inicio](docs/BUILDING.md)
- [Qué cambió en cada versión](CHANGELOG.md)

## Gracias

- **Guto Recomp**, por el primer port para Switch ([gow-collection-nx](https://github.com/gerisson1996/gow-collection-nx)) y el renderizador del que partió este.
- **luisxl15**, por el runtime vitaRT y los ports de [PC](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION) y [Android](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION-ANDROID-PORT).
- **sp00nznet** y **soyjxck**, por [vitarecomp](https://github.com/soyjxck/vitarecomp).
- **ouncebrew**, **fincs**, **devkitPro** y los desarrolladores de kaiHEN, por todo lo que hace posible un programa de Switch 2.

Port para Switch 2 de **Hope Goblin**. El código de este repositorio tiene [licencia MIT](LICENSE). El [software de terceros](THIRD_PARTY_NOTICES.md) tiene sus propias condiciones.

*God of War es obra de Santa Monica Studio, y la HD Collection de Bluepoint Games y Sanzaru Games. Los nombres pertenecen a
Sony Interactive Entertainment. Este es un proyecto de fans sin relación con ninguno de ellos.*
