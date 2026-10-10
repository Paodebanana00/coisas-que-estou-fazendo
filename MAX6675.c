#ifndef MAX6675_CHIBIOS_H
#define MAX6675_CHIBIOS_H

#include "hal.h" // Inclui a HAL do ChibiOS (PAL e Delays)

/* Estrutura de dados baseada na lógica do Rob Tillaart */
typedef struct {
    ioline_t sck_line;     // Linha do clock (ex: PAL_LINE(GPIOA, 5U))
    ioline_t cs_line;      // Linha do Chip Select
    ioline_t so_line;      // Linha de dados (MISO/SO)
    float    offset;       // Calibração (Offset)
    float    temperature;  // Última temperatura lida (Crua)
    uint8_t  status;       // Status da leitura (0 = OK, 4 = Desconectado, 128 = Sem leitura)
} max6675_t;

/**
 * @brief Inicializa a estrutura do sensor e configura os pinos no ChibiOS
 * @param sensor Ponteiro para a estrutura do sensor
 * @param sck Linha do Clock (Use PAL_LINE(PORT, PIN))
 * @param cs Linha do Chip Select 
 * @param so Linha de Dados (SO/MISO)
 */
static inline void max6675_init(max6675_t *sensor, ioline_t sck, ioline_t cs, ioline_t so) {
    sensor->sck_line = sck;
    sensor->cs_line  = cs;
    sensor->so_line  = so;
    sensor->offset   = 0.0f;
    sensor->temperature = 0.0f;
    sensor->status   = 128; // Status inicial (sem leitura)

    // Configura a direção dos pinos através da PAL do ChibiOS
    palSetLineMode(sensor->sck_line, PAL_MODE_OUTPUT_PUSHPULL);
    palSetLineMode(sensor->cs_line,  PAL_MODE_OUTPUT_PUSHPULL);
    palSetLineMode(sensor->so_line,  PAL_MODE_INPUT);

    // Estados iniciais do barramento SPI (CS em HIGH desativa o sensor)
    palSetLine(sensor->cs_line);
    palClearLine(sensor->sck_line);
}

/**
 * @brief Define o valor de calibração (offset)
 */
static inline void max6675_set_offset(max6675_t *sensor, float offset) {
    sensor->offset = offset;
}

/**
 * @brief Realiza a leitura bit a bit via Software SPI usando ChibiOS PAL
 * @return 0 se leitura OK, 4 se termopar estiver desconectado
 */
static inline uint8_t max6675_read(max6675_t *sensor) {
    uint16_t raw_data = 0;

    // Ativa o sensor botando o CS em nível BAIXO
    palClearLine(sensor->cs_line);
    chSysPolledDelayX(OSAL_US2RTC(STM32_SYSCLK, 1)); // Aguarda 1 microsegundo

    // Laço de 16 bits idêntico ao algoritmo do Rob Tillaart
    for (int i = 0; i < 16; i++) {
        // Pulsa o Clock para HIGH
        palSetLine(sensor->sck_line);
        chSysPolledDelayX(OSAL_US2RTC(STM32_SYSCLK, 1));

        // Desloca o buffer e lê o pino de dados (SO)
        raw_data <<= 1;
        if (palReadLine(sensor->so_line) == PAL_HIGH) {
            raw_data |= 0x01;
        }

        // Volta o Clock para LOW
        palClearLine(sensor->sck_line);
        chSysPolledDelayX(OSAL_US2RTC(STM32_SYSCLK, 1));
    }

    // Desativa o sensor jogando o CS de volta para HIGH
    palSetLine(sensor->cs_line);

    // Validação de erro: Bit 2 em HIGH significa termopar aberto/solto
    if (raw_data & 0x04) {
        sensor->status = 4; // Código de erro do Rob Tillaart
        return sensor->status;
    }

    // Isola os 12 bits de temperatura (Bits 14 ao 3) e multiplica pela resolução (0.25°C)
    int16_t temp_bits = (raw_data >> 3) & 0x0FFF;
    sensor->temperature = temp_bits * 0.25f;
    sensor->status = 0; // Sucesso

    return sensor->status;
}

/**
 * @brief Retorna a temperatura final em Celsius aplicando a calibração
 */
static inline float max6675_get_celsius(max6675_t *sensor) {
    return sensor->temperature + sensor->offset;
}

#endif // MAX6675_CHIBIOS_H


_______________________________________________________________________________________________________________________________________________________


#include "ch.h"
#include "hal.h"
#include "max6675_chibios.h"

// Cria a instância do sensor globalmente
static max6675_t temp_sensor;

// Thread do ChibiOS para leitura constante do sensor
static THD_WORKING_AREA(waThermocoupleThread, 256);
static THD_FUNCTION(ThermocoupleThread, arg) {
    (void)arg;
    chRegSetThreadName("MAX6675_Reader");

    // Inicializa o sensor passando as linhas físicas (Porto + Pino)
    max6675_init(&temp_sensor, 
                 PAL_LINE(GPIOA, 5U),  // Pino do SCK (Clock)
                 PAL_LINE(GPIOA, 6U),  // Pino do CS (Chip Select)
                 PAL_LINE(GPIOA, 7U)); // Pino do SO (Dados)

    // Se o seu sensor lê 3 graus a mais no gelo, tire 3.0f no offset de calibração
    max6675_set_offset(&temp_sensor, -3.0f);

    while (true) {
        // Executa a leitura física
        if (max6675_read(&temp_sensor) == 0) {
            float temp_final = max6675_get_celsius(&temp_sensor);
            // Sucesso! Pode enviar o temp_final para uma fila ou display aqui...
        } else {
            // Tratamento de erro se o cabo desconectar (sensor.status == 4)
        }

        // O MAX6675 precisa de no mínimo 220ms para atualizar o dado interno.
        // ChibiOS dorme de forma eficiente por 500ms liberando a CPU.
        chThdSleepMilliseconds(500); 
    }
}

int main(void) {
    halInit();
    chSysInit();

    // Dispara a Thread de leitura do Sensor
    chThdCreateStatic(waThermocoupleThread, sizeof(waThermocoupleThread), 
                      NORMALPRIO, ThermocoupleThread, NULL);

    while (true) {
        chThdSleepMilliseconds(1000);
    }
}
