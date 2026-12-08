# XStrings

Fork mejorado de [bstrings](https://github.com/EricZimmerman/bstrings) para screenshare.
Mismo formato de CLI y mismos colores, pero con más filtros, patrones integrados y exportación a CSV.

Hecho por roxii para SS - Roxii. GitHub: [github.com/al4arox](https://github.com/al4arox)

XStrings extrae strings ASCII y Unicode (UTF-16LE) de cualquier archivo (dumps de memoria, ejecutables, exports de registro...) y te deja filtrarlas hasta quedarte solo con lo que importa.

## Qué ofrece

Está pensado para sentirse como bstrings (mismos flags base, banner y colores) y añade:

- Exportación a CSV (`--csv`) con archivo, offset, codificación, longitud y qué filtro coincidió.
- Filtros de exclusión: `--xs` (texto), `--xr` (regex o patrón integrado) y `--clean` (basura).
- 16 patrones integrados para `--lr` / `--xr`: `ntpath`, `path`, `registry`, `exe`, `discord`, `url`, `ipv4`...
- Combinar con AND (`--and`) y elegir si distingue mayúsculas (`--cs`).
- Duplicados (`-U`), rango de offsets (`--from` / `--to`) y límite de resultados (`--top`).

## Compilar

Un solo archivo, C++17, sin dependencias.

```bat
:: MSVC (Developer Command Prompt)
cl /O2 /std:c++17 /EHsc /utf-8 XStrings.cpp /Fe:XStrings.exe

:: MinGW
g++ -O2 -std=c++17 -static XStrings.cpp -o XStrings.exe
```

## Uso rápido

```bat
XStrings -f "C:\Temp\sample.exe" --ls cheat --off
XStrings -f "C:\Temp\mem.dmp" --lr ipv4 --lr url --ro --csv salida.csv
XStrings -d "C:\Users\Pc\Downloads" --mask "*.exe;*.dll" --fs cheats.txt --csv hits.csv -q
```

## Opciones

### Entrada y salida

| Opción | Descripción |
|---|---|
| `-f <archivo>` | Archivo a analizar (este o `-d` es obligatorio) |
| `-d <carpeta>` | Carpeta, de forma recursiva |
| `--mask <m>` | Máscara de archivos con `-d`. Varias separadas por `;` (ej. `"*.exe;*.dll"`) |
| `-o <archivo>` | Guarda el resultado en texto plano |
| `--csv <archivo>` | Guarda el resultado en CSV |
| `--csv-raw` | No añade `'` delante de strings que empiezan por `= + - @` |
| `-q` | Modo silencioso: sin cabecera ni totales |
| `-s` | Estadísticas (totales, más larga, top 10 más repetidas) |
| `-p` | Lista los patrones integrados |
| `-b <MB>` | Tamaño del buffer de lectura (1-1024, por defecto 16) |
| `--nocolor` | Sin colores |

### Qué strings extraer

| Opción | Descripción |
|---|---|
| `-m <n>` / `-x <n>` | Longitud mínima (por defecto 3) / máxima |
| `-a` | Solo ASCII |
| `-u` | Solo Unicode (UTF-16LE) |
| `--from <off>` / `--to <off>` | Rango de offsets, en decimal o `0x` hexadecimal |

### Filtros de inclusión (la string debe cumplir al menos uno)

| Opción | Descripción |
|---|---|
| `--ls <texto>` | Contiene este texto. Repetible. No distingue mayúsculas |
| `--fs <archivo>` | Lista de textos, uno por línea (`#` = comentario) |
| `--lr <regex\|nombre>` | Regex o patrón integrado. Repetible |
| `--fr <archivo>` | Lista de regex, una por línea |
| `--and` | Todos los `--ls` / `--fs` deben aparecer en la misma string |
| `--cs` | Distingue mayúsculas y minúsculas |
| `--ro` | Con `--lr`: muestra solo lo que coincide y su offset exacto |

### Filtros de exclusión

| Opción | Descripción |
|---|---|
| `--xs <texto>` | Descarta strings que contengan el texto. Repetible |
| `--xr <regex\|nombre>` | Descarta strings que coincidan con la regex o el patrón. Repetible |
| `--clean` | Descarta basura: caracteres repetidos (`AAAAAAAA`) y strings casi todo símbolos |

### Orden y límites

| Opción | Descripción |
|---|---|
| `-U`, `--unique` | Cada string distinta una sola vez |
| `--sa` | Orden alfabético |
| `--sl` | Más largas primero |
| `--top <n>` | Solo los primeros N resultados |
| `--off` | Muestra el offset (en hexadecimal) tras cada string |

## Patrones integrados

Se usan con `--lr` (incluir) o `--xr` (excluir). Ejemplo: `--lr ntpath`, `--xr url`.

| Nombre | Qué detecta |
|---|---|
| `ipv4`, `ipv6`, `mac` | Direcciones de red |
| `email`, `url`, `domain` | Correos, URLs y dominios (TLDs comunes) |
| `discord` | Webhooks e invitaciones de Discord |
| `guid`, `hash` | GUIDs y hashes MD5 / SHA1 / SHA256 |
| `path` | Rutas Windows (`C:\...` y `\\servidor\...`) |
| `ntpath` | Rutas de dispositivo `\Device\HarddiskVolumeN\...` (también en formato `.reg`) |
| `registry` | Claves de registro (`HKLM\...`, `HKEY_...`, `\REGISTRY\...`) |
| `exe` | Nombres y rutas de ejecutables/scripts: exe, dll, sys, bat, cmd, ps1, vbs, jar, scr, msi, lnk, pf |
| `timestamp` | Fechas `AAAA-MM-DD HH:MM:SS` |
| `base64`, `btc` | Blobs base64 (32+ caracteres) y direcciones Bitcoin |

`exe` no admite espacios en el nombre, así que una ruta como `...\Program Files\...` se corta. Para rutas completas usa `path` o `ntpath`.

## Ejemplos prácticos

Los resultados de abajo son de archivos de ejemplo creados para este README. En un caso real habrá muchas más líneas.

### 1. Dump del servicio Schedule o DiagTrack

Los dumps de servicios como Schedule (Programador de tareas) o DiagTrack (Telemetría) pueden contener rutas de ejecutables y nombres de archivos de programas lanzados o programados. Lo que aparezca depende del equipo y de cuánto lleve encendido, y un hit solo es un indicio: contrástalo con otros artefactos.

Sacar el dump (como administrador):

```bat
sc queryex Schedule
sc queryex DiagTrack
```

Apunta el `PID` y crea el dump desde el Administrador de tareas (pestaña Detalles > clic derecho > Crear archivo de volcado de memoria) o desde Process Hacker / System Informer (Create dump file).

a) Ver todas las rutas de ejecutables, sin repetir y ordenadas

```bat
XStrings -f schedule.dmp -u --lr ntpath --ro -U --sa -q
```
```
\Device\HarddiskVolume3\Program Files\Mozilla Firefox\firefox.exe
\Device\HarddiskVolume3\Users\Pc\Downloads\cheatclient.exe
\Device\HarddiskVolume3\Windows\System32\svchost.exe
```

`-u` porque Windows guarda estas rutas en UTF-16. Añade otra pasada sin `-u` y con `--lr path` para las rutas ASCII (`C:\...`).

b) Quitar el ruido del sistema

