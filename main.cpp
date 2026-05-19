#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <string>
#include <vector>
#include <cstdint>
#include <sstream>
#include "modbus.h"

// --- Registros oficiales según manual Polarium ---
constexpr int REG_STATUS   = 0x0000; // Bitfield de alarmas (1 registro)
constexpr int REG_SOC      = 0x0001; // c% (dividir entre 100)
constexpr int REG_VOLTAGE  = 0x0004; // cV (dividir entre 100)
constexpr int REG_CURRENT  = 0x0006; // cA (dividir entre 100, signed)
constexpr int REG_TEMP_MIN = 0x000A; // deci°C (dividir entre 10, signed)
constexpr int REG_TEMP_MAX = 0x000B; // deci°C (dividir entre 10, signed)
constexpr int REG_CYCLES   = 0x003E; // Integer (Ciclos)

// --- Mapa de Alarmas (Status Register 0x0000) ---
struct AlarmMapEntry { int bit; const char* name; };
static std::vector<AlarmMapEntry> alarm_map = {
    {0,  "Circuit Breaker Alarm"},
    {1,  "Anti-Theft Alarm"},
    {2,  "Short Circuit Alarm"},
    {3,  "Over-Current Discharge Alarm"},
    {4,  "Over-Temperature Alarm"},
    {5,  "Under-Voltage Alarm"},
    {6,  "Over-Voltage Alarm"},
    {7,  "Discharge Blocked Alarm"},
    {9,  "Under-Temperature Alarm"},
    {10, "Over-Current Charge Alarm"},
    {11, "Charge Blocked Alarm"}
};

// --- Estructura para almacenar las lecturas ---
struct PolariumData {
    bool valid = false;
    float voltage = 0;
    float current = 0;
    float soc = 0;
    float tempMin = 0;
    float tempMax = 0;
    uint16_t cycles = 0;
    uint16_t alarms = 0;
};

// Helper: interpretar signed 16-bit
static inline int16_t to_signed16(uint16_t v) {
    return (v & 0x8000) ? (int16_t)(v - 0x10000) : (int16_t)v;
}

// Función para leer todos los datos de una vez
PolariumData read_battery_data(modbus_t *ctx) {
    PolariumData data;
    uint16_t reg_val = 0;

    if (modbus_read_registers(ctx, REG_VOLTAGE, 1, &reg_val) == 1) data.voltage = reg_val / 100.0f;
    if (modbus_read_registers(ctx, REG_CURRENT, 1, &reg_val) == 1) data.current = to_signed16(reg_val) / 100.0f;
    if (modbus_read_registers(ctx, REG_SOC, 1, &reg_val) == 1)     data.soc = reg_val / 100.0f;
    if (modbus_read_registers(ctx, REG_TEMP_MIN, 1, &reg_val) == 1) data.tempMin = to_signed16(reg_val) / 10.0f;
    if (modbus_read_registers(ctx, REG_TEMP_MAX, 1, &reg_val) == 1) data.tempMax = to_signed16(reg_val) / 10.0f;
    if (modbus_read_registers(ctx, REG_CYCLES, 1, &reg_val) == 1)  data.cycles = reg_val;
    if (modbus_read_registers(ctx, REG_STATUS, 1, &reg_val) == 1)  data.alarms = reg_val;

    data.valid = true;
    return data;
}

// Imprimir formato humano en consola
void print_console(const PolariumData& data, int slave) {
    printf("\n🔋 Polarium SLB48 (Slave %d)\n", slave);
    printf("------------------------------------\n");
    printf("Voltage  : %.2f V\n", data.voltage);
    printf("Current  : %.2f A\n", data.current);
    printf("SOC      : %.2f %%\n", data.soc);
    printf("Temp Min : %.1f °C\n", data.tempMin);
    printf("Temp Max : %.1f °C\n", data.tempMax);
    printf("Ciclos   : %u\n", data.cycles);

    printf("\n🚨 Alarmas activas:\n");
    bool any = false;
    for (const auto &e : alarm_map) {
        if (data.alarms & (1u << e.bit)) {
            printf(" - [Bit %2d] %s\n", e.bit, e.name);
            any = true;
        }
    }
    if (!any) printf("✅ Sin alarmas activas.\n");
}

