# ver — Utilidad de Versión de MOS y Estado del Sistema para Agon Light

*[Read in English](README.md)*

**`ver`** es una utilidad ligera de línea de comandos para **Agon Light** (y sistemas compatibles basados en eZ80/VDP con MOS) inspirada en el clásico comando `VER` de MS-DOS. Dado que los mensajes de arranque pasan muy rápido al encender el equipo, `ver` permite consultar en cualquier momento desde el prompt la **versión exacta del firmware MOS y su nombre en clave**, verificar la **comunicación activa con el VDP** y revisar el **modo de video, resolución y reloj del sistema**.

---

## Características

* **Detección Exacta de Versión y Codename de MOS:** Extrae dinámicamente el nombre de la plataforma, los números de versión (`mayor.menor.parche`) y el nombre en clave del firmware (por ejemplo, `Agon Platform MOS Version 3.0.2 (Arthur)`) directamente desde la memoria Flash de MOS sin cadenas prefijadas.
* **Verificación de VDP en Línea:** Envía un *General Poll* VDU (`VDU 23, 0, &80`) para confirmar que el VDP responde correctamente.
* **Estado de Pantalla y Sistema:** Muestra el modo de video activo, resolución en píxeles, paleta de colores, dimensiones en caracteres (`columnas x filas`) y fecha/hora del sistema en MOS 3.x (`Sys$Date`, `Sys$Year`, `Sys$Time`).
* **Diagnóstico Extendido (`-v`):** Muestra adicionalmente el directorio de trabajo actual (`Current$Dir`), estado del reloj RTC y tiempos de retardo/repetición del teclado.

---

## Instalación

1. Copia el archivo `bin/ver.bin` dentro de la carpeta `/mos/` (o `/bin/`) de la tarjeta SD de tu Agon Light.
2. Ejecuta `ver` desde el prompt de MOS o llámalo desde BBC BASIC mediante `*ver`.

*(Para compilar desde el código fuente, utiliza la cadena de herramientas [Agondev](https://github.com) ejecutando `make` sobre `src/ver.c`.)*

---

## Uso y Parámetros

```text
ver [opciones]
```

| Parámetro | Alias | Descripción |
| :--- | :--- | :--- |
| `-v` | `-a` | Muestra detalles extendidos del sistema (directorio actual, estado del RTC y tiempos de teclado). |
| `-h` | `--help` | Muestra el mensaje de ayuda de uso. |

### Ejemplo de Salida
```text
*ver
MOS:    Agon Platform MOS Version 3.0.2 (Arthur)
VDP:    Agon VDP (Online)
Screen: Mode 27 (640x256, 64 colours, 80x32 chars)
Date:   Wed,23 Dec 2026, 17:25:47
```

*(Nota: Debido a la arquitectura de hardware del Agon, el firmware del VDP imprime su cartel de versión directamente en pantalla al arrancar antes de que MOS tome el control y no expone esa cadena al eZ80 posteriormente. Para leer con calma el mensaje inicial del VDP al arrancar, mantén pulsada la tecla **Shift izquierda** mientras enciendes el equipo o pulsas Reset.)*

---

## Licencia

Distribuido bajo la **Licencia MIT** (ver `LICENCE.txt`).
