ver — Utilidad de Versión de MOS, Sondeo de VDP y Estado del Sistema para Agon Light

ver es una utilidad ligera de línea de comandos para Agon Light (y sistemas compatibles basados en eZ80/VDP con MOS) inspirada en el clásico comando VER de MS-DOS. Dado que los mensajes de arranque pasan muy rápido al encender el equipo, ver permite consultar en cualquier momento desde el prompt la versión exacta del firmware MOS y su nombre en clave, detectar el nivel de API del VDP y revisar el modo de video, resolución y reloj del sistema.

Características

• Detección Exacta de Versión y Codename de MOS: Extrae dinámicamente el nombre de la plataforma, los números de versión (mayor.menor.parche) y el nombre en clave del firmware (por ejemplo, Agon Platform MOS Version 3.0.2 (Arthur)) directamente desde la memoria Flash de MOS sin cadenas prefijadas.
• Sondeo de Nivel de API del VDP: Evalúa las capacidades del protocolo VDU (0x80 General Poll, 0x94 lectura de paleta, 0x94 128 resolución de color lógico y 0x93 lectura de carácter gráfico) mediante vdp_pflags y scrpixelIndex para identificar la generación del VDP instalado (Quark VDP 1.03/1.04, Console8 VDP 2.4.x–2.6.x, Console8 VDP 2.7.x o Console8 / Agon Platform VDP 2.8.0+).
• Estado de Pantalla y Sistema: Muestra el modo de video activo, resolución en píxeles, paleta de colores, dimensiones en caracteres (columnas x filas) y fecha/hora del sistema en MOS 3.x (Sys$Date, Sys$Year, Sys$Time).
• Diagnóstico Extendido (-v): Muestra adicionalmente el directorio de trabajo actual (Current$Dir), estado del reloj RTC y tiempos de retardo/repetición del teclado.

Instalación

1. Copia el archivo bin/ver.bin dentro de la carpeta /bin de la tarjeta SD de tu Agon Light.
2. Ejecuta ver desde el prompt de MOS o llámalo desde BBC BASIC mediante *ver.
(Para compilar desde el código fuente, utiliza la cadena de herramientas Agondev ejecutando make sobre src/ver.c.)

Uso y Parámetros

ver [opciones]

Parámetro	Alias	Descripción
-v
	-a	Muestra detalles extendidos del sistema (directorio actual, estado del RTC y tiempos de teclado).
-h
	--help	Muestra el mensaje de ayuda de uso.


Ejemplo de Salida

*ver
MOS:    Agon Platform MOS Version 3.0.2 (Arthur)
VDP:    Agon VDP 2.8.0+ (Console8 / Agon Platform)
Screen: Mode 27 (640x256, 64 colours, 80x32 chars)
Date:   Wed,23 Dec 2026, 21:26:26

(Nota: Dado que el protocolo serie del VDP no devuelve una cadena de texto con el número exacto de firmware al eZ80 tras el arranque, ver detecta el nivel de API del VDP mediante sondeo de comandos VDU. Para leer con calma el cartel inicial completo del VDP al encender el equipo, mantén pulsada la tecla Shift izquierda mientras enciendes o pulsas Reset.)

Licencia

Distribuido bajo la Licencia MIT (ver LICENSE.txt).