```bat
XStrings -f schedule.dmp -u --lr ntpath --ro -U --xs \windows\ --xs "\program files" -q
```
```
\Device\HarddiskVolume3\Users\Pc\Downloads\cheatclient.exe
```

c) Buscar nombres de una lista y ver dónde están

`cheats.txt`:
```
# un nombre por línea
cheat
loader
injector
```
```bat
XStrings -f schedule.dmp --fs cheats.txt --off -q
```
```
\Device\HarddiskVolume3\Users\Pc\Downloads\cheatclient.exe	0x190
C:\Users\Pc\Desktop\loader.exe	0x33C
```

d) Ejecutables que estén en carpetas de usuario (AND)

```bat
XStrings -f schedule.dmp --ls .exe --ls \users\ --and -q
```
```
\Device\HarddiskVolume3\Users\Pc\Downloads\cheatclient.exe
C:\Users\Pc\Desktop\loader.exe
```

e) Webhooks de Discord y fechas, solo lo que coincide

```bat
XStrings -f diagtrack.dmp --lr discord --lr timestamp --ro --off -q
```
```
discord.com/api/webhooks/123456/abcDEF	0x39F
2026-12-07 21:14:09	0x3D6
```

### 2. Export de regedit (`.reg`)

Exporta la clave que quieras revisar (como administrador para `HKLM`):

