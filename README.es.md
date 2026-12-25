# God of War Collection para Nintendo Switch 2

¡Bienvenido! Este proyecto te permite jugar **God of War I y II** de forma nativa en una Nintendo Switch 2 con kaiHEN, usando tu
propia copia de la colección de PlayStation Vita. No es un emulador: el código de los juegos se convierte para correr directamente en la Switch 2.

No necesitas saber programar. Descarga el port, arrastra la carpeta de tu juego sobre un archivo, espera y copia el resultado a la tarjeta SD.

*[In English](README.md)*

| ![God of War](docs/menu1.jpg) | ![God of War II](docs/menu2.jpg) |
|---|---|

**En esta página:** [Qué juego necesitas](#qué-juego-necesitas) · [Tutorial](#tutorial) · [¿Algo salió mal?](#algo-salió-mal) · [Preguntas](#preguntas) · [Gracias](#gracias)

## Qué incluye

- Los dos juegos, cada uno con su ícono y su pantalla de inicio, en inglés, español y francés.
- Hasta 60 cuadros por segundo, con resolución automática (de 720 a 1440 líneas) o fija en 1080p, 1440p o 4K.
- Los shaders se preparan antes de empezar, así que no hay que compilar nada mientras juegas.
- Los botones de la Switch en las indicaciones en pantalla, y trofeos.
- Extras opcionales: vida de los enemigos, remates automáticos, suavizado de bordes y contador de FPS.
- Aviso opcional de versiones nuevas, apagado hasta que lo actives.

## Qué juego necesitas

Un solo juego te da God of War I y II:

| | La versión que funciona |
|---|---|
| **Juego** | God of War Collection |
| **Consola** | PlayStation **Vita** |
| **Región** | Estados Unidos |
| **Title ID** | **`PCSA00126`** |
| **Versión** | **1.00** |
| **Content ID** | `UP9000-PCSA00126_00-GOWCUS030100SHIP` |

**Otras versiones no funcionan.** Eso incluye las copias de Vita de otras regiones, la colección de PS3 y los originales de PS2. El
port está hecho para los programas exactos de esta versión, así que al compilar se revisan los tuyos y se detiene si son distintos.

### ¿En qué formato?

| Tienes | ¿Sirve? | Qué hacer |
|---|---|---|
| **La carpeta descifrada `PCSA00126` y sus programas en `.elf`** | **Sí** | Pon las dos en una misma carpeta, como en el [Paso 2](#paso-2-prepara-la-carpeta-de-tu-juego) |
| La carpeta del juego con los programas todavía en `.self` y `.suprx` | Aún no | Primero hay que descifrar los programas a `.elf` |
| Un archivo `.pkg` o `.vpk`, o una copia cifrada | No | Primero hay que extraerla y descifrarla |
| Una imagen de disco (`.iso`) | No | Es la versión de PS2 o de PS3, con otros programas |

En la tarjeta SD el juego se queda como carpeta: `gow-game/PCSA00126`.

> **El juego no está incluido.** Necesitas tu propia copia, ya descifrada. Un archivo `.pkg` no sirve tal como viene. Este proyecto
> no tiene herramientas ni claves para descifrarlo, y no podemos ayudarte con ese paso ni a conseguir el juego.

## Cómo se divide

| | Qué es | De dónde sale |
|---|---|---|
| **El port** | `GodOfWar1.nro` y `GodOfWar2.nro` | Se descarga aquí. No tiene nada del juego. |
| **Tus archivos del juego** | El código y los shaders de los juegos, convertidos para la Switch 2 | Los creas en tu PC, con tu propia copia. |

Tus archivos del juego se crean **una sola vez**. Después, actualizar el port normalmente es reemplazar dos archivos pequeños.

## Tutorial

### Antes de empezar

- [ ] Una Nintendo Switch 2 que ya tenga **kaiHEN** y su Homebrew Menu funcionando
- [ ] Al menos un juego instalado en ella (con él vas a abrir el Homebrew Menu)
- [ ] Una tarjeta SD con 4 GB libres
- [ ] Tu juego, como se describe [arriba](#qué-juego-necesitas)
- [ ] Una PC con Windows o Linux y procesador Intel o AMD, 25 GB libres y conexión a internet

Aparta una o dos horas para la primera vez. Casi todo es esperar.

### Paso 1: Descarga el port

Entra a [**Releases**](https://github.com/Hope-Goblin/GowCollectionNx2/releases), descarga el zip `GowCollectionNx2` de la versión más nueva, el que no dice "update", y extráelo.

*¿Todavía no hay ninguna versión ahí? Puedes compilar el port tú mismo con este código: [docs/BUILDING.md](docs/BUILDING.md) (en inglés).*

### Paso 2: Prepara la carpeta de tu juego

Crea una carpeta llamada `mi-juego`, con dos carpetas adentro:

```
mi-juego/
├── PCSA00126/                      la carpeta completa del juego, descifrada
│   ├── exec/
│   │   ├── gow1_psp2_SCEA.psarc
│   │   ├── gow2_psp2_SCEA.psarc
│   │   └── _movies/
│   ├── sce_sys/
│   │   ├── param.sfo
│   │   └── trophy/
│   └── System.psarc
└── elf/                            los programas del juego, descifrados a ELF
    ├── gow1.elf
    ├── gow2.elf
    ├── libc.elf
    └── libfios2.elf
```

Los nombres tienen que ser exactamente esos, incluidas las mayúsculas.

### Paso 3: Instala Docker

Docker descarga y ejecuta por ti las herramientas de conversión, así que no hay que configurar nada más.

- **Windows:** instala [Docker Desktop](https://www.docker.com/products/docker-desktop/), reinicia si te lo pide y ábrelo. Déjalo abierto.
- **Linux:** instala [Docker Engine](https://docs.docker.com/engine/install/).

### Paso 4: Crea tus archivos del juego

- **Windows:** arrastra tu carpeta `mi-juego` sobre **`make-game-files.bat`**.
- **Linux:** ejecuta `./make-game-files.sh /ruta/a/mi-juego`

Primero prepara sus herramientas, algo que solo pasa una vez. Luego revisa que tu juego sea la versión correcta y se detiene
de inmediato si no lo es. Si se interrumpe, haz lo mismo otra vez: conserva los pasos que ya había terminado.

### Paso 5: Copia todo a la tarjeta SD

Copia **todo lo que hay dentro de la carpeta `dist`** a la raíz de la tarjeta SD. Si Windows pregunta si quieres combinar o reemplazar, di que sí. La tarjeta debería quedar así:

```
Tarjeta SD/
├── gow-game/
│   └── PCSA00126/                  tu juego, tal como está
└── switch/
    ├── GodOfWar1.nro
    ├── GodOfWar2.nro
    └── gow-nx-sw2/                 creado a partir de tu juego
        ├── gow1/                   game.bin, shaders.pak...
        └── gow2/
```

### Paso 6: Juega

1. Pon la tarjeta SD en la consola e inicia kaiHEN como siempre.
2. **Mantén R mientras inicias un juego instalado**, hasta que se abra el Homebrew Menu.
3. Elige **God of War I** o **God of War II**.
4. Ajusta las opciones, elige **Jugar** ¡y a disfrutar!

No abras el Homebrew Menu desde el álbum. Sirve para programas pequeños, pero deja muy poca memoria para estos juegos.

## Más adelante, en una tarjeta SD limpia

Tus archivos del juego se crean una sola vez. Guarda una copia de toda la carpeta `dist` en otro disco: para instalar de nuevo, en
esta tarjeta o en otra, copia lo que hay dentro a la raíz de la tarjeta y juega. Sin herramientas en el PC y sin compilar nada.

Antes de borrar una tarjeta, copia `switch/gow-nx-sw2/gow1/data` y `gow2/data`. Ahí están tus partidas guardadas.

## Actualizar

1. Descarga `GowCollectionNx2-<versión>-update.zip` de [Releases](https://github.com/Hope-Goblin/GowCollectionNx2/releases).
2. Copia lo que tiene adentro a la raíz de la tarjeta SD y reemplaza los archivos anteriores.

Eso es todo, a menos que el juego diga **Vuelve a crear tu archivo del juego**. En ese caso, descarga la versión completa y repite los pasos 4 y 5.

Para enterarte de las versiones nuevas, activa **Buscar versiones nuevas** en las opciones de la pantalla de inicio. Le pregunta a
GitHub una vez en cada inicio y solo muestra un aviso. Nunca descarga ni instala nada.

## ¿Algo salió mal?

| Qué ves | Qué hacer |
|---|---|
| `missing: ...` | Ese archivo no está donde se espera. Compara tu carpeta con el [Paso 2](#paso-2-prepara-la-carpeta-de-tu-juego). |
| `another version of the game` | Tu copia no es la de [Qué juego necesitas](#qué-juego-necesitas). |
| Docker Desktop is not running | Abre Docker Desktop, espera a que diga que está funcionando e inténtalo de nuevo. |
| `permission denied` de Docker en Linux | Agrega tu usuario al grupo `docker`, cierra la sesión y vuelve a entrar. |
| `is not reachable` | Falló una de las descargas. Revisa tu conexión e inténtalo de nuevo. |
| **Falta memoria** en la consola | Abriste el Homebrew Menu desde el álbum. Mantén R al iniciar un juego instalado. |
| **Faltan archivos del juego** o **El archivo del juego está dañado** | Copia otra vez todo lo que hay dentro de `dist` a la raíz de la tarjeta SD. |
| **Vuelve a crear tu archivo del juego** | Tus archivos se crearon para otra versión. Repite los pasos 4 y 5 con la descarga nueva. |
| **kaiHEN no pudo cargar el juego** | Actualiza kaiHEN, reinicia la consola e inténtalo de nuevo. |
| El juego se traba o se cierra | Abre un issue y adjunta `log.txt` y `boot.txt`, que están en `switch/gow-nx-sw2/gow1` (o `gow2`) en la tarjeta SD. |

Por favor, nunca adjuntes archivos del juego. Eso incluye `game.bin` y `shaders.pak`.

## Preguntas

**¿Qué puedo compartir?**
El port: los dos archivos `.nro` no tienen nada del juego. Nunca compartas `game.bin`, `shaders.pak` ni la carpeta `PCSA00126`. Son tu copia del juego.

**¿Por qué la Switch no crea los archivos del juego sola?**
Convertir los juegos significa compilar unos 30 MB de código y miles de shaders, con herramientas que necesitan una PC. Solo hay que hacerlo una vez.

**¿Dónde están mis partidas?**
En `switch/gow-nx-sw2/gow1/data` y `gow2/data`, en la tarjeta SD. Actualizar no las toca, pero un respaldo nunca está de más.

**¿Es seguro para mi consola?**
Cada versión se revisa antes de publicarse, y la revisión falla si encuentra algo capaz de escribir en el almacenamiento interno de la
consola. Los juegos solo escriben dentro de `switch/gow-nx-sw2` en la tarjeta SD. Como todo homebrew, lo usas bajo tu propio riesgo.

**¿Puedo donar?**
Gracias, pero no hace falta. Cada vez que abres un juego, te propone algo amable que hacer en su lugar. Hay treinta ideas.

## Para curiosos (en inglés)

- [Cómo funciona](docs/HOW-IT-WORKS.md): del código y los shaders de la Vita a la Switch 2.
- [Compilarlo tú mismo](docs/BUILDING.md): el port desde el código, cada paso por separado y cómo cambiar la pantalla de inicio.
- [Qué cambió en cada versión](CHANGELOG.md)

## Gracias

- **Guto Recomp**, por el primer port para Switch ([gow-collection-nx](https://github.com/gerisson1996/gow-collection-nx)) y el renderizador del que partió este.
- **luisxl15**, por el runtime vitaRT y los ports de [PC](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION) y [Android](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION-ANDROID-PORT).
- **sp00nznet** y **soyjxck**, por [vitarecomp](https://github.com/soyjxck/vitarecomp).
- **ouncebrew**, **fincs**, **devkitPro** y los desarrolladores de kaiHEN, por todo lo que hace posible un programa de Switch 2.

Port para Switch 2 de **Hope Goblin**. El código de este repositorio tiene [licencia MIT](LICENSE); lo que descarga tiene sus propios términos: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

*God of War es obra de Santa Monica Studio, y la HD Collection de Bluepoint Games y Sanzaru Games. Los nombres pertenecen a
Sony Interactive Entertainment. Este es un proyecto de fans sin relación con ninguno de ellos.*
