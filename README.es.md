# God of War Collection para Nintendo Switch 2

¡Bienvenido! Este proyecto te permite jugar **God of War I y II** de forma nativa en una Nintendo Switch 2 con kaiHEN, a partir
de tu propia copia de la colección de PlayStation Vita. No es un emulador: el código de los juegos se convierte en un programa para la Switch 2.

No necesitas saber programar. Prepara tu juego, ejecuta un comando, espera y copia el resultado a la tarjeta SD.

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

> **El juego no está incluido.** Necesitas tu propia copia, ya descifrada. Un archivo `.pkg` no sirve tal como viene. Este proyecto
> no tiene herramientas ni claves para descifrarlo, y no podemos ayudarte con ese paso ni a conseguir el juego.

## Tutorial

### Antes de empezar

- [ ] Una Nintendo Switch 2 que ya tenga **kaiHEN** y su Homebrew Menu funcionando
- [ ] Al menos un juego instalado en ella (con él vas a abrir el Homebrew Menu)
- [ ] Una tarjeta SD con 4 GB libres
- [ ] Tu juego, como se describe [arriba](#qué-juego-necesitas)
- [ ] Una PC con Windows o Linux, 25 GB libres y conexión a internet

La primera vez tarda entre una hora y media y dos horas, pero casi todo es esperar.

### Paso 1: Prepara la carpeta de tu juego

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

### Paso 2: Instala Docker

Docker descarga y ejecuta por ti todas las herramientas, así que no hay que configurar nada más.

**En Windows**

1. Abre PowerShell como administrador, ejecuta `wsl --install` y reinicia la PC.
2. Instala [Docker Desktop](https://www.docker.com/products/docker-desktop/) y ábrelo.
3. En Docker Desktop, ve a **Settings → Resources → WSL integration** y activa **Ubuntu**.
4. Abre **Ubuntu** desde el menú Inicio. Ahí se escriben los comandos de los siguientes pasos.

**En Linux**, instala [Docker Engine](https://docs.docker.com/engine/install/) y usa tu terminal de siempre.

### Paso 3: Descarga este proyecto

```
cd ~
git clone https://github.com/hopegoblin-cr/GowCollectionNx2.git
cd GowCollectionNx2
```

### Paso 4: Revisa tu juego (unos segundos)

Así sabes si tienes la versión correcta antes de dedicarle tiempo. Cambia la ruta por la de tu carpeta. En Windows,
`C:\Users\tu\mi-juego` se escribe `/mnt/c/Users/tu/mi-juego`.

```
(cd "/mnt/c/Users/tu/mi-juego/elf" && sha256sum -c ~/GowCollectionNx2/tools/elf.sha256)
```

Deberías ver cuatro líneas que terminan en **OK** (o **La suma coincide**). Si alguna dice **FAILED** (o **La suma no coincide**), esa copia es de otra versión y no se puede usar.

### Paso 5: Compila

```
./build.sh "/mnt/c/Users/tu/mi-juego"
```

Ahora ve a hacer algo agradable. Cuando diga `Copy what is in dist/ to the root of the SD card`, ya está. Si se interrumpe,
ejecuta el mismo comando otra vez: conserva los pasos que ya había terminado.

### Paso 6: Copia todo a la tarjeta SD

Abre la carpeta `dist`. En Windows, este comando la abre por ti:

```
explorer.exe dist
```

Copia **todo lo que hay adentro** a la raíz de la tarjeta SD. Si Windows pregunta si quieres combinar o reemplazar, di que sí. La tarjeta debería quedar así:

```
Tarjeta SD/
└── switch/
    ├── GodOfWar1.nro
    ├── GodOfWar2.nro
    └── gow-nx-sw2/
```

### Paso 7: Juega

1. Pon la tarjeta SD en la consola e inicia kaiHEN como siempre.
2. **Mantén R mientras inicias un juego instalado**, hasta que se abra el Homebrew Menu.
3. Elige **God of War I** o **God of War II**.
4. Ajusta las opciones, elige **Jugar** ¡y a disfrutar!

No abras el Homebrew Menu desde el álbum. Sirve para programas pequeños, pero deja muy poca memoria para estos juegos.

## ¿Algo salió mal?

| Qué ves | Qué hacer |
|---|---|
| `missing: ...` al compilar | Ese archivo no está donde se espera. Compara tu carpeta con el [Paso 1](#paso-1-prepara-la-carpeta-de-tu-juego). |
| `another version of the game` | Tu copia no es la de [Qué juego necesitas](#qué-juego-necesitas). |
| `docker: command not found` | En Windows, abre Docker Desktop y revisa la integración con WSL del [Paso 2](#paso-2-instala-docker). |
| `permission denied` de Docker en Linux | Agrega tu usuario al grupo `docker`, cierra la sesión y vuelve a entrar. |
| `is not reachable` | Falló una de las descargas. Revisa tu conexión y ejecuta el comando otra vez. |
| **Falta memoria** en la consola | Abriste el Homebrew Menu desde el álbum. Mantén R al iniciar un juego instalado. |
| **Faltan archivos del juego** en la consola | Copia otra vez todo lo que hay dentro de `dist` a la raíz de la tarjeta SD. |
| El juego se traba o se cierra | Abre un issue y adjunta `log.txt` y `boot.txt`, que están en `switch/gow-nx-sw2/gow1` (o `gow2`) en la tarjeta SD. |

Por favor, nunca adjuntes archivos del juego ni los `.nro` compilados.

## Preguntas

**¿Puedo descargar los `.nro` ya listos?**
No. Contienen el código de los juegos, convertido para la Switch 2, así que no se pueden compartir. Por favor, tampoco compartas los tuyos.

**¿Cómo actualizo?**
Ejecuta `git pull` en la carpeta del proyecto, compila de nuevo y vuelve a copiar `dist` a la tarjeta SD.

**¿Dónde están mis partidas?**
En `switch/gow-nx-sw2/gow1/data` y `gow2/data`, en la tarjeta SD. Actualizar no las toca, pero un respaldo nunca está de más.

**¿Es seguro para mi consola?**
Cada compilación se revisa y se detiene si encuentra algo capaz de tocar el almacenamiento interno de la consola. Los juegos solo
escriben dentro de `switch/gow-nx-sw2` en la tarjeta SD. Como todo homebrew, lo usas bajo tu propio riesgo.

**¿Puedo donar?**
Gracias, pero no hace falta. Cada vez que abres un juego, te propone algo amable que hacer en su lugar. Hay treinta ideas.

## Para curiosos (en inglés)

- [Cómo funciona](docs/HOW-IT-WORKS.md): del código y los shaders de la Vita a la Switch 2.
- [La compilación en detalle](docs/BUILDING.md): cada paso por separado y cómo cambiar la pantalla de inicio.
- [Qué cambió en cada versión](CHANGELOG.md)

## Gracias

- **Guto Recomp**, por el primer port para Switch ([gow-collection-nx](https://github.com/gerisson1996/gow-collection-nx)) y el renderizador del que partió este.
- **luisxl15**, por el runtime vitaRT y los ports de [PC](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION) y [Android](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION-ANDROID-PORT).
- **sp00nznet** y **soyjxck**, por [vitarecomp](https://github.com/soyjxck/vitarecomp).
- **ouncebrew**, **fincs**, **devkitPro** y los desarrolladores de kaiHEN, por todo lo que hace posible un programa de Switch 2.

Port para Switch 2 de **Hope Goblin**. El código de este repositorio tiene [licencia MIT](LICENSE); lo que descarga tiene sus propios términos: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

*God of War es obra de Santa Monica Studio, y la HD Collection de Bluepoint Games y Sanzaru Games. Los nombres pertenecen a
Sony Interactive Entertainment. Este es un proyecto de fans sin relación con ninguno de ellos.*
