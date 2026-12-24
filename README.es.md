# God of War Collection para Nintendo Switch 2

Un port nativo de God of War I y II (la HD Collection de PlayStation Vita, `PCSA00126`) para Nintendo Switch 2, como
homebrew con kaiHEN. El código de los juegos corre como un programa de la consola, no en un emulador, y lo dibuja la GPU de la Switch 2 a hasta 60 cuadros por segundo.

*[In English](README.md)*

**Aquí no hay nada del juego.** Este repositorio tiene el código y las imágenes propias del port, y parches para los
proyectos en los que se apoya. Lo compilas con tu propia copia del juego, y el resultado es solo para ti: contiene el juego, así que no se debe compartir.

## Compilar

Necesitas Docker, unos 25 GB de disco y los archivos que indica [docs/BUILDING.md](docs/BUILDING.md) (en inglés).

```
./build.sh /ruta/a/tu/juego
```

Copia lo que queda en `dist/` a la raíz de la tarjeta SD. En la consola, abre el Homebrew Menu **manteniendo R al iniciar un
juego instalado** (desde el álbum no hay memoria suficiente) y elige God of War I o II.

## Donaciones

No pide. En su lugar, cada vez que abre propone algo mejor que hacer con esas ganas de ayudar, de una lista de treinta.

Port para Switch 2 de **HopeGobling**, sobre el trabajo de Guto Recomp, luisxl15, sp00nznet, soyjxck, ouncebrew, fincs y
devkitPro. Las licencias están en [LICENSE](LICENSE) y [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
