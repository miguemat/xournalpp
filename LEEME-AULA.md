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
- **cuándo convertir cada línea**: *tras una pausa* (1,5 s por defecto), *al empezar a escribir en otra línea*
  o *solo al pulsar Ctrl+Mayús+K*;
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

#### Cómo se agrupan los trazos

Los trazos que siguen en la misma línea se juntan y se reconocen juntos. Para decidirlo se usa una altura de línea de
al menos 20 puntos, aunque la palabra empiece con un punto, una tilde o un trazo corto; así una palabra no se parte
en letras sueltas. Un punto aislado (menos de 6 puntos de ancho y de alto) no se convierte.

### 4. Imán de puntos (unir líneas sin huecos)

Con las herramientas de **línea recta, flecha, rectángulo y sistema de coordenadas**, si empiezas o terminas cerca de
otro trazo de la misma capa, el punto se pega a él:

1. primero a los **extremos** de las líneas y a las **esquinas** de las figuras (rectángulos, triángulos, flechas);
2. si no hay ninguno cerca, a la **línea** misma, por ejemplo para empezar un segmento justo sobre una
   circunferencia o en medio de otro segmento.

El radio de atracción es de 12 píxeles de pantalla, igual con cualquier zoom. Más lejos no se fuerza nada.

- Se activa o desactiva en *Editar → Imán de puntos (unir extremos de líneas)*, junto a *Acople de giro* y
  *Acople de retícula*.
- **Mantén Alt** mientras dibujas para soltar el imán en ese trazo.
- El imán tiene prioridad sobre la retícula y el giro. Cuando no está pegado, la retícula y el giro funcionan como siempre.
- Los ajustes se guardan en `endpoint-snapping.ini` (`radiusPx` de 4 a 40, `snapToLines` para la atracción a líneas).

### 3. Cursor "mano con lápiz"

Hay tres manos, todas basadas en el dibujo del autor de esta versión (`resources/cursors/`):

| Herramienta | Mano | Color |
|---|---|---|
| Lápiz y puntero láser | Mano con rotulador (`mano-rotulador.svg`) | Punta y, si se activa, cuerpo del color de la herramienta |
| Resaltador | Mano con resaltador de punta biselada (`mano-resaltador.svg`) | Punta y cuerpo del color del resaltador |
| Borrador | Mano sujetando una goma blanca (`mano-borrador.svg`), dibujo del autor con el mismo encuadre que la del rotulador | Colores fijos. El punto de borrado es el borde exterior de la goma; encima se dibuja el cuadrado del área que se borra, como en el cursor clásico |

**Dónde se elige.** En el mismo lugar que el resto de cursores de Xournal++:
*Editar → Preferencias → Ver → Cursor → Icono del cursor para el lápiz → Mano con lápiz (mano derecha / mano izquierda)*.
Junto a esa lista, el botón **Personalizar mano…** abre la configuración de la mano. La misma ventana también está en
*Herramientas → Cursor de mano…*.

**Cuándo se ve.** Por defecto, la mano aparece **solo al escribir**, es decir, con el lápiz apoyado o el botón del
ratón presionado. El resto del tiempo se ve el cursor normal de Xournal++, igual que con "Punto pequeño". Si se
desmarca la casilla, la mano también se ve al mover el lápiz o el ratón sin escribir.

**Resaltar posición del cursor.** Si esta opción de Preferencias está activada, el círculo se dibuja alrededor de la
punta, con el radio y los colores elegidos.

**Otras opciones de *Personalizar mano…*:**
- **Imagen de la mano con lápiz**: la de por defecto o una propia en **SVG, PNG o JPG**.
- **Vista previa**: muestra la mano con una línea de tinta; **haz clic sobre la punta** para marcar dónde sale la tinta.
- **Casillas**: mostrar la mano solo al escribir, usar mano también para el resaltador y para el borrador, y pintar
  el cuerpo del lápiz con el color de la herramienta.
- **Ancho del cursor** (48–256 píxeles) y un color para probar la vista previa.

La mano izquierda se genera como espejo automático de la derecha.

#### Cómo preparar tu propia mano en SVG

Con Inkscape u otro editor, añade estas marcas a tu dibujo:

| Marca | Efecto |
|---|---|
| `class="punta"` | se pinta con el color de la herramienta |
| `class="punta-oscura"` | se pinta con un tono más oscuro de ese color |
| `class="cuerpo"` | se pinta con el color de la herramienta si la opción está activada |
| `class="cuerpo-oscuro"` | igual que `cuerpo`, pero más oscuro |
| `id="hotspot"` | un círculo pequeño e invisible en la punta: su centro es el punto donde sale la tinta |

Si el SVG no tiene `id="hotspot"`, o si subes un PNG o JPG, basta con hacer clic sobre la punta en la vista previa.
Una imagen PNG o JPG no tiene piezas separadas, así que no se puede colorear el lápiz entero: en su lugar se dibuja
un pequeño punto del color de la herramienta en la punta.

La configuración se guarda en `cursor-mano.ini`, dentro de la carpeta de configuración de Xournal++.

> El cursor se entrega siempre cuadrado. GTK 3 en Windows centra los cursores no cuadrados sin mover su punto activo,
> lo que desplazaba la tinta respecto de la punta; al ser cuadrado, la punta queda exacta. Si en tu equipo la mano se
> ve recortada o pequeña, ajusta el ancho en el diálogo.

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

- Código nuevo: `src/core/control/ocr/`, `src/core/gui/dialog/OcrLiveDialog.*`, `resources/ocr/`; el cursor en
  `src/core/gui/handcursor/`, `src/core/gui/dialog/HandCursorDialog.*`, `resources/cursors/` y
  `src/core/gui/XournalppCursor.cpp`; el imán en `src/core/control/tools/EndpointSnapping.*` y
  `BaseShapeHandler.cpp`.
- `Control::addStrokeFinishedListener()` avisa cuando un trazo termina de añadirse a la página. Lo usa OCR en vivo
  y sirve para otras funciones.
- Tests: `test/unit_tests/control/OcrLiveTest.cpp`, `EndpointSnappingTest.cpp`,
  `test/unit_tests/gui/HandCursorTest.cpp` y nuevas pruebas en `LoadHandlerTest.cpp` y `ObjectIOStreamTest.cpp`.
  En Linux pasan 159 de 159 con AddressSanitizer y UBSan.
