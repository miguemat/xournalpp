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
| Deshacer "Nueva página" | Después de deshacerla, el programa seguía en la página borrada ("Página 2 de 2" con una sola página), la vista quedaba vacía y las acciones sobre la página no hacían nada | Al deshacer se vuelve a una página que existe, como al eliminar una página |
| Nombre de las paletas en español | En Preferencias → Paleta todas decían "La paleta no tiene Nombre": se buscaba la palabra traducida ("Nombre") en vez de `Name:` | Se busca siempre `Name:` |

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

### 4. Imán de puntos (unir líneas sin huecos, tangentes y perpendiculares)

Funciona como los "puntos de ajuste" de PowerPoint o de los programas de CAD. Con las herramientas de **línea recta,
flecha, rectángulo y sistema de coordenadas**, el inicio y el final de la figura se pegan a los puntos notables de
los trazos cercanos de la misma capa. Mientras dibujas, los puntos cercanos se marcan en azul. El que se va a usar
aparece en naranja, con su nombre.

| Símbolo | Punto | Dónde |
|---|---|---|
| cuadrado | **Extremo** | extremos de líneas y esquinas de figuras |
| triángulo | **Punto medio** | mitad de cada segmento recto |
| círculo con cruz | **Centro** | centro de circunferencias, elipses y rectángulos |
| aspa | **Intersección** | donde se cruzan dos trazos |
| círculo sobre una recta | **Tangente** | donde una recta que empieza fuera toca una curva |
| guía punteada | **Tangente**, **Prolongación**, **Perpendicular** | si la recta empieza sobre un trazo: su tangente (en una curva), su prolongación (desde el extremo de una recta) o su perpendicular (la normal) |
| reloj de arena | **Sobre la línea** | cualquier punto de un trazo, si no hay otro punto cerca |

Más lejos que la distancia de atracción (12 píxeles de pantalla por defecto, igual con cualquier zoom) no se fuerza
nada.

**A mano alzada.** Con el *reconocedor de formas*, si una recta dibujada a mano se reconoce, sus extremos también se
pegan, con un radio un poco mayor porque el pulso es menos preciso.

- Se activa o desactiva en *Editar → Imán de puntos (unir extremos de líneas)*.
- *Editar → Opciones del imán…* permite elegir puntos medios y centros, tangentes y perpendiculares, atracción a
  cualquier punto del trazo, mostrar los puntos, rectas a mano alzada y la distancia de atracción.
- **Mantén Alt** mientras dibujas para soltar el imán en ese trazo.
- El imán tiene prioridad sobre la retícula y el giro. Cuando no está pegado, la retícula y el giro funcionan como siempre.
- Los ajustes se guardan en `endpoint-snapping.ini`.

Ejemplos de clase:
- Una recta tangente a una circunferencia desde un punto exterior: empieza en el punto y acércate al borde. Aparece
  *Tangente*.
- La tangente y la normal en un punto de una curva, por ejemplo la velocidad y la fuerza centrípeta en un movimiento
  circular: empieza sobre la curva y sigue la guía punteada.
- Un radio: empieza en el *Centro*.

**Medidas en vivo.** Mientras dibujas una recta o una flecha aparece su longitud en cm y su ángulo (0° hacia la
derecha, 90° hacia arriba). Si empieza en otra recta, también el ángulo entre las dos (∠). Con el rectángulo se ve
ancho × alto y con la elipse el radio (o los dos ejes). Se puede quitar en *Opciones del imán…*; funciona aunque el
imán esté apagado.

### 5. Fondos científicos

En *Cuaderno → Fondo de papel* (y en *Configurar plantilla de página*) hay papeles nuevos: **milimetrado** (con y sin
borde), **polar** (circunferencias cada cm, rayos cada 15° y grados escritos), **semilogarítmico**, **logarítmico
(log-log)** y **hexagonal** para fórmulas de química orgánica. Se pueden combinar con *Color de papel* (por ejemplo,
negro) y con *Formato de papel*.

### 6. Menú Aula

