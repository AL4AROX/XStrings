# XStrings 2.0.0 · SS - Roxii

`XStrings.exe -h` muestra la ayuda.

| Parámetro | Qué hace |
|---|---|
| `-f <archivo>` / `-d <carpeta>` | Strings ASCII y UTF-16 |
| `--ls <texto>` / `--lr <regex>` | Filtrar |
| `-m <n>` / `-x <n>` | Longitud mínima (3) / máxima |
| `-a` / `-u` / `--off` | Solo ASCII / solo UTF-16 / mostrar offset |
| `--paths <path.txt>` | Analiza cada ruta (hash, PE, imports, strings) |
| `--ha` | Con `--paths`: consulta los sospechosos en Hybrid Analysis |
| `--hash <archivo\|sha256>` | Consulta un hash |
| `--key <apikey>` | Guarda la API key en `ha_key.txt` |
| `--web` | Abre hybrid-analysis.com |
| `--ps` | Lista procesos |
| `--pid <n>` / `--proc <nombre>` / `--all` | Escanea procesos; vuelca a `dumps\` |
| `--view <archivo>` / `--hex <archivo>` | Visor interactivo (`Esc` para salir) |
| `--bam` | Rutas de la BAM con fecha |
| `-o <archivo>` | Guarda el resultado sin colores (strings, análisis, procesos, BAM) |

## Ejemplos

    XStrings.exe -f SYSTEM --lr "\\Device\\HarddiskVolume[0-9]\\.+"
    XStrings.exe --paths path.txt --ha -o informe.txt
    XStrings.exe --proc javaw.exe
    XStrings.exe --view dumps\1234_fecha\archivo.bin

## Notas
- Ejecuta como administrador para `--bam` y los escaneos.
- A Hybrid Analysis solo se consulta el hash; no se suben archivos. No compartas `ha_key.txt`.
- Palabras propias para `--paths`: `keywords.txt`, una por línea.
- Un hallazgo es algo que revisar, no una prueba. Java, .NET, overlays y antivirus dan falsos positivos.
- No sustituye a pe-sieve (sin análisis de IAT ni reconstrucción de importaciones).
