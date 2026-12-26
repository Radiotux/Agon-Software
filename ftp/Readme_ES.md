# Cliente FTP para Agon Light / Console8

Cliente FTP interactivo de línea de comandos para la plataforma **Agon** (MOS), desarrollado con `agondev` y diseñado para funcionar sin problemas tanto con módulos Wi-Fi **ESP-01S / ESP-12S** (firmware Espressif AT `1.7.x`) como con **Fab Agon Emulator** (`--uart1-esp8266`).

## Características

- **Sin control de flujo por hardware:** Utiliza recepción TCP pasiva (`AT+CIPRECVMODE=1`) y enlaces multiplexados (`AT+CIPMUX=1`), logrando compatibilidad total con el **ESP-01S** (solo pines TX/RX, sin RTS/CTS) a 115200 bps sin pérdida de bytes binarios.
- **Modo pasivo (`PASV`):** Funciona detrás de routers y NAT sin necesidad de abrir puertos de escucha en el módulo Wi-Fi.
- **Transferencias binarias (`TYPE I`):** Transferencia segura de ejecutables (`.bin`), imágenes (`.bmp`) y archivos comprimidos, con contador de bytes en tiempo real y cálculo de velocidad en KB/s.
- **Consola interactiva:** Permite explorar directorios remotos y locales en la tarjeta SD, descargar (`get`) y subir (`put`) archivos dentro de una misma sesión.

## Requisitos

- **Hardware:** Agon Light / Agon Console8 con un módulo ESP-01S o ESP-12S con firmware Espressif AT `1.7.x` conectado a UART1 (ya asociado a una red Wi-Fi).
- **Emulador:** `fab-agon-emulator` (`v2.0.0-beta2` o superior) ejecutado con el parámetro `--uart1-esp8266`.
- **Compilación desde fuentes:** Toolchain `agondev` (`v0.24` o superior).

## Uso

Copia `ftp.bin` a tu tarjeta SD (por ejemplo dentro de `/bin/` para poder ejecutarlo desde cualquier carpeta con `*ftp`).

### Sintaxis

```text
*ftp <host[:puerto]> [puerto]
```

### Ejemplos

```text
*ftp 192.168.0.100
*ftp 192.168.0.100:2121
*ftp 192.168.0.100 2121
```

Si no se indica ningún puerto, se utiliza el puerto `21` por defecto. Cuando solicite `Username`, presiona **Enter** para iniciar sesión como `anonymous`.

### Comandos interactivos

| Comando | Descripción |
| :--- | :--- |
| `ls [ruta]` / `dir` | Lista los archivos y carpetas del directorio remoto actual |
| `lls` / `ldir` | Lista los archivos y carpetas del directorio local actual en la SD |
| `cd <carpeta>` | Cambia el directorio remoto (`cd ..` para subir un nivel) |
| `pwd` | Muestra la ruta del directorio remoto actual |
| `lcd <carpeta>` | Cambia el directorio local actual en la tarjeta SD |
| `get <archivo>` | Descarga un archivo remoto al directorio actual de la SD |
| `put <archivo>` | Sube un archivo local desde la SD al directorio remoto actual |
| `help` / `?` | Muestra los comandos disponibles |
| `quit` / `bye` | Cierra la sesión FTP y regresa a MOS |

## Servidor FTP local rápido (Pruebas / Transferencia por red local)

Puedes levantar un servidor FTP ligero en Linux, macOS o Windows usando Python (`pyftpdlib`) para transferir archivos hacia y desde tu Agon por Wi-Fi:

```bash
pip install pyftpdlib
python3 -m pyftpdlib -w -p 2121
```
*(Omite `-w` si solo deseas acceso de lectura).*

## Limitaciones actuales y notas

- **Solo FTP plano (sin FTPS / SFTP):** El firmware estándar AT `1.7.x` del ESP-01S no soporta cifrado TLS/SSL en los canales de datos FTP, por lo que el servidor debe permitir conexiones FTP sin cifrar.
- **Solo modo pasivo (`PASV`):** El modo activo (`PORT`) no está implementado.
- **Transferencias de un solo archivo:** `get` y `put` trabajan sobre un archivo a la vez (aún no soportan comodines como `mget` o `mput`).
- **Sobrescritura directa:** `get` y `put` sobrescriben los archivos existentes en destino sin pedir confirmación previa.
- **Mensajes de bienvenida multilínea:** Servidores con banners de bienvenida muy largos (`220-...`) divididos en varios paquetes TCP pueden dejar líneas residuales en el buffer de control al conectar.
- **Wi-Fi preconfigurado:** Se asume que el módulo ESP ya está conectado a tu red Wi-Fi (por ejemplo mediante `netman` o guardado en la flash del ESP con `AT+CWJAP`).

## Compilación desde el código fuente

```bash
make clean && make
```