| Herramienta | Para qué |
|---|---|
| **Bote de pintura (rellenar regiones)** | Haz clic dentro de cualquier región cerrada por trazos (figuras, líneas a mano, mezcla) y se rellena. Estilos geométricos: sólido, líneas diagonales ╱ y ╲, rayado cruzado, líneas horizontales o verticales, cuadrícula y puntos. Estilos **hechos a mano**: rayado a mano, rayado cruzado a mano, lápiz de color, crayón / tiza, plumón, acuarela y punteado a mano (irregulares, como en un cuaderno). **Mezclar como pintura**: los colores superpuestos se mezclan como pigmentos (amarillo + cian = verde, amarillo + magenta = rojo), ideal para colores primarios y secundarios; sin esta opción, un color translúcido sobre otro solo se superpone como un vidrio de color. Color, opacidad, separación del sombreado (mm) y **cerrar huecos** (aberturas pequeñas del contorno cuentan como cerradas). Respeta los agujeros (un anillo), y en un diagrama de Venn cada zona es una región. El relleno queda **debajo** de las líneas. Cada relleno se deshace con Ctrl+Z; Esc o ✕ para salir. El relleno sólido es vectorial; los sombreados se guardan como imagen recortada a la región. |
| **Graficar una función…** | Escribe una o varias funciones de x (`2x^2 - 3`, `sen(x)`, `√x`, `1/x`, `|x|`, `2^x`). Elige el rango (admite `2π`), el tamaño en cm, cuadrícula, números, marcas en múltiplos de π y las ecuaciones. Se inserta como trazos y textos editables, seleccionados para moverlos. Las asíntotas (tan, 1/x) se cortan bien. |
| **Animar derivada e integral…** | También con el botón *Animar derivada / integral…* del graficador. **Derivada:** un punto recorre la curva con su recta tangente, la pendiente f′(x) y la ecuación de la tangente; opcionalmente se va dibujando la gráfica de f′(x) en verde. O bien *de la secante a la tangente*: en x₀, la recta secante se acerca a la tangente cuando h → 0, con Δx y Δy. **Integral:** el área entre la curva y el eje x se llena de a hasta b (azul arriba del eje, roja debajo) con el valor de ∫; o *sumas de Riemann* con 1 a 100 rectángulos (izquierda, derecha, punto medio, trapecios), la suma, la integral y la diferencia. Botón Reproducir, barra para ir a cualquier momento, velocidad, e *Insertar este momento en la página* (queda como trazos y textos editables). |
| **Símbolos y fórmulas…** | Escribe `H2SO4`, `Fe3+`, `SO4 2-`, `CuSO4*5H2O`, `2H2 + O2 -> 2H2O`, `N2 + 3H2 <=> 2NH3`, `x^2`, `v_0`, `10^-19` y se escribe H₂SO₄, Fe³⁺, SO₄²⁻, CuSO₄·5H₂O, → y ⇌, x², v₀, 10⁻¹⁹, sin LaTeX. Pestañas de símbolos de química, física, matemática, griego y constantes físicas. Va al texto que se está editando o crea un texto nuevo. |
| **Biblioteca de figuras…** | 44 figuras incluidas (laboratorio, circuitos, mecánica, óptica, química, matemática). Clic para insertar. *Guardar selección…* guarda tus dibujos con nombre y categoría. *Importar…* añade archivos .xopp, SVG, PNG o JPG. Clic derecho: exportar como SVG, abrir para editar, eliminar. Tus figuras están en la carpeta de configuración, `figures/`; cada una es un archivo .xopp normal. |
| **Guardar la selección como figura…** | Igual que el botón de la biblioteca, desde el menú. |
| **Cortina** | Tapa la página; arrastra su borde naranja (o usa la rueda) para descubrir la solución paso a paso. Doble clic: abrir o cerrar del todo. ✕ para quitarla. |
| **Foco** | Oscurece todo menos un círculo alrededor del lápiz; se puede escribir dentro. Barra superior: − + ✕. |
| **Lupa** | Lente de ×1,5 a ×5 junto al lápiz, que muestra ampliado lo que hay debajo, también mientras escribes. |
| **Repetir la escritura de la página…** | Reproduce la página trazo a trazo en el orden en que se dibujó, a 0,5× a 8×, con barra para ir a cualquier momento y pantalla completa. Para grabarla en video en Windows 11: Win + Alt + R (Xbox Game Bar) o la Herramienta Recortes. |
| **Temporizador…** | Cuenta atrás (botones de 1 a 15 min, cambia de color los últimos 10 s, parpadea y suena al terminar) y cronómetro. |
| **Sorteo de alumno…** | Escribe la lista una vez (se guarda); elige un nombre con una ruleta, sin repetir hasta que salgan todos. |
| **Dados…** | De 1 a 6 dados de 4, 6, 8, 10, 12 o 20 caras, con la suma. Útil en probabilidad. |

