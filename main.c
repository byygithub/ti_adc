#include <stdint.h>
#include "dl_adc12.h"
#include "dl_dac12.h"
#include "dl_uart_main.h"
#include "dl_gpio.h"
#include "dl_sysctl.h"

#define CPUCLK_FREQ 48000000U

#define JOY_CENTER 2048
#define DEADZONE 100

#define PIN_UART1_TX     IOMUX_PINCM15
#define PIN_ADC0_CH0     IOMUX_PINCM19
#define PIN_ADC0_CH1     IOMUX_PINCM20
#define PIN_DAC0_OUT     IOMUX_PINCM29

uint16_t adc_values[2] = {0, 0};

void delay_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms * (CPUCLK_FREQ / 10000); i++) {
        __NOP();
    }
}

void UART1_Init(void) {
    DL_UART_Main_enablePower(UART1);
    DL_UART_Main_reset(UART1);
    
    DL_UART_Main_ClockConfig uartClkConfig = {
        .clockSel = DL_UART_MAIN_CLOCK_BUSCLK,
        .divideRatio = DL_UART_MAIN_CLOCK_DIVIDE_RATIO_1
    };
    DL_UART_Main_setClockConfig(UART1, &uartClkConfig);
    
    DL_UART_Main_Config uartConfig = {
        .wordLength = DL_UART_MAIN_WORD_LENGTH_8_BITS,
        .stopBits = DL_UART_MAIN_STOP_BITS_ONE,
        .parity = DL_UART_MAIN_PARITY_NONE,
        .direction = DL_UART_MAIN_DIRECTION_TX,
        .flowControl = DL_UART_MAIN_FLOW_CONTROL_NONE
    };
    DL_UART_Main_init(UART1, &uartConfig);
    DL_UART_Main_configBaudRate(UART1, CPUCLK_FREQ, 115200U);
    
    DL_GPIO_initPeripheralOutputFunction(PIN_UART1_TX, DL_GPIO_IOMUX_PINCM_PFUNC1);
    
    DL_UART_Main_enable(UART1);
}

void ADC_Init(void) {
    DL_ADC12_enablePower(ADC0);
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
    
    DL_ADC12_setSampleTime0(ADC0, DL_ADC12_SAMPLE_TIME_16_CYCLES);
    
    DL_ADC12_configConversionMem(ADC0, DL_ADC12_MEM_IDX_0, DL_ADC12_INPUT_CHAN_0,
        DL_ADC12_REFERENCE_VOLTAGE_VDDA, DL_ADC12_SAMPLE_TIMER_SOURCE_ST0,
        DL_ADC12_AVERAGING_MODE_DISABLED, DL_ADC12_BURN_OUT_SOURCE_DISABLED,
        DL_ADC12_TRIGGER_MODE_DISABLED, DL_ADC12_WINDOWS_COMP_MODE_DISABLED);
    
    DL_ADC12_configConversionMem(ADC0, DL_ADC12_MEM_IDX_1, DL_ADC12_INPUT_CHAN_1,
        DL_ADC12_REFERENCE_VOLTAGE_VDDA, DL_ADC12_SAMPLE_TIMER_SOURCE_ST0,
        DL_ADC12_AVERAGING_MODE_DISABLED, DL_ADC12_BURN_OUT_SOURCE_DISABLED,
        DL_ADC12_TRIGGER_MODE_DISABLED, DL_ADC12_WINDOWS_COMP_MODE_DISABLED);
    
    DL_GPIO_initPeripheralAnalogFunction(PIN_ADC0_CH0);
    DL_GPIO_initPeripheralAnalogFunction(PIN_ADC0_CH1);
    
    DL_ADC12_enableConversions(ADC0);
}

void DAC_Init(void) {
    DL_DAC12_enablePower(DAC0);
    DL_DAC12_reset(DAC0);
    
    DL_DAC12_Config dacConfig = {
        .outputEnable = DL_DAC12_OUTPUT_ENABLED,
        .resolution = DL_DAC12_RESOLUTION_12BIT,
        .representation = DL_DAC12_REPRESENTATION_BINARY,
        .voltageReferenceSource = DL_DAC12_VREF_SOURCE_VDDA_VSSA,
        .amplifierSetting = DL_DAC12_AMP_ON,
        .fifoEnable = DL_DAC12_FIFO_DISABLED,
        .fifoTriggerSource = DL_DAC12_FIFO_TRIGGER_SAMPLETIMER,
        .dmaTriggerEnable = DL_DAC12_DMA_TRIGGER_DISABLED,
        .sampleTimeGeneratorEnable = DL_DAC12_SAMPLETIMER_DISABLE,
        .sampleRate = DL_DAC12_SAMPLES_PER_SECOND_1K
    };
    
    DL_DAC12_init(DAC0, &dacConfig);
    
    DL_GPIO_initPeripheralAnalogFunction(PIN_DAC0_OUT);
    
    DL_DAC12_output12(DAC0, JOY_CENTER);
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
        
        adc_values[0] = DL_ADC12_getMemResult(ADC0, DL_ADC12_MEM_IDX_0);
        adc_values[1] = DL_ADC12_getMemResult(ADC0, DL_ADC12_MEM_IDX_1);
        
        uint16_t x_raw = adc_values[0];
        uint16_t y_raw = adc_values[1];
        uint16_t dac_value = JOY_CENTER;
        
        if ((x_raw > JOY_CENTER + DEADZONE || x_raw < JOY_CENTER - DEADZONE)) {
            dac_value = x_raw;
        }
        
        DL_DAC12_output12(DAC0, dac_value);
        
        UART_SendString("ADC X: ");
        UART_SendNumber(x_raw);
        UART_SendString(" Y: ");
        UART_SendNumber(y_raw);
        UART_SendString(" | DAC: ");
        UART_SendNumber(dac_value);
        UART_SendString("\r\n");
        
        delay_ms(100);
    }
}