// Generar JSON
std::string generate_json(const PolariumData& data, int slave) {
    std::ostringstream o;
    o << "{";
    o << "\"slave\":" << slave << ",";
    o << "\"voltage\":" << data.voltage << ",";
    o << "\"current\":" << data.current << ",";
    o << "\"soc\":" << data.soc << ",";
    o << "\"temp_min\":" << data.tempMin << ",";
    o << "\"temp_max\":" << data.tempMax << ",";
    o << "\"cycles\":" << data.cycles << ",";
    o << "\"alarms\":[";

    bool first = true;
    for (const auto &e : alarm_map) {
        if (data.alarms & (1u << e.bit)) {
            if (!first) o << ",";
            o << "\"" << e.name << "\"";
            first = false;
        }
    }
    o << "]}";
    return o.str();
}

int main(int argc, char *argv[]) {
    if (argc < 4) {
        fprintf(stderr, "Uso: %s <esclavo> P <puerto> [baudios] [-j|--json]\n", argv[0]);
        fprintf(stderr, "Ejemplo normal: %s 1 P /dev/ttyUSB0\n", argv[0]);
        fprintf(stderr, "Ejemplo JSON puro: %s 1 P /dev/ttyUSB0 -j\n", argv[0]);
        return 1;
    }

    int slave = atoi(argv[1]);
    if (slave < 1 || slave > 247) {
        fprintf(stderr, "Error: ID de esclavo inválido (1-247)\n");
        return 1;
    }

    if (strcmp(argv[2], "P") != 0) {
        fprintf(stderr, "Error: Solo se soporta el tipo 'P'\n");
        return 1;
    }

    std::string port = argv[3];
    int baud = 115200; // Nuevo valor por defecto
    bool json_only = false;

    // Procesar argumentos opcionales a partir del índice 4
    for (int i = 4; i < argc; ++i) {
        if (strcmp(argv[i], "-j") == 0 || strcmp(argv[i], "--json") == 0) {
            json_only = true;
        } else {
            baud = atoi(argv[i]); // Si no es la bandera, asumimos que son los baudios
        }
    }

    if (!json_only) {
        printf("🔌 Iniciando Modbus RTU en %s a %d baudios...\n", port.c_str(), baud);
    }

    modbus_t *ctx = modbus_new_rtu(port.c_str(), baud, 'N', 8, 1);
    if (!ctx) {
        fprintf(stderr, "Error: No se pudo crear el contexto Modbus.\n");
        if (json_only) printf("{}\n"); // Salida segura en caso de error
        return 1;
    }

    modbus_set_response_timeout(ctx, 1, 0);

    if (modbus_connect(ctx) == -1) {
        fprintf(stderr, "Error al conectar con el puerto %s: %s\n", port.c_str(), modbus_strerror(errno));
        modbus_free(ctx);
        if (json_only) printf("{}\n");
        return 1;
    }

    if (modbus_set_slave(ctx, slave) != 0) {
        fprintf(stderr, "Error al setear el esclavo %d\n", slave);
        modbus_close(ctx);
        modbus_free(ctx);
        if (json_only) printf("{}\n");
        return 1;
    }

    // Leer datos
    PolariumData bms_data = read_battery_data(ctx);

    if (bms_data.valid) {
        std::string json = generate_json(bms_data, slave);

        if (json_only) {
            // Imprime ÚNICAMENTE el JSON puro
            printf("%s\n", json.c_str());
        } else {
            // Interfaz humana
            print_console(bms_data, slave);
            printf("\n📤 JSON Output:\n%s\n", json.c_str());
        }
    } else {
        fprintf(stderr, "Error: No se pudieron obtener lecturas válidas de la batería.\n");
        if (json_only) printf("{}\n");
    }

    modbus_close(ctx);
    modbus_free(ctx);
    return 0;
}