Las ventanas del menú Aula flotan sobre la página y al cerrarlas solo se ocultan: al volver a abrirlas siguen igual.

### 7. Trazo de tiza

La tiza es **un estilo de línea más del lápiz**, junto a estándar, discontinua y punteada. Se elige igual que
esos:

- **Herramientas → Opciones de lápiz → tiza**, o
- la flecha junto al botón del lápiz → **tiza**, o
- el botón **tiza** de la barra de herramientas, si lo agregas en *Editar → Barras de herramientas → Personalizar*.

El trazo tiene el grano irregular de la tiza sobre la pizarra. Las líneas finas quedan casi continuas y las
gruesas muestran más el grano. La **sensibilidad a la presión** del lápiz se mantiene: con más presión la línea
es más gruesa. La presión se activa en *Preferencias → Lápiz*. Para que se vea como una pizarra de verdad, usa
un fondo de color oscuro (*Cuaderno → Color de papel*, verde o negro) y la paleta **Tizas**.

Se ve igual al escribir, al guardar, al exportar a PDF o imagen y al copiar y pegar. En el archivo se guarda
como `style="chalk"`. Si el archivo se abre en un Xournal++ normal, la tiza aparece como una línea continua y no
se pierde nada.

### 8. Paletas listas

En **Preferencias → Paleta** aparecen, además de las dos de siempre:

| Paleta | Para qué |
|---|---|
| **Tizas (pizarra verde o negra)** | Blanco tiza, amarillo, naranja, rosado, rojo claro, lila, celeste, azul claro, verde claro y gris: colores claros que se leen sobre fondo oscuro |
| **Plumones de pizarra blanca** | Negro, azul, rojo, verde, morado, naranja, marrón y un amarillo resaltador |
| **Primaria (colores vivos)** | Los 12 colores básicos de los niños |
| **Mezcla de colores (primarios y secundarios)** | Amarillo, magenta y cian (primarios de la pintura) y sus mezclas: rojo, verde y azul violeta; además naranja, morado, marrón, negro y blanco. Con el bote de pintura y *Mezclar como pintura*, amarillo + cian da el verde de la paleta |

Al elegir una paleta y pulsar *Aceptar*, cambian los colores de la barra de herramientas. Para tener una paleta
propia, crea un archivo `.gpl` (el formato de paletas de GIMP, Inkscape o Krita) y ponlo en la carpeta *Paletas
de usuario*. El enlace en esa misma pestaña abre la carpeta. Por ejemplo:

```
GIMP Palette
Name: Mi paleta de biología
#
 34 139  34 Clorofila
200  30  30 Sangre oxigenada
```

### 9. Pizarras listas

En **Cuaderno → Fondo de papel**, después de los fondos de siempre, hay cinco pizarras: **Pizarra verde**,
**Pizarra verde cuadriculada**, **Pizarra verde rayada**, **Pizarra negra** y **Pizarra negra cuadriculada**.
También aparecen en la flecha del botón *Nueva página* y en *Cuaderno → Configurar Plantilla de Página*.

- Al elegir una, la página toma el color de la pizarra y el fondo, con líneas suaves que se ven en el proyector.
  No hace falta cambiar el color del papel a mano.
- **Aplicar a todas las páginas** (al final del mismo menú) convierte todo el cuaderno en pizarra.
- Las páginas nuevas que se agregan después de una pizarra también son pizarra.
- Para volver al papel normal, elige cualquier otro fondo (por ejemplo *Cuadriculado*): la página vuelve a ser
  blanca.