```bat
reg export "HKLM\SYSTEM\CurrentControlSet\Services\bam\State\UserSettings" bam.reg /y
reg export "HKCU\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Compatibility Assistant\Store" compat.reg /y
reg export "HKCU\Software\Classes\Local Settings\Software\Microsoft\Windows\Shell\MuiCache" mui.reg /y
```

Dos cosas que debes saber de los `.reg`:

1. Son UTF-16LE, así que usa siempre `-u`. Sin él no verás nada útil.
2. Las barras van duplicadas en los nombres de valor (`"C:\\Users\\Pc\\..."`). Los patrones integrados (`path`, `ntpath`, `exe`) ya lo tienen en cuenta; con `--ls` y `--xs` tienes que duplicarlas tú (`\\users\\`, `\\windows\\`).

Los nombres de valor de UserAssist están cifrados en ROT13, así que ni `--ls` ni los patrones los encontrarán tal cual.

a) Rutas de ejecutables en BAM sin ruido de sistema

```bat
XStrings -f bam.reg -u --lr ntpath --lr path --ro -U --sa --xs \\windows\\ --xs "program files" -q
```
```
C:\\Users\\Pc\\Desktop\\loader.exe
\\Device\\HarddiskVolume3\\Users\\Pc\\Downloads\\cheatclient.exe
```

`--ro` hace que salga solo la ruta y no la línea entera (`"..."=hex:a0,b1,...`).

b) Buscar una lista de nombres y exportarla

```bat
XStrings -f bam.reg -u --fs cheats.txt --csv bam_hits.csv -q
```

c) Listar las claves del export

```bat
XStrings -f bam.reg -u --lr registry --ro -q
```
```
HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\bam\State\UserSettings\S-1-5-21-1111111111-2222222222-3333333333-1001]
HKEY_CURRENT_USER\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Compatibility Assistant\Store]
```

d) Solo los primeros resultados

```bat
XStrings -f bam.reg -u --lr exe --ro --top 2 -q
```

## Exportar a CSV

```bat
XStrings -f bam.reg -u --lr ntpath --lr path --ro -U --sa --xs \\windows\\ --xs "program files" --csv bam.csv -q
```

Columnas: `File, Offset, OffsetHex, Encoding, Length, Match, String`

```csv
File,Offset,OffsetHex,Encoding,Length,Match,String
bam.reg,1348,0x544,Unicode,34,lr:path,C:\\Users\\Pc\\Desktop\\loader.exe
bam.reg,336,0x150,Unicode,64,lr:ntpath;lr:path,\\Device\\HarddiskVolume3\\Users\\Pc\\Downloads\\cheatclient.exe
```

- `Match` indica qué filtro hizo coincidir la string: `ls:<texto>` o `lr:<patrón>`.
- Se guarda en UTF-8 con BOM y saltos CRLF, así que Excel lo abre bien.
- Para que Excel no ejecute fórmulas, las strings que empiezan por `=`, `+`, `-` o `@` llevan un `'` delante. Usa `--csv-raw` si quieres el dato tal cual.

## Notas y limitaciones

- Comillas y barra final. En `cmd` y PowerShell, `"C:\Temp\"` rompe el argumento porque `\"` se interpreta como una comilla. Quita la barra final o duplícala: `"C:\Temp"` o `"C:\Temp\\"`.
- `--mask` siempre entre comillas (`"*.exe;*.dll"`); en PowerShell `;` separa comandos.
- Unicode solo detecta UTF-16LE con caracteres latinos, que es lo habitual en Windows.
- Regex se aplica a los primeros 4096 caracteres de cada string, para evitar desbordes de pila de `std::regex`. Las strings de más de 1 MB se parten en trozos.
- Memoria. El archivo se lee por bloques, así que un dump grande no es problema. Con `--sa`, `--sl`, `-U` o `-s` los resultados sí se guardan en RAM.
- Archivos bloqueados. Si Windows no deja abrir un archivo en uso, XStrings sigue con el siguiente y lo avisa en el resumen (sin `-q`).
- Un hit es un indicio, no una prueba: valida siempre con otros artefactos.

## Créditos

Inspirado en bstrings de [Eric Zimmerman](https://github.com/EricZimmerman/bstrings). XStrings es un proyecto independiente y no está afiliado a él.
