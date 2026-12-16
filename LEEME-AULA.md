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
  `src/core/gui/dialog/SnapSettingsDialog.*`.
- `Control::addStrokeFinishedListener()` avisa cuando un trazo termina de añadirse a la página. Lo usa OCR en vivo
  y sirve para otras funciones.
- Tests: `test/unit_tests/control/OcrLiveTest.cpp`, `EndpointSnappingTest.cpp`,
  `test/unit_tests/gui/HandCursorTest.cpp` y nuevas pruebas en `LoadHandlerTest.cpp` y `ObjectIOStreamTest.cpp`.
  En Linux pasan 165 de 165 con AddressSanitizer y UBSan.
