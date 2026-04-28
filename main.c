#include <stdint.h>
#include "dl_adc12.h"
#include "dl_dac12.h"
#include "dl_uart_main.h"
#include "dl_gpio.h"
#include "dl_sysctl.h"

#define JOY_CENTER 2048
#define DEADZONE 100

uint16_t adc_values[2] = {0, 0};

void delay_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms * 48000; i++) {
        __NOP();
    }
}

void UART1_Init(void) {
    DL_UART_Main_disablePower(UART1);
    DL_UART_Main_reset(UART1);
    
    DL_UART_Main_ClockConfig uartClkConfig = {
        .clockSel = DL_UART_MAIN_CLOCK_BUSCLK,
        .divideRatio = DL_UART_MAIN_CLOCK_DIVIDE_RATIO_1
    };
    DL_UART_Main_setClockConfig(UART1, &uartClkConfig);
    
    DL_UART_Main_Config uartConfig = {
        .wordLength = DL_UART_MAIN_WORD_LENGTH_8,
        .stopBits = DL_UART_MAIN_STOP_BITS_1,
        .parity = DL_UART_MAIN_PARITY_NONE,
        .direction = DL_UART_MAIN_DIRECTION_TX_ONLY,
        .flowControl = DL_UART_MAIN_FLOW_CONTROL_NONE
    };
    DL_UART_Main_init(UART1, &uartConfig);
    DL_UART_Main_configBaudRate(UART1, DL_UART_MAIN_BAUD_RATE_115200, DL_SYSCLOCK_BUSCLK_FREQ);
    
    DL_GPIO_initPeripheralOutputFunction(GPIOA, DL_GPIO_PIN_0, DL_GPIO_IOMUX_PINCM_PFUNC1);
    
    DL_UART_Main_enable(UART1);
}

void ADC_Init(void) {
    DL_ADC12_disablePower(ADC0);
    DL_ADC12_reset(ADC0);
    
    DL_ADC12_ClockConfig adcClkConfig = {
        .clockSel = DL_ADC12_CLOCK_HFCLK,
        .freqRange = DL_ADC12_CLOCK_FREQ_RANGE_8_TO_16,
        .divideRatio = DL_ADC12_CLOCK_DIVIDE_1
    };
    DL_ADC12_setClockConfig(ADC0, &adcClkConfig);
    
    DL_ADC12_initSeqSample(ADC0, DL_ADC12_REPEAT_MODE_ENABLED, DL_ADC12_SAMPLING_SOURCE_AUTO,
        DL_ADC12_TRIG_SRC_SOFTWARE, DL_ADC12_SEQ_START_ADDR_00, DL_ADC12_SEQ_END_ADDR_01,
        DL_ADC12_SAMP_CONV_RES_12_BIT, DL_ADC12_SAMP_CONV_DATA_FORMAT_UNSIGNED);
    
    DL_ADC12_configConversionMem(ADC0, DL_ADC12_MEM_IDX_00, DL_ADC12_INPUT_CH_0,
        DL_ADC12_REF_VOLTAGE_VDDA, DL_ADC12_SAMPLE_TIME_16_CYCLES);
    DL_ADC12_configConversionMem(ADC0, DL_ADC12_MEM_IDX_01, DL_ADC12_INPUT_CH_1,
        DL_ADC12_REF_VOLTAGE_VDDA, DL_ADC12_SAMPLE_TIME_16_CYCLES);
    
    DL_GPIO_initAnalogFunction(GPIOA, DL_GPIO_PIN_4);
    DL_GPIO_initAnalogFunction(GPIOA, DL_GPIO_PIN_5);
    
    DL_ADC12_enable(ADC0);
    DL_ADC12_startConversion(ADC0);
}

void DAC_Init(void) {
    DL_DAC12_disablePower(DAC0);
    DL_DAC12_reset(DAC0);
    
    DL_DAC12_Config dacConfig = {
        .refVoltage = DL_DAC12_REF_VOLTAGE_VDDA,
        .outputMode = DL_DAC12_OUTPUT_MODE_NORMAL,
        .dataFormat = DL_DAC12_DATA_FORMAT_12_BIT_UNSIGNED
    };
    
    DL_DAC12_init(DAC0, DL_DAC12_CHANNEL_0, &dacConfig);
    DL_DAC12_init(DAC0, DL_DAC12_CHANNEL_1, &dacConfig);
    
    DL_GPIO_initAnalogFunction(GPIOB, DL_GPIO_PIN_0);
    DL_GPIO_initAnalogFunction(GPIOB, DL_GPIO_PIN_1);
    
    DL_DAC12_output12(DAC0, DL_DAC12_CHANNEL_0, JOY_CENTER);
    DL_DAC12_output12(DAC0, DL_DAC12_CHANNEL_1, JOY_CENTER);
    
    DL_DAC12_enable(DAC0, DL_DAC12_CHANNEL_0);
    DL_DAC12_enable(DAC0, DL_DAC12_CHANNEL_1);
}

void UART_SendString(const char* str) {
    while (*str) {
        while (!(DL_UART_Main_getStatus(UART1) & DL_UART_MAIN_STATUS_TX_BUFFER_EMPTY));
        DL_UART_Main_sendData(UART1, *str++);
    }
}

void UART_SendNumber(uint16_t num) {
    char buf[6];
    uint8_t i = 0;
    uint16_t temp = num;
    
    if (temp == 0) {
        buf[i++] = '0';
    } else {
        while (temp > 0) {
            buf[i++] = (temp % 10) + '0';
            temp /= 10;
        }
    }
    
    while (i > 0) {
        while (!(DL_UART_Main_getStatus(UART1) & DL_UART_MAIN_STATUS_TX_BUFFER_EMPTY));
        DL_UART_Main_sendData(UART1, buf[--i]);
    }
}

int main(void) {
    DL_GPIO_init();
    
    UART1_Init();
    ADC_Init();
    DAC_Init();
    
    UART_SendString("TI_wheelchair_demo initialized\r\n");
    
    while (1) {
        while (!(DL_ADC12_getStatus(ADC0) & DL_ADC12_STATUS_SEQ_DONE));
        
        adc_values[0] = DL_ADC12_getMemResult(ADC0, DL_ADC12_MEM_IDX_00);
        adc_values[1] = DL_ADC12_getMemResult(ADC0, DL_ADC12_MEM_IDX_01);
        
        uint16_t x_raw = adc_values[0];
        uint16_t y_raw = adc_values[1];
        uint16_t dac_x = JOY_CENTER;
        uint16_t dac_y = JOY_CENTER;
        
        if ((x_raw > JOY_CENTER + DEADZONE || x_raw < JOY_CENTER - DEADZONE) ||
            (y_raw > JOY_CENTER + DEADZONE || y_raw < JOY_CENTER - DEADZONE)) {
            dac_x = x_raw;
            dac_y = y_raw;
        }
        
        DL_DAC12_output12(DAC0, DL_DAC12_CHANNEL_0, dac_x);
        DL_DAC12_output12(DAC0, DL_DAC12_CHANNEL_1, dac_y);
        
        UART_SendString("ADC X: ");
        UART_SendNumber(x_raw);
        UART_SendString(" Y: ");
        UART_SendNumber(y_raw);
        UART_SendString(" | DAC X: ");
        UART_SendNumber(dac_x);
        UART_SendString(" Y: ");
        UART_SendNumber(dac_y);
        UART_SendString("\r\n");
        
        delay_ms(100);
    }
}