- Todo se deshace con Ctrl+Z, incluido el color.
- Para que **cada clase nueva empiece en pizarra**, en *Cuaderno → Configurar Plantilla de Página* elige la pizarra
  en *Fondo* (el color de fondo cambia solo), desmarca *Copiar el fondo de página actual en su lugar* y pulsa
  Aceptar. Desde entonces, Archivo → Nuevo abre un cuaderno en pizarra.

En el archivo, una pizarra es un fondo normal con el color de papel de la pizarra, así que un Xournal++ normal la
muestra igual.

### 10. Exportar una pizarra oscura para papel blanco

En **Archivo → Exportar como…** (Ctrl+E), la ventana de exportar tiene una casilla nueva: **Versión para papel
blanco (para imprimir)**. Sirve para PDF, PNG y SVG. Solo cambia el archivo exportado: el cuaderno sigue con su
pizarra verde o negra.

| Elemento | En el archivo exportado |
|---|---|
| Color del papel | Pasa a blanco. Las cuadrículas y pautas vuelven a su color normal |
| Trazo de tiza | Pasa a línea continua, con el mismo grosor y la misma presión |
| Tinta y textos de color claro | Pasan a un tono más oscuro del mismo color: blanco → negro, gris claro → gris, amarillo → dorado, naranja → naranja oscuro, rosado → rosado intenso, celeste → azul, verde claro → verde, lila → morado. Los colores que ya se leen bien sobre blanco (rojo, azul, negro…) no cambian |
| Resaltador y rellenos del bote de pintura | No cambian: son claros a propósito y sobre blanco se ven bien |
| Imágenes pegadas (fotos, capturas) | No cambian |
| Fórmulas LaTeX | No cambian. Si las escribiste en blanco, cámbiales el color antes de exportar |

La opción rápida *Archivo → Exportar como PDF* no tiene casillas y exporta la pizarra tal como se ve.

Desde la línea de comandos se usa `--export-print-version`, por ejemplo
`xournalpp --create-pdf=clase.pdf --export-print-version clase.xopp`.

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
  `src/core/gui/XournalppCursor.cpp`; el imán en `src/core/control/tools/EndpointSnapping.*` (cálculo),
  `BaseShapeHandler.cpp` y `StrokeHandler.cpp` (uso), `src/core/view/overlays/SnapMarkers.*` (marcadores) y
  `src/core/gui/dialog/SnapSettingsDialog.*`; los fondos en `src/core/view/background/ScienceBackgroundViews.*`; la tiza en `src/core/view/ChalkTexture.*`,
  `StrokeView.cpp` y `StrokeToolView.cpp` (estilo de línea `chalk` en `LineStyle`/`StrokeStyle`); las paletas en `palettes/`; las pizarras en `resources-templates/pagetemplates.ini.in` (clave `board`) y
  `src/core/control/aula/Chalkboard.*`; la versión para papel blanco en `src/core/control/aula/PrintVersion.*`
  (la usan `CustomExportJob` y `XournalMain`);
  el menú Aula en `src/core/control/aula/` (expresiones, graficador, fórmulas, biblioteca, inserción) y
  `src/core/gui/dialog/aula/`. Las figuras incluidas se generan con `tools/aula/generar_figuras.py`.
- `Control::addStrokeFinishedListener()` avisa cuando un trazo termina de añadirse a la página. Lo usa OCR en vivo
  y sirve para otras funciones.
- Tests: `test/unit_tests/control/OcrLiveTest.cpp`, `EndpointSnappingTest.cpp`, `ExpressionTest.cpp`,
  `FigureLibraryTest.cpp`, `FormulaTest.cpp`, `CalculusTest.cpp`, `RegionFillTest.cpp`,
  `test/unit_tests/gui/HandCursorTest.cpp` y nuevas pruebas en `LoadHandlerTest.cpp`, `ObjectIOStreamTest.cpp`,
  `StrokeStyleTest.cpp`, `ColorPaletteTest.cpp`, `PrintVersionTest.cpp` y `ChalkboardTest.cpp`.
  En Linux pasan 209 de 209 con AddressSanitizer y UBSan.
