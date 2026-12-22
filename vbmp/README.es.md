# vbmp — Visor BMP y Cargador de Buffers de Bitmap para Agon Light

*[Read in English](README.md)*

**`vbmp`** es una versión mejorada de la utilidad de línea de comandos **`bmpb`** para **Agon Light** (y sistemas compatibles basados en eZ80/VDP con MOS), creada por **HeathenUK** [https://github.com/breakintoprogram](https://github.com/HeathenUK). Permite leer archivos de imagen `.bmp` directamente desde la tarjeta SD, convertirlos al vuelo al formato nativo de 64 colores del VDP (**`RGBA2222`**) y mostrarlos centrados en pantalla o cargarlos en *buffers* de video para usarlos desde BBC BASIC o programas en C.

---

## Créditos y Origen

* **Utilidad original (`bmpb`):** Creada por **HeathenUK** y colaboradores de la **Comunidad Agon**.
* **Versión mejorada (`vbmp`):** Actualizada con soporte para cabeceras BMP extendidas, corrección de fugas de memoria, liberación de *buffers* en el VDP y mejoras en la interfaz de línea de comandos.

---

## Mejoras Principales respecto a `bmpb`
Mejoras Principales (Novedades)

• Tramado ordenado Bayer 4×4 (-d / -dither): Algoritmo rápido basado únicamente en enteros para el eZ80 que suaviza degradados y fotografías al cuantizar a la paleta de 64 colores RGBA2222 del VDP.
• Exportación directa a archivo .rgba2222 (-o / -out): Guarda los datos crudos de píxeles en formato RGBA2222 directamente en la tarjeta SD (sin ocupar memoria del VDP a menos que se indique -s o -b), listos para cargarse al instante desde programas en BBC BASIC o C.

Tabla de Parámetros (Filas nuevas)

| -dither | -d | Activa el tramado ordenado Bayer 4×4 durante la conversión a RGBA2222. |
| -out <ruta> | -o | Exporta los datos crudos RGBA2222 directamente a un archivo en la tarjeta SD. |

Ejemplos Adicionales


5. Visor rápido con tramado Bayer 4×4

vbmp foto.bmp -d

Muestra foto.bmp centrada en pantalla aplicando tramado ordenado Bayer 4×4 y espera la pulsación de una tecla.

6. Exportar un archivo .rgba2222 tramado para usarlo en tus propios programas

vbmp foto.bmp -d -o foto.rgba2222

Convierte foto.bmp con tramado Bayer 4×4 y escribe los bytes crudos RGBA2222 directamente en foto.rgba2222 en la tarjeta SD sin consumir memoria de buffers del VDP.

* **Mayor compatibilidad de archivos BMP:** Soporta archivos `.bmp` de 8 bits indexados, 24 bits RGB y 32 bits RGBA, incluyendo cabeceras extendidas modernas **DIB V4/V5 (108 / 124 bytes)** y compresión `BI_BITFIELDS` (`3` / `6`) generadas por editores como GIMP o Photoshop.
* **Sin fugas de memoria (RAM del eZ80):** Libera correctamente la memoria dinámica reservada para las cabeceras (`free(main_header)`) en todas las rutas de ejecución.
* **Gestión de buffers del VDP e índices de 16 bits:** Vacía el *buffer* `0` al salir del modo visor rápido para liberar memoria del VDP antes de abrir otras imágenes grandes (por ejemplo, de `640x256`), y cambia los índices de división de *tilesheets* de `uint8_t` a `uint16_t` para evitar desbordamientos en *buffers* superiores a `255`.
* **Modo visor rápido mejorado:** Limpia la pantalla (`vdp_cls()`) antes de dibujar, centra la imagen automáticamente, oculta el cursor, espera la pulsación de **una sola tecla** y limpia la pantalla al salir.
* **Sintaxis flexible en consola:** Detecta automáticamente el nombre del archivo de entrada aunque no se escriba `-f` / `-file` al combinarlo con otras opciones (ej. `vbmp imagen.bmp -s -b 2`).
* **Cambio de modo de video:** Incorpora el parámetro `-mode <n>` (`-m <n>`) para establecer el modo gráfico del VDP antes de dibujar.

---

## Instalación

1. Copia el archivo `vbmp.bin` dentro de la carpeta `/mos/` de la tarjeta SD de tu Agon Light.
2. Ejecuta `vbmp` directamente desde el prompt de MOS o llámalo desde BBC BASIC mediante `*vbmp`.

*(Nota: Para compilar desde el código fuente, utiliza la cadena de herramientas [Agondev](https://github.com) ejecutando `make` sobre `src/vbmp.c`.)*

---

## Uso y Parámetros

```text
vbmp <archivo.bmp> [opciones]
```

| Parámetro      | Alias| Descripción |
| :------------- | :--- | :---------- |
| `-file <ruta>` | `-f` | Ruta del archivo `.bmp` (opcional si se pasa como argumento sin bandera). |
| `-buffer <id>` | `-b` | ID del *buffer* destino en el VDP (por defecto: `0`). |
| `-show`        | `-s` | Dibuja el bitmap en pantalla tras cargarlo en el *buffer* (conserva el contenido previo). |
| `-mode <n>`    | `-m` | Cambia el modo de video del VDP (`VDU 22, n`) antes de dibujar. |
| `-x <pos>`     | —    | Coordenada horizontal X donde dibujar (centrada si se omite junto con `-show`). |
| `-y <pos>`     | —    | Coordenada vertical Y donde dibujar (centrada si se omite junto con `-show`). |
| `-cols <n>`    | `-c` | Divide la imagen horizontalmente en `n` columnas (para *spritesheets* o *tilesheets*). |
| `-rows <n>`    | `-r` | Divide la imagen verticalmente en `n` filas (para *spritesheets* o *tilesheets*). |
| `-info`        | `-i` | Muestra dimensiones, profundidad de bits, compresión y máscaras de color sin cargar la imagen. |

> **Formatos BMP soportados:** BMP sin compresión (`BI_RGB = 0`) de 8, 24 o 32 bits, y BMP con compresión `BI_BITFIELDS` (`3` / `6`) de 24 o 32 bits. No se soportan archivos de 16 bits ni compresión RLE.

---

## Ejemplos de Uso

### 1. Visor rápido de imágenes (centrado y espera de tecla)
```text
vbmp diagrama.bmp
```
Carga `diagrama.bmp` en el *buffer* `0`, limpia la pantalla, dibuja la imagen centrada, espera a que pulses una tecla y limpia tanto la pantalla como el *buffer* `0` al salir.

### 2. Inspeccionar la cabecera y máscaras de color de un BMP
```text
vbmp foto.bmp -i
```
Muestra en consola la resolución, profundidad de color, tamaño de cabecera DIB y máscaras RGBA sin alterar la pantalla ni los *buffers* del VDP.

### 3. Dibujar una imagen dejándola fija en pantalla
```text
vbmp diagrama.bmp -s -b 1 -x 0 -y 0
```
Carga `diagrama.bmp` en el *buffer* `1` del VDP y la dibuja en la posición `(0, 0)` manteniéndola visible al volver al prompt.

### 4. Cargar una hoja de *sprites* en *buffers* consecutivos (BBC BASIC)
```basic
*vbmp tiles.bmp -b 10 -c 4 -r 2
```
Carga `tiles.bmp` y la divide automáticamente en **8 bitmaps individuales** (4 columnas × 2 filas) asignados a los *buffers* del `10` al `17`, listos para seleccionarse con `VDU 23, 27, &20, id;` y dibujarse con `VDU 23, 27, 3, x; y;`.
