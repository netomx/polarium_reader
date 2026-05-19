# Polarium Modbus Reader

Un utilitario ligero y eficiente escrito en **C++ Puro** para leer la telemetría, estados y alarmas de las baterías **Polarium SLB48** a través del protocolo Modbus RTU sobre una interfaz física RS485.

Diseñado específicamente con una arquitectura minimalista y sin dependencias pesadas, lo que lo hace ideal para entornos Linux embebidos y routers con **OpenWRT** (arquitecturas MIPS, ARM, etc.).

## ✨ Características

- **C++ Nativo:** Implementación limpia sin frameworks pesados ni recolectores de basura.
- **Doble Modo de Salida:**
  - **Modo Humano (Consola):** Salida formateada con emojis para diagnóstico rápido en terminal.
  - **Modo Máquina (JSON Puro):** Salida mediante la bandera `-j` para integración directa con scripts externos (Python, Node-RED, Zabbix).
- **Manejo de Errores Limpio:** Los errores de conexión o Modbus se redirigen al canal de error estándar (`stderr`), garantizando que el canal de salida estándar (`stdout`) reciba un JSON válido (`{}`) en caso de falla.
- **Baudios Configurables:** Soporte nativo para 115200 (por defecto) y 9600 baudios.

## 📋 Requisitos del Sistema

- Sistema operativo basado en **Linux** (Ubuntu, Debian, OpenWRT, etc.).
- Compilador de C++ con soporte para **C++11** o superior (`g++`).
- Librería **`libmodbus`** instalada en el sistema.

### Instalación de dependencias en Linux (Nativo)

En sistemas basados en Debian/Ubuntu:
```bash
sudo apt update
sudo apt install libmodbus-dev build-essential
```

## 🛠️ Compilación

### Compilación Normal (Nativa)

Para compilar de forma dinámica en tu máquina local Linux ejecutas el siguiente comando en la terminal:

```bash
g++ -O2 -Wall -o polarium_reader main.cpp -lmodbus
```

### Compilación Estática (Recomendada para OpenWRT / Embebidos)

Si necesitas generar un binario completamente autónomo (para llevarlo a un router sin instalar dependencias), puedes enlazar de manera estática el runtime de C++ y `libmodbus`:

```bash
g++ -O2 -Wall -o polarium_reader main.cpp -lmodbus -static -static-libstdc++ -static-libgcc
```

---

## 🚀 Uso y Parámetros

El binario acepta argumentos posicionales obligatorios y banderas opcionales para alternar el comportamiento.

### Sintaxis
```bash
./polarium_reader <id_esclavo> P <puerto_serial> [baudios] [-j|--json]
```

### Argumentos:
- `<id_esclavo>`: ID asignado a la batería en el bus Modbus (Rango válido: `1` a `247`).
- `P`: Indicador de protocolo fijo (requerido por compatibilidad de argumentos).
- `<puerto_serial>`: Ruta del dispositivo serie RS485 en Linux (Ej: `/dev/ttyUSB0`, `/dev/ttyS1`).
- `[baudios]` *(Opcional)*: Velocidad del bus. Por defecto es `115200`. Comúnmente también se usa `9600`.
- `[-j|--json]` *(Opcional)*: Bandera para silenciar la salida decorada e imprimir **únicamente** la cadena JSON.

---

## 💡 Ejemplos Prácticos

### 1. Monitoreo de Diagnóstico (Modo Humano)
Usa los baudios por defecto (115200) y muestra la información formateada en consola:
```bash
./polarium_reader 1 P /dev/ttyUSB0
```

**Salida esperada:**
```text
🔌 Iniciando Modbus RTU en /dev/ttyUSB0 a 115200 baudios...

🔋 Polarium SLB48 (Slave 1)
------------------------------------
Voltage  : 54.60 V
Current  : -35.00 A
SOC      : 78.32 %
Temp Min : 5.0 °C
Temp Max : 48.3 °C
Ciclos   : 738

🚨 Alarmas activas:
 - [Bit  9] Under-Temperature Alarm
```

### 2. Uso con otra velocidad de bus (9600 Baudios)
```bash
./polarium_reader 1 P /dev/ttyUSB0 9600
```

### 3. Modo Automatización (JSON Puro)
Ideal para tuberías (`pipes`), redirección a archivos o consumo desde lenguajes como Python/Node.js. Al activar esta bandera, todo el flujo decorativo se remueve del `stdout`.
```bash
./polarium_reader 1 P /dev/ttyUSB0 -j
```

**Salida esperada:**
```json
{"slave":1,"voltage":54.6,"current":-35,"soc":78.32,"temp_min":5,"temp_max":48.3,"cycles":738,"alarms":["Under-Temperature Alarm"]}
```

### 4. Redirección de errores
Si el cable está desconectado o la batería está apagada, el error se enviará a `stderr` e imprimirá un objeto vacío en `stdout` para no romper tus parsers automáticos:
```bash
./polarium_reader 1 P /dev/ttyUSB0 -j > datos.json
# Si falla, datos.json contendrá '{}' y el error se verá en la pantalla.
```

## 📄 Licencia

Este proyecto es de código abierto y libre uso para integraciones de infraestructura e IoT.
