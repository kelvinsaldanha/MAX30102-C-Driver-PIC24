# MAX30102 C Driver — PIC24FJ256GB106

<div align="center">

![C](https://img.shields.io/badge/language-C-blue?style=for-the-badge&logo=c)
![Platform](https://img.shields.io/badge/platform-PIC24FJ256GB106-lightgrey?style=for-the-badge)
![License](https://img.shields.io/badge/license-MIT-green?style=for-the-badge)
![Status](https://img.shields.io/badge/status-stable-brightgreen?style=for-the-badge)
![Institution](https://img.shields.io/badge/CEFET--MG%20%7C%20UFCI-Trabalho%20Final-orange?style=for-the-badge)

**Driver hardware-independente em C para o sensor de oximetria e frequência cardíaca MAX30102, desenvolvido como trabalho final do terceiro ano do Curso Técnico Integrado ao Ensino Médio em Eletrônica do CEFET-MG (atual UFCI).**

[Visão Geral](#-visão-geral) · [Funcionalidades](#-funcionalidades) · [Início Rápido](#-início-rápido) · [API Completa](#-api-completa) · [Exemplos](#-exemplos) · [Referências](#-referências)

</div>

---

## 📋 Índice

- [Visão Geral](#-visão-geral)
- [Contexto Acadêmico](#-contexto-acadêmico)
- [Funcionalidades](#-funcionalidades)
- [Estrutura do Projeto](#-estrutura-do-projeto)
- [Dependências e Requisitos](#-dependências-e-requisitos)
- [Início Rápido](#-início-rápido)
  - [1. Incluir o driver](#1-incluir-o-driver)
  - [2. Implementar os callbacks de hardware](#2-implementar-os-callbacks-de-hardware)
  - [3. Configurar e inicializar](#3-configurar-e-inicializar)
  - [4. Adquirir amostras](#4-adquirir-amostras)
- [API Completa](#-api-completa)
  - [Tipos e Estruturas](#tipos-e-estruturas)
  - [Inicialização e Configuração](#inicialização-e-configuração)
  - [Controle de Energia](#controle-de-energia)
  - [Aquisição de Dados — FIFO](#aquisição-de-dados--fifo)
  - [Interrupções](#interrupções)
  - [Temperatura Interna](#temperatura-interna)
  - [Acesso Direto a Registradores](#acesso-direto-a-registradores)
- [Catálogo Completo de Funções](#-catálogo-completo-de-funções)
- [Configuração I2C](#-configuração-i2c)
- [Notas Importantes](#-notas-importantes)
- [Referências](#-referências)
- [Autores e Agradecimentos](#-autores-e-agradecimentos)
- [Licença](#-licença)

---

## 🔍 Visão Geral

O **MAX30102 C Driver** é uma biblioteca em C portável e hardware-independente para comunicação com o sensor de pulso-oximetria e frequência cardíaca **MAX30102** da Maxim Integrated. O driver foi projetado para funcionar em ambientes bare-metal, com suporte primário para o microcontrolador **PIC24FJ256GB106** e compilado via **MPLAB X / XC16**.

A biblioteca abstrai completamente o acesso ao hardware através de callbacks fornecidos pela aplicação, tornando-a reutilizável em qualquer plataforma que possua I2C e controle de tempo. Ela entrega **amostras brutas de ADC** dos canais RED (vermelho) e IR (infravermelho) — o processamento de sinais, cálculo de SpO₂ e frequência cardíaca são responsabilidade da camada de aplicação.

> **⚠️ Importante:** Este driver não calcula frequência cardíaca, SpO₂ nem qualquer resultado clínico. Ele fornece os dados brutos necessários para que esses algoritmos sejam implementados externamente.

---

## 🎓 Contexto Acadêmico

Este projeto foi desenvolvido por **Kelvin Saldanha e seu grupo** como **trabalho final do terceiro ano** do Curso Técnico Integrado ao Ensino Médio em Eletrônica do **CEFET-MG (atual UFCI — Universidade Federal de Ciências e Inovação)**. Ele integra os conhecimentos de instrumentação biomédica, sistemas embarcados, comunicação I2C e desenvolvimento de software de baixo nível adquiridos ao longo do curso.

O desenvolvimento contou com o apoio dos professores orientadores e representou uma oportunidade de aplicar na prática os conceitos de engenharia clínica e eletrônica aprendidos em sala de aula, resultando em uma biblioteca funcional, documentada e pronta para uso em projetos reais.

A inteligência artificial **ChatGPT** (OpenAI) foi utilizada como ferramenta de apoio durante o processo de desenvolvimento — auxiliando na revisão de lógica, escrita de documentação técnica e validação de implementações conforme o datasheet do MAX30102.

---

## ✅ Funcionalidades

| Categoria | Detalhes |
|-----------|----------|
| **Modos de operação** | Heart Rate, SpO₂, Multi-LED |
| **Controle de FIFO** | Leitura em burst, rollover, ponteiros, overflow, A_FULL |
| **LEDs** | Corrente ajustável de forma independente (RED e IR) |
| **ADC** | Faixa configurável: 2048, 4096, 8192 ou 16384 nA |
| **Sample Rate** | 50, 100, 200, 400, 800, 1000, 1600 e 3200 SPS |
| **Largura de pulso** | 69, 118, 215 e 411 µs (15, 16, 17 e 18 bits de resolução) |
| **Média de amostras** | 1, 2, 4, 8, 16 ou 32 amostras por slot da FIFO |
| **Interrupções** | A_FULL, PPG_RDY, ALC_OVF, DIE_TEMP_RDY, PWR_RDY |
| **Temperatura** | Leitura da temperatura interna do CI (não corporal) |
| **Diagnóstico** | Leitura/escrita direta de registradores individuais ou em burst |
| **Portabilidade** | Sem acesso direto a periféricos de hardware — 100% via callbacks |
| **Segurança** | Verificação de PART_ID, estados de erro explícitos, integridade de FIFO |

---

## 📁 Estrutura do Projeto

```
kelvinsaldanha-max30102-c-driver-pic24/
├── README.md                        ← Este arquivo
├── LICENSE                          ← Licença MIT
├── include/
│   └── max30102.h                   ← Declarações públicas, tipos e API
├── max30102.c                       ← Implementação completa do driver
└── examples/
    └── pic24fj256gb106/
        ├── README.md                ← Instruções específicas da plataforma
        └── main.c                   ← Exemplo funcional para o PIC24FJ256GB106
```

---

## 🔧 Dependências e Requisitos

### Hardware
- **Sensor:** MAX30102 (Maxim Integrated)
- **Microcontrolador:** PIC24FJ256GB106 (ou qualquer MCU com I2C)
- **Tensão de operação do MAX30102:** 1,8 V (I/O) / 3,3 V (LEDs)
- **Protocolo:** I2C, endereço 7 bits fixo: `0x57`

### Software
- **Compilador:** MPLAB XC16 (ou qualquer compilador C99 compatível)
- **IDE:** MPLAB X (recomendado)
- **Padrão C:** C99 (`<stdbool.h>`, `<stdint.h>`, `<stddef.h>`)
- **Sem dependências externas** além da biblioteca padrão C

### O que a aplicação deve fornecer
O driver exige que a aplicação implemente **quatro callbacks**:

```c
// Escreve dados via I2C
max30102_status_t app_i2c_write(uint8_t dev_addr, uint8_t reg_addr,
                                const uint8_t *data, uint16_t length,
                                uint16_t timeout_ms);

// Lê dados via I2C
max30102_status_t app_i2c_read(uint8_t dev_addr, uint8_t reg_addr,
                               uint8_t *data, uint16_t length,
                               uint16_t timeout_ms);

// Aguarda por ms milissegundos
void app_delay_ms(uint16_t ms);

// Retorna o tick atual em milissegundos
uint32_t app_get_tick_ms(void);
```

---

## 🚀 Início Rápido

### 1. Incluir o driver

```c
#include "max30102.h"
```

### 2. Implementar os callbacks de hardware

Implemente as quatro funções acima conforme o seu hardware. No PIC24FJ256GB106, utilizando o periférico I2C2:

```c
max30102_status_t app_i2c_write(uint8_t dev_addr, uint8_t reg_addr,
                                const uint8_t *data, uint16_t length,
                                uint16_t timeout_ms)
{
    // Sua implementação I2C aqui
    // Retorne MAX30102_OK em caso de sucesso, MAX30102_I2C_ERROR em falha
    (void)timeout_ms;
    return pic24_i2c_write(dev_addr, reg_addr, data, length)
               ? MAX30102_OK : MAX30102_I2C_ERROR;
}

max30102_status_t app_i2c_read(uint8_t dev_addr, uint8_t reg_addr,
                               uint8_t *data, uint16_t length,
                               uint16_t timeout_ms)
{
    (void)timeout_ms;
    return pic24_i2c_read(dev_addr, reg_addr, data, length)
               ? MAX30102_OK : MAX30102_I2C_ERROR;
}

void app_delay_ms(uint16_t ms)
{
    __delay_ms(ms); // ou sua função de delay
}

uint32_t app_get_tick_ms(void)
{
    return system_tick_ms; // variável incrementada por Timer ISR
}
```

### 3. Configurar e inicializar

```c
max30102_t sensor;

max30102_io_t io = {
    .write      = app_i2c_write,
    .read       = app_i2c_read,
    .delay_ms   = app_delay_ms,
    .get_tick_ms = app_get_tick_ms
};

max30102_config_t cfg = {
    .mode                = MAX30102_MODE_SPO2,
    .adc_range           = MAX30102_ADC_RANGE_4096_NA,
    .sample_rate         = MAX30102_SAMPLE_RATE_100_SPS,
    .pulse_width         = MAX30102_PULSE_WIDTH_411_US_18_BIT,
    .led1_current        = 0x24u,   // ~7,2 mA — LED vermelho
    .led2_current        = 0x24u,   // ~7,2 mA — LED infravermelho
    .sample_average      = MAX30102_SAMPLE_AVERAGE_4,
    .fifo_rollover_enabled = false,
    .fifo_almost_full    = 0x0Fu,   // Interrupção A_FULL com 15 espaços livres
    .slot                = { MAX30102_SLOT_NONE, MAX30102_SLOT_NONE,
                             MAX30102_SLOT_NONE, MAX30102_SLOT_NONE },
    .timeout_ms          = 100u,
    .interrupt_mask      = MAX30102_INTERRUPT_PPG_RDY
};

max30102_status_t status = MAX30102_Init(&sensor, &io, &cfg);

if (status != MAX30102_OK) {
    // Tratar erro de inicialização
}
```

### 4. Adquirir amostras

```c
max30102_sample_t samples[8];
uint8_t count = 0;

status = MAX30102_ReadFIFO(&sensor, samples, 8, &count);

if (status == MAX30102_OK) {
    for (uint8_t i = 0; i < count; i++) {
        uint32_t red = samples[i].red; // Canal RED (luz vermelha)
        uint32_t ir  = samples[i].ir;  // Canal IR  (infravermelho)
        // Enviar para algoritmo de SpO₂ / frequência cardíaca
    }
} else if (status == MAX30102_FIFO_OVERFLOW ||
           status == MAX30102_FIFO_UNSYNCHRONIZED) {
    MAX30102_ClearFIFO(&sensor); // Recuperar sincronização
}
```

---

## 📚 API Completa

### Tipos e Estruturas

#### `max30102_status_t` — Código de retorno
Todas as funções retornam um valor desse tipo:

| Código | Significado |
|--------|-------------|
| `MAX30102_OK` | Operação bem-sucedida |
| `MAX30102_ERROR` | Falha interna inesperada |
| `MAX30102_INVALID_PARAMETER` | Parâmetro inválido passado |
| `MAX30102_TIMEOUT` | Tempo limite excedido |
| `MAX30102_I2C_ERROR` | Falha na comunicação I2C |
| `MAX30102_DEVICE_NOT_FOUND` | Dispositivo não encontrado no barramento |
| `MAX30102_FIFO_EMPTY` | FIFO vazia — nenhum dado disponível |
| `MAX30102_FIFO_OVERFLOW` | Overflow detectado; dados perdidos |
| `MAX30102_FIFO_UNSYNCHRONIZED` | Estado de FIFO inválido; requer limpeza |
| `MAX30102_NULL_POINTER` | Ponteiro nulo passado |
| `MAX30102_NOT_INITIALIZED` | Driver não inicializado |
| `MAX30102_CONFIGURATION_INVALID` | Cache de configuração inválido |
| `MAX30102_DATA_NOT_READY` | Dado solicitado ainda não pronto |
| `MAX30102_UNSUPPORTED_CONFIGURATION` | Combinação SR/PW não suportada |

#### `max30102_config_t` — Configuração completa

```c
typedef struct {
    max30102_mode_t           mode;                  // Modo de operação
    max30102_adc_range_t      adc_range;             // Faixa do ADC
    max30102_sample_rate_t    sample_rate;           // Taxa de amostragem
    max30102_pulse_width_t    pulse_width;           // Largura de pulso dos LEDs
    uint8_t                   led1_current;          // Corrente do LED vermelho
    uint8_t                   led2_current;          // Corrente do LED infravermelho
    max30102_sample_average_t sample_average;        // Média de amostras
    bool                      fifo_rollover_enabled; // Habilita rollover da FIFO
    uint8_t                   fifo_almost_full;      // Threshold A_FULL (0..15)
    max30102_slot_t           slot[4];               // Slots Multi-LED
    uint16_t                  timeout_ms;            // Timeout global de I2C
    uint16_t                  interrupt_mask;        // Máscara de interrupções
} max30102_config_t;
```

#### `max30102_sample_t` — Amostra bruta

```c
typedef struct {
    uint32_t red; // Valor ADC do canal RED (vermelho), até 18 bits
    uint32_t ir;  // Valor ADC do canal IR (infravermelho), até 18 bits
} max30102_sample_t;
```

#### `max30102_io_t` — Callbacks de hardware

```c
typedef struct {
    max30102_status_t (*write)(uint8_t dev_addr, uint8_t reg_addr,
                               const uint8_t *data, uint16_t length,
                               uint16_t timeout_ms);
    max30102_status_t (*read)(uint8_t dev_addr, uint8_t reg_addr,
                              uint8_t *data, uint16_t length,
                              uint16_t timeout_ms);
    void     (*delay_ms)(uint16_t ms);
    uint32_t (*get_tick_ms)(void);
} max30102_io_t;
```

---

### Inicialização e Configuração

#### `MAX30102_Init()`
```c
max30102_status_t MAX30102_Init(max30102_t *dev,
                                const max30102_io_t *io,
                                const max30102_config_t *cfg);
```
Ponto de entrada principal. Registra os callbacks, verifica o `PART_ID` (esperado `0x15`), executa reset por software, aplica a configuração completa e prepara a FIFO. Deve ser chamada antes de qualquer outra função.

---

#### `MAX30102_ApplyConfiguration()`
```c
max30102_status_t MAX30102_ApplyConfiguration(max30102_t *dev,
                                              const max30102_config_t *cfg);
```
Reaplicar uma configuração completa sem reinicializar o driver. Útil para mudar de modo em runtime.

---

#### `MAX30102_VerifyCommunication()`
```c
max30102_status_t MAX30102_VerifyCommunication(max30102_t *dev);
```
Verifica se o MAX30102 está respondendo corretamente via I2C, lendo e validando o `PART_ID`.

---

#### `MAX30102_GetPartID()` / `MAX30102_GetRevisionID()`
```c
max30102_status_t MAX30102_GetPartID(max30102_t *dev, uint8_t *part_id);
max30102_status_t MAX30102_GetRevisionID(max30102_t *dev, uint8_t *revision_id);
```
Lê o identificador de parte (`0x15` para o MAX30102) e a revisão do CI diretamente dos registradores de identificação (`0xFF` e `0xFE`).

---

#### `MAX30102_GetDeviceInfo()`
```c
max30102_status_t MAX30102_GetDeviceInfo(max30102_t *dev,
                                         max30102_device_info_t *info);
```
Retorna informações já armazenadas no contexto: `part_id`, `revision_id`, `i2c_address_7bit` e `expected_part_detected`.

---

#### `MAX30102_SetMode()`
```c
max30102_status_t MAX30102_SetMode(max30102_t *dev, max30102_mode_t mode);
```
Altera o modo de operação do sensor:
- `MAX30102_MODE_HEART_RATE` — apenas LED vermelho ativo
- `MAX30102_MODE_SPO2` — RED e IR ativos
- `MAX30102_MODE_MULTI_LED` — controle total dos slots

---

#### `MAX30102_SetADCRange()`
```c
max30102_status_t MAX30102_SetADCRange(max30102_t *dev,
                                       max30102_adc_range_t range);
```
Define a faixa de escala plena do ADC óptico:

| Enum | Faixa |
|------|-------|
| `MAX30102_ADC_RANGE_2048_NA` | 2048 nA |
| `MAX30102_ADC_RANGE_4096_NA` | 4096 nA |
| `MAX30102_ADC_RANGE_8192_NA` | 8192 nA |
| `MAX30102_ADC_RANGE_16384_NA` | 16384 nA |

---

#### `MAX30102_SetSampleRate()`
```c
max30102_status_t MAX30102_SetSampleRate(max30102_t *dev,
                                         max30102_sample_rate_t rate);
```
Configura quantas amostras por segundo o sensor produz. Deve ser compatível com a largura de pulso selecionada (ver datasheet, tabela SR/PW).

| Enum | Taxa |
|------|------|
| `MAX30102_SAMPLE_RATE_50_SPS` | 50 amostras/s |
| `MAX30102_SAMPLE_RATE_100_SPS` | 100 amostras/s |
| `MAX30102_SAMPLE_RATE_200_SPS` | 200 amostras/s |
| `MAX30102_SAMPLE_RATE_400_SPS` | 400 amostras/s |
| `MAX30102_SAMPLE_RATE_800_SPS` | 800 amostras/s |
| `MAX30102_SAMPLE_RATE_1000_SPS` | 1000 amostras/s |
| `MAX30102_SAMPLE_RATE_1600_SPS` | 1600 amostras/s |
| `MAX30102_SAMPLE_RATE_3200_SPS` | 3200 amostras/s |

---

#### `MAX30102_SetPulseWidth()`
```c
max30102_status_t MAX30102_SetPulseWidth(max30102_t *dev,
                                         max30102_pulse_width_t pw);
```
Define a largura do pulso dos LEDs e a resolução efetiva do ADC.

| Enum | Largura | Resolução |
|------|---------|-----------|
| `MAX30102_PULSE_WIDTH_69_US_15_BIT` | 69 µs | 15 bits |
| `MAX30102_PULSE_WIDTH_118_US_16_BIT` | 118 µs | 16 bits |
| `MAX30102_PULSE_WIDTH_215_US_17_BIT` | 215 µs | 17 bits |
| `MAX30102_PULSE_WIDTH_411_US_18_BIT` | 411 µs | 18 bits |

---

#### `MAX30102_SetLED1Current()` / `MAX30102_SetLED2Current()` / `MAX30102_SetLEDs()`
```c
max30102_status_t MAX30102_SetLED1Current(max30102_t *dev, uint8_t code);
max30102_status_t MAX30102_SetLED2Current(max30102_t *dev, uint8_t code);
max30102_status_t MAX30102_SetLEDs(max30102_t *dev,
                                   uint8_t led1_code, uint8_t led2_code);
```
Ajusta a corrente de pulso dos LEDs. O código é escrito diretamente nos registradores `LED1_PA` e `LED2_PA`. Corrente típica: `code × 0,2 mA` (p. ex., `0x24` ≈ 7,2 mA).

---

#### `MAX30102_SetSampleAverage()`
```c
max30102_status_t MAX30102_SetSampleAverage(max30102_t *dev,
                                            max30102_sample_average_t avg);
```
Configura quantas amostras o hardware média internamente antes de gravar na FIFO. Reduz ruído sem custo de CPU.

---

#### `MAX30102_ConfigureFIFO()`
```c
max30102_status_t MAX30102_ConfigureFIFO(max30102_t *dev,
                                         max30102_sample_average_t avg,
                                         bool rollover_enabled,
                                         uint8_t almost_full_value);
```
Configura simultaneamente os três parâmetros da FIFO: média, comportamento no overflow (rollover) e limiar `A_FULL` (posições vazias para disparar interrupção).

---

#### `MAX30102_ConfigureSlots()`
```c
max30102_status_t MAX30102_ConfigureSlots(max30102_t *dev,
                                          max30102_slot_t s1,
                                          max30102_slot_t s2,
                                          max30102_slot_t s3,
                                          max30102_slot_t s4);
```
Configura a sequência de canais no modo Multi-LED. Cada slot pode ser `NONE`, `RED` ou `IR`.

---

### Controle de Energia

#### `MAX30102_Reset()` / `MAX30102_SoftReset()`
```c
max30102_status_t MAX30102_Reset(max30102_t *dev);
max30102_status_t MAX30102_SoftReset(max30102_t *dev);
```
Executa reset por software via bit `RESET` do registrador `MODE_CONFIG`. Após o reset, a configuração deve ser reaplicada com `MAX30102_ApplyConfiguration()`.

---

#### `MAX30102_Shutdown()` / `MAX30102_Wakeup()`
```c
max30102_status_t MAX30102_Shutdown(max30102_t *dev);
max30102_status_t MAX30102_Wakeup(max30102_t *dev);
```
Coloca o sensor em modo de baixo consumo (bit `SHDN`) e retira-o deste estado, respectivamente.

---

### Aquisição de Dados — FIFO

#### `MAX30102_ClearFIFO()`
```c
max30102_status_t MAX30102_ClearFIFO(max30102_t *dev);
```
Zera os ponteiros `FIFO_WR_PTR`, `OVF_COUNTER` e `FIFO_RD_PTR`, descartando todos os dados pendentes. Deve ser chamada após `FIFO_OVERFLOW` ou `FIFO_UNSYNCHRONIZED`.

---

#### `MAX30102_GetFIFOInfo()`
```c
max30102_status_t MAX30102_GetFIFOInfo(max30102_t *dev,
                                       max30102_fifo_info_t *info);
```
Lê os registradores de ponteiro e overflow da FIFO (`0x04`–`0x06`) e retorna as informações em uma estrutura detalhada.

---

#### `MAX30102_GetAvailableSamples()`
```c
max30102_status_t MAX30102_GetAvailableSamples(max30102_t *dev,
                                               uint8_t *available_samples);
```
Retorna o número de amostras completas disponíveis para leitura (0 a 31). Detecta e reporta overflow ou dessincronização.

---

#### `MAX30102_ReadFIFO()` ⭐ Função principal de aquisição
```c
max30102_status_t MAX30102_ReadFIFO(max30102_t *dev,
                                    max30102_sample_t *samples,
                                    uint8_t max_samples,
                                    uint8_t *samples_read);
```
**Função central do driver.** Lê amostras completas da FIFO em um único burst I2C. Cada amostra contém os valores brutos de ADC para os canais RED e IR.

**Comportamentos importantes:**
- Em falha de burst, restaura o `FIFO_RD_PTR` original
- Se a restauração falhar, marca a FIFO como não-sincronizada
- Falha pós-burst na verificação de integridade retorna erro com `samples_read = 0`
- O buffer interno local pode ter até **384 bytes** — verifique o mapa de stack no linker

**Retornos possíveis:**

| Status | Situação |
|--------|----------|
| `MAX30102_OK` | Uma ou mais amostras retornadas com sucesso |
| `MAX30102_FIFO_EMPTY` | Nenhuma amostra disponível |
| `MAX30102_FIFO_OVERFLOW` | Continuidade temporal perdida |
| `MAX30102_FIFO_UNSYNCHRONIZED` | Estado de FIFO inválido |
| `MAX30102_I2C_ERROR` | Falha na transação I2C |

---

### Interrupções

#### `MAX30102_ConfigureInterrupts()`
```c
max30102_status_t MAX30102_ConfigureInterrupts(max30102_t *dev,
                                               uint16_t interrupt_mask);
```
Substitui completamente a configuração atual de interrupções. Bits não utilizados são forçados a zero.

---

#### `MAX30102_EnableInterrupts()` / `MAX30102_DisableInterrupts()`
```c
max30102_status_t MAX30102_EnableInterrupts(max30102_t *dev,
                                            uint16_t interrupt_mask);
max30102_status_t MAX30102_DisableInterrupts(max30102_t *dev,
                                             uint16_t interrupt_mask);
```
Habilita ou desabilita fontes de interrupção individualmente, preservando as demais.

**Fontes disponíveis:**

| Flag | Evento |
|------|--------|
| `MAX30102_INTERRUPT_A_FULL` | FIFO próxima do limite |
| `MAX30102_INTERRUPT_PPG_RDY` | Nova amostra PPG disponível |
| `MAX30102_INTERRUPT_ALC_OVF` | Overflow do controle de luz ambiente |
| `MAX30102_INTERRUPT_DIE_TEMP_RDY` | Temperatura do CI disponível |
| `MAX30102_INTERRUPT_PWR_RDY` | Sensor energizado (somente status) |

> **Nota:** `PWR_RDY` não possui bit de habilitação — é status apenas.

---

#### `MAX30102_GetInterruptStatus()`
```c
max30102_status_t MAX30102_GetInterruptStatus(max30102_t *dev,
                                              uint16_t *interrupt_status);
```
Lê e limpa os flags de status de interrupção (`0x00`/`0x01`). Se `PWR_RDY` for detectado, a configuração e a sincronização da FIFO são invalidadas.

---

### Temperatura Interna

> ⚠️ **A temperatura lida é do próprio CI MAX30102, NÃO a temperatura corporal do paciente.** Pode ser usada para compensação de deriva do sensor.

#### `MAX30102_StartTemperatureConversion()`
```c
max30102_status_t MAX30102_StartTemperatureConversion(max30102_t *dev);
```
Inicia uma conversão de temperatura. O bit `TEMP_EN` é auto-limpo pelo hardware após a conversão.

---

#### `MAX30102_IsTemperatureReady()`
```c
max30102_status_t MAX30102_IsTemperatureReady(max30102_t *dev, bool *ready);
```
Verifica se a conversão iniciada por esta instância do driver foi concluída.

---

#### `MAX30102_ReadTemperature()`
```c
max30102_status_t MAX30102_ReadTemperature(max30102_t *dev,
                                           float *temperature_celsius);
```
Inicia (se necessário), aguarda com timeout e lê a temperatura interna em graus Celsius. Fórmula: `T = TINT + TFRAC × 0,0625 °C`.

---

### Acesso Direto a Registradores

> ⚠️ **Use apenas para diagnóstico ou laboratório.** Escritas diretas podem invalidar o estado interno do driver.

```c
max30102_status_t MAX30102_ReadRegister(max30102_t *dev,
                                        uint8_t reg, uint8_t *value);

max30102_status_t MAX30102_WriteRegister(max30102_t *dev,
                                         uint8_t reg, uint8_t value);

max30102_status_t MAX30102_ReadRegisters(max30102_t *dev,
                                         uint8_t reg, uint8_t *buffer,
                                         uint16_t length);

max30102_status_t MAX30102_WriteRegisters(max30102_t *dev,
                                          uint8_t reg, const uint8_t *buffer,
                                          uint16_t length);
```

**Avisos importantes:**
- Leitura de registradores de status limpa os flags
- Leitura direta de `FIFO_DATA` invalida a sincronização
- Escritas críticas invalidam o cache de configuração antes do attempt

---

## 📋 Catálogo Completo de Funções

| Função | Uso típico | Finalidade |
|--------|-----------|------------|
| `MAX30102_Init()` | `MAX30102_Init(&max, &io, &cfg)` | Inicializa o sensor, verifica PART_ID, reseta, configura e prepara a FIFO |
| `MAX30102_ApplyConfiguration()` | `MAX30102_ApplyConfiguration(&max, &cfg)` | Reaplicar configuração completa sem reinicializar |
| `MAX30102_VerifyCommunication()` | `MAX30102_VerifyCommunication(&max)` | Verifica se o sensor está respondendo via I2C |
| `MAX30102_GetPartID()` | `MAX30102_GetPartID(&max, &id)` | Lê o PART_ID (deve ser `0x15`) |
| `MAX30102_GetRevisionID()` | `MAX30102_GetRevisionID(&max, &rev)` | Lê a revisão do CI |
| `MAX30102_GetDeviceInfo()` | `MAX30102_GetDeviceInfo(&max, &info)` | Retorna informações armazenadas do sensor |
| `MAX30102_Reset()` | `MAX30102_Reset(&max)` | Reset por software; requer reconfiguração posterior |
| `MAX30102_SoftReset()` | `MAX30102_SoftReset(&max)` | Equivalente ao Reset() |
| `MAX30102_Shutdown()` | `MAX30102_Shutdown(&max)` | Coloca o sensor em baixo consumo |
| `MAX30102_Wakeup()` | `MAX30102_Wakeup(&max)` | Retira o sensor do shutdown |
| `MAX30102_SetMode()` | `MAX30102_SetMode(&max, MAX30102_MODE_SPO2)` | Seleciona o modo de operação |
| `MAX30102_SetADCRange()` | `MAX30102_SetADCRange(&max, MAX30102_ADC_RANGE_4096_NA)` | Define a faixa do ADC óptico |
| `MAX30102_SetSampleRate()` | `MAX30102_SetSampleRate(&max, MAX30102_SAMPLE_RATE_100_SPS)` | Define taxa de amostragem |
| `MAX30102_SetPulseWidth()` | `MAX30102_SetPulseWidth(&max, MAX30102_PULSE_WIDTH_411_US_18_BIT)` | Define largura de pulso e resolução do ADC |
| `MAX30102_SetLED1Current()` | `MAX30102_SetLED1Current(&max, 0x24)` | Ajusta corrente do LED vermelho |
| `MAX30102_SetLED2Current()` | `MAX30102_SetLED2Current(&max, 0x24)` | Ajusta corrente do LED infravermelho |
| `MAX30102_SetLEDs()` | `MAX30102_SetLEDs(&max, 0x24, 0x24)` | Ajusta os dois LEDs simultaneamente |
| `MAX30102_SetSampleAverage()` | `MAX30102_SetSampleAverage(&max, MAX30102_SAMPLE_AVERAGE_4)` | Configura média de amostras pelo hardware |
| `MAX30102_ConfigureFIFO()` | `MAX30102_ConfigureFIFO(&max, ..., false, 15)` | Configura média, rollover e limite A_FULL |
| `MAX30102_ConfigureSlots()` | `MAX30102_ConfigureSlots(&max, ...)` | Configura sequência de LEDs no modo Multi-LED |
| `MAX30102_ClearFIFO()` | `MAX30102_ClearFIFO(&max)` | Zera ponteiros e dados pendentes da FIFO |
| `MAX30102_GetFIFOInfo()` | `MAX30102_GetFIFOInfo(&max, &info)` | Lê ponteiros, overflow e quantidade disponível |
| `MAX30102_GetAvailableSamples()` | `MAX30102_GetAvailableSamples(&max, &n)` | Retorna número de amostras disponíveis |
| `MAX30102_ReadFIFO()` | `MAX30102_ReadFIFO(&max, samples, 8, &lidas)` | ⭐ Leitura principal — obtém amostras RED e IR |
| `MAX30102_ConfigureInterrupts()` | `MAX30102_ConfigureInterrupts(&max, mask)` | Substitui toda a configuração de interrupções |
| `MAX30102_EnableInterrupts()` | `MAX30102_EnableInterrupts(&max, mask)` | Habilita interrupções selecionadas |
| `MAX30102_DisableInterrupts()` | `MAX30102_DisableInterrupts(&max, mask)` | Desabilita interrupções selecionadas |
| `MAX30102_GetInterruptStatus()` | `MAX30102_GetInterruptStatus(&max, &flags)` | Lê e limpa flags de interrupção |
| `MAX30102_StartTemperatureConversion()` | `MAX30102_StartTemperatureConversion(&max)` | Inicia conversão da temperatura interna do CI |
| `MAX30102_IsTemperatureReady()` | `MAX30102_IsTemperatureReady(&max, &ready)` | Verifica se a conversão foi concluída |
| `MAX30102_ReadTemperature()` | `MAX30102_ReadTemperature(&max, &temp)` | Lê temperatura interna do CI em °C |
| `MAX30102_ReadRegister()` | `MAX30102_ReadRegister(&max, 0xFF, &val)` | Leitura direta de um registrador (diagnóstico) |
| `MAX30102_WriteRegister()` | `MAX30102_WriteRegister(&max, reg, val)` | Escrita direta em um registrador (diagnóstico) |
| `MAX30102_ReadRegisters()` | `MAX30102_ReadRegisters(&max, reg, buf, n)` | Leitura sequencial de múltiplos registradores |
| `MAX30102_WriteRegisters()` | `MAX30102_WriteRegisters(&max, reg, buf, n)` | Escrita sequencial de múltiplos registradores |

---

## 🔌 Configuração I2C

O driver nunca acessa periféricos de hardware diretamente. Os callbacks recebem o **endereço I2C de 7 bits não deslocado: `0x57`**. A aplicação é responsável pelo deslocamento e pela lógica de leitura com repeated START.

**Contrato de leitura I2C (protocolo completo):**
```
START → endereço+W → reg_addr → REPEATED START → endereço+R
       → byte[0] ACK → byte[1] ACK → ... → byte[n-1] NACK → STOP
```

**Leituras da FIFO_DATA devem ser uma transação contínua** — não quebre a leitura em múltiplas transações.

**Concorrência:** O driver **não é reentrante**. Não o chame simultaneamente de main e ISR. Implemente serialização de acesso se necessário.

---

## ⚠️ Notas Importantes

### FIFO e sincronização
- Mudar parâmetros de aquisição inicia uma nova época e descarta dados pendentes
- `FIFO_OVERFLOW` ou `FIFO_UNSYNCHRONIZED` requerem `MAX30102_ClearFIFO()` ou `MAX30102_ApplyConfiguration()`
- Ponteiros iguais (WR_PTR == RD_PTR) são ambíguos — podem significar FIFO vazia ou completamente cheia (32 amostras)

### Modo Multi-LED
- O MAX30102 Rev. 1 define matrizes SR/PW normativas apenas para HR e SpO₂
- Para Multi-LED, este driver aplica a matriz do SpO₂ como política de software conservadora
- Aplicações com 3 ou 4 slots devem validar o timing de aquisição efetivo

### Stack no PIC24FJ256GB106
- O buffer interno de leitura da FIFO pode ter até **384 bytes**
- Verifique o uso total da stack no mapa do linker, incluindo aninhamento de ISRs

### Temperatura
- A temperatura retornada é **do CI MAX30102**, não a temperatura corporal do paciente
- Use para compensação de deriva, não como medida clínica

---

## 📖 Referências

| Recurso | Link |
|---------|------|
| Datasheet MAX30102 — Maxim Integrated | [Maxim / Analog Devices](https://www.analog.com/en/products/max30102.html) |
| Referência de código base — libdriver/max30102 | [github.com/libdriver/max30102](https://github.com/libdriver/max30102) |
| Datasheet PIC24FJ256GB106 — Microchip | [Microchip Technology](https://www.microchip.com/en-us/product/PIC24FJ256GB106) |
| MPLAB XC16 Compiler | [Microchip MPLAB XC16](https://www.microchip.com/en-us/tools-resources/develop/mplab-xc-compilers) |
| Repositório deste projeto | [github.com/kelvinsaldanha/MAX30102-C-Driver-PIC24](https://github.com/kelvinsaldanha/MAX30102-C-Driver-PIC24) |

---

## 👥 Autores e Agradecimentos

**Desenvolvido por:**

- **Kelvin Saldanha** e grupo — alunos do 3º ano do Curso Técnico Integrado ao Ensino Médio em Eletrônica  
  **CEFET-MG (atual UFCI — Universidade Federal de Ciências e Inovação)**  
  Belo Horizonte, Minas Gerais, Brasil

**Orientação e apoio acadêmico:**

- **Prof. Alexandre Farias** — Orientador, Instrumentação Biomédica — CEFET-MG
- **Prof. Márcio Melquíades** — Professor responsável — CEFET-MG
- **Prof.ª Tálita Sono** — Professora de Sistemas Embarcados — CEFET-MG

**Ferramentas e referências externas:**

- Código-base de referência: [libdriver/max30102](https://github.com/libdriver/max30102)
- Suporte e documentação assistidos por **ChatGPT** (OpenAI) — utilizado como ferramenta de auxílio no desenvolvimento, revisão técnica e documentação da biblioteca

---

## 📄 Licença

Este projeto está licenciado sob a **MIT License** — veja o arquivo [LICENSE](LICENSE) para detalhes.

```
MIT License

Copyright (c) 2024 Kelvin Saldanha e colaboradores

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.
```

---

<div align="center">

**Feito com 💙 por estudantes do CEFET-MG (UFCI)**  
*"Da sala de aula para o repositório — instrumentação biomédica na prática."*

</div>
