# XStrings 2.0.0 · SS - Roxii

Un bstrings mejorado para DFIR y ScreenShare: CLI a color para Windows, en un solo `XStrings.cpp`.
https://github.com/al4arox

## Compilar

Pon `XStrings.cpp` y `compilar.ps1` en la misma carpeta:

```powershell
powershell -ExecutionPolicy Bypass -File .\compilar.ps1
```

Requiere `g++` (MinGW-w64) o `cl` (Visual Studio) en el PATH, y Windows 7 o superior. Ejecuta `XStrings.exe` **como administrador**.

## Menú

### [1] Strings with Hybrid Analysis
Lee un `path.txt` (rutas normales, `\Device\HarddiskVolumeN\...` o líneas con texto extra), analiza cada archivo y los ordena por sospecha.

- **Revisa:** SHA-256, entropía, datos PE, imports (inyección, hooks, input, drivers, anti-debug), packers, strings (webhooks, Telegram, PowerShell codificado, hosts de descarga, palabras de cheats), doble extensión, carpeta de origen y archivos ya borrados.
- **Veredictos:** `HIGH`, `SUSPICIOUS`, `LOW`, `OK`, `MISSING`, `UNKNOWN`, `ERROR`.
- **Teclas:** `Enter` informe, `h` consultar Hybrid Analysis, `w` abrir en la web, `d` dump del archivo, `e` exportar CSV.

### [2] Dump View
Abre `.txt`, `.reg`, `.bin` y otros archivos. Escribe `bam` para leer la BAM en vivo, con fechas y rutas completas.

- **Texto:** colorea rutas, claves de registro, URLs, fechas y direcciones. `/` buscar, `n`/`N` siguiente/anterior, `g` ir a línea, flechas izquierda/derecha para desplazar.
- **Hex:** `g` ir a offset, `/` buscar texto o bytes (`x:4D5A90`), `n` siguiente, `s` ver strings ASCII y UTF-16.

### [3] Analizar proceso
Lista los procesos con su PID, PPID y ruta.

- **Teclas:** `Enter` escanear, `a` escanear todos. En los hallazgos, `Enter` abre el dump.
- **Detecta:** PE inyectados, imágenes reemplazadas (hollowing), módulos no listados, cabeceras alteradas, parches y hooks en el código, y memoria ejecutable privada (posible shellcode).
- **Salida:** `dumps\<pid>_<fecha>\` con los volcados y `report.txt`.

### [4] Hybrid Analysis
Abre https://hybrid-analysis.com/ en el navegador.

## Controles generales

Flechas, `PgUp`/`PgDn`, `Inicio`/`Fin` para moverte. En las tablas, `/` filtra (`-palabra` excluye). `Esc` vuelve atrás.

## Configuración

- **API key:** variable `HA_API_KEY` o archivo `ha_key.txt` (si falta, la pide). No compartas ni subas ese archivo.
- **Palabras propias:** `keywords.txt`, una por línea; `#` para comentarios.
- **Privacidad:** a Hybrid Analysis solo se consulta el hash; no se suben archivos.

## Limitaciones

- Un hallazgo es algo que revisar, **no una prueba** de cheat.
- Java, .NET, navegadores, overlays y antivirus pueden dar falsos positivos.
- La firma digital solo se comprueba como presente o no dentro del archivo; no se valida.
- No sustituye a pe-sieve: no analiza hooks de IAT ni reconstruye importaciones.
- Los procesos protegidos no se pueden leer.

