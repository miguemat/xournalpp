# Xournal++ Aula: rama `aula-ciencias`

Versión de Xournal++ pensada para docentes de ciencias. Se basa en la rama `master` de
[xournalpp/xournalpp](https://github.com/xournalpp/xournalpp) del 14/12/2026 y mantiene su licencia (GNU GPL v2 o posterior).

## Qué cambia respecto a Xournal++

### 1. Correcciones de errores

| Error | Qué pasaba | Arreglo |
|---|---|---|
| Comprobación de tipo de archivo `.xopp` invertida | Se rechazaba un archivo con el tipo correcto y se aceptaba cualquier otro | Se compara ignorando espacios y saltos de línea |
| Detección del formato de imágenes | Siempre se leían los mismos primeros 4 KB | Se lee el archivo por bloques. Una imagen dañada ya no cierra la versión de depuración |
| Pegado desde el portapapeles | Valores inválidos de herramienta o terminación de trazo se guardaban y luego se leían fuera de rango | Se rechazan al leerlos |

### 2. OCR en vivo (escritura a mano → texto)

Mientras escribes con el lápiz, cada línea se convierte en texto digital después de una pausa breve. Usa la fuente,
el tamaño y el color que elijas por defecto.

- **F7**: activa o desactiva el OCR en vivo. También está en *Herramientas → OCR en vivo* y como botón opcional de la barra.
- **Ctrl+Mayús+K**: convierte la línea actual sin esperar la pausa.
- **Ctrl+Z**: deshace la conversión y recupera tu escritura a mano.
- **Dibujos**: lo que sea más alto que una línea de texto se considera un dibujo y no se toca. El límite se ajusta en la configuración.
- **Herramientas excluidas**: solo se convierte lo que escribes con el lápiz normal. No se convierte lo hecho con el resaltador ni con las herramientas de formas.

*Herramientas → Configuración de OCR en vivo…* permite elegir:

- fuente y tamaño, o "tamaño automático (según mi letra)";
- color: el del lápiz o uno fijo;
- pausa antes de convertir y altura máxima de una línea;
- idioma de la escritura y motor de reconocimiento.

#### En Windows

El motor *Reconocimiento de escritura de Windows (integrado)* usa el reconocedor que ya trae Windows 10/11, sin
internet. Hay que tener instalado el reconocimiento de escritura del idioma:

*Configuración → Hora e idioma → Idioma y región → Español → Opciones de idioma → Escritura a mano*.

Xournal++ lo usa a través de `share/xournalpp/resources/ocr/windows-ink-recognizer.ps1`, que se queda abierto para
responder rápido.

> **Pendiente de probar en Windows.** No pude ejecutar este ayudante en Windows. Si aparece un error al escribir la
> primera línea, el mensaje explica qué falló. Mientras tanto se puede usar el motor "Programa externo".

#### Otros motores (Linux, macOS o cualquier programa)

Con el motor *Programa externo*, Xournal++ envía los trazos al programa que indiques, por su entrada estándar:

```
XOURNALPP-INK 1
LANGUAGE es-ES
STROKES 2
POINTS 3
10.5 20.25
...
END
```

Las coordenadas están en puntos tipográficos (1/72 de pulgada). El programa responde con una línea, `OK <texto>` o
`ERR <mensaje>`. Si marcas *Mantener el programa abierto*, el mismo proceso responde una petición tras otra.
Así se puede conectar, por ejemplo, el modelo libre de [Xournal++ HTR](https://github.com/PellelNitram/xournalpp_htr).

La configuración se guarda aparte, en `ocrlive.ini` dentro de la carpeta de configuración de Xournal++.

### 3. Cursor "mano con lápiz"

Es un dibujo original de una mano que sostiene un lápiz:

- la **punta del lápiz** es el punto exacto donde empieza la tinta;
- la punta toma el **color de la herramienta** activa;
- se ve también al mover el ratón sin escribir, lo que sirve para clases grabadas.

Para activarlo: *Editar → Preferencias → Vista → Icono del cursor para el lápiz → Mano con lápiz (mano derecha /
mano izquierda)*.

## Cómo generar el instalador de Windows

1. En GitHub, haz un *fork* de `xournalpp/xournalpp` con tu cuenta.
2. Sube esta rama a tu fork. Con el archivo `xournalpp-aula.bundle`:
   ```
   git clone https://github.com/TU_USUARIO/xournalpp.git
   cd xournalpp
   git fetch ../xournalpp-aula.bundle aula-ciencias:aula-ciencias
   git push origin aula-ciencias
   ```
   El bundle contiene solo los commits nuevos y parte del commit `8196d3e` del proyecto original, que ya está en
   tu fork. Otra opción es aplicar los parches: `git checkout -b aula-ciencias 8196d3e && git am parches/*.patch`.
3. En tu fork, abre la pestaña **Actions** y activa los flujos de trabajo si GitHub lo pide.
4. El flujo **"Windows installer (Aula)"** se ejecuta solo con cada `push` a `aula-ciencias`. También se puede
   lanzar con *Run workflow*.
5. Cuando termine (puede tardar alrededor de media hora), descarga desde la ejecución el instalador `xournalpp-…-aula-windows-setup-x86_64.exe`
   o la versión portable.

## Para desarrolladores

- Código nuevo: `src/core/control/ocr/`, `src/core/gui/dialog/OcrLiveDialog.*`, `resources/ocr/`, y el cursor en
  `src/core/gui/XournalppCursor.cpp`.
- `Control::addStrokeFinishedListener()` avisa cuando un trazo termina de añadirse a la página. Lo usa OCR en vivo
  y sirve para otras funciones.
- Tests: `test/unit_tests/control/OcrLiveTest.cpp` y nuevas pruebas en `LoadHandlerTest.cpp` y `ObjectIOStreamTest.cpp`.
  En Linux pasan 145 de 145 con AddressSanitizer y UBSan.
