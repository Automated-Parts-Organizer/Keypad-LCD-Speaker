#include "xmc_uart.h"
#include "xmc_gpio.h"
#include <stdbool.h>
#include <stdint.h>

// P2.14 - TX
// P2.15 - RX

#define UART_CHANNEL   XMC_UART1_CH0
#define UART_TX_PORT   XMC_GPIO_PORT2
#define UART_TX_PIN    14U
#define UART_RX_PORT   XMC_GPIO_PORT2
#define UART_RX_PIN    15U
#define UART_RX_DX0C   2U  // P2.15 maps to U1C0.DX0C

volatile uint8_t rx_byte;
volatile bool rx_ready;

void USIC1_0_IRQHandler(void)
{
    const uint32_t rx_flags =
        XMC_UART_CH_STATUS_FLAG_RECEIVE_INDICATION |
        XMC_UART_CH_STATUS_FLAG_ALTERNATIVE_RECEIVE_INDICATION;

    if (XMC_UART_CH_GetStatusFlag(UART_CHANNEL) & rx_flags) {
        uint8_t byte = (uint8_t)XMC_UART_CH_GetReceivedData(UART_CHANNEL);
        XMC_UART_CH_ClearStatusFlag(UART_CHANNEL, rx_flags);

        if (!rx_ready) {
            rx_byte = byte;
            rx_ready = true;
        }
    }
}

bool UART1_TryReadChar(char *out)
{
    if (!rx_ready) return false;

    *out = (char)rx_byte;
    rx_ready = false;
    return true;
}

void UART1_Init(uint32_t baudrate) {
    XMC_UART_CH_CONFIG_t uart_config = {
        .baudrate     = baudrate,
        .data_bits    = 8U,
        .frame_length = 8U,
        .stop_bits    = 1U,
        .oversampling = 16U,
        .parity_mode  = XMC_USIC_CH_PARITY_MODE_NONE
    };

    // Configure RX pin with pull-up (UART idles HIGH; prevents false framing if unplugged)
    XMC_GPIO_SetMode(UART_RX_PORT, UART_RX_PIN, XMC_GPIO_MODE_INPUT_PULL_UP);

    // Initialize and start USIC1_CH0 before routing TX pin to ALT2
    XMC_UART_CH_Init(UART_CHANNEL, &uart_config);
    XMC_UART_CH_SetInputSource(UART_CHANNEL, XMC_UART_CH_INPUT_RXD, UART_RX_DX0C); // changes hardware multiplexer to listen to P2.15 and not P0.4 by default
    XMC_UART_CH_Start(UART_CHANNEL); // puts USIC_CH0 into ASC (Asynchronous Serial Channel / UART) mode

        XMC_UART_CH_SetInterruptNodePointer(UART_CHANNEL, 0U);
    XMC_UART_CH_ClearStatusFlag(UART_CHANNEL,
        XMC_UART_CH_STATUS_FLAG_RECEIVE_INDICATION |
        XMC_UART_CH_STATUS_FLAG_ALTERNATIVE_RECEIVE_INDICATION);

    NVIC_ClearPendingIRQ(USIC1_0_IRQn);
    NVIC_SetPriority(USIC1_0_IRQn, 4U);
    NVIC_EnableIRQ(USIC1_0_IRQn);

    XMC_UART_CH_EnableEvent(UART_CHANNEL,
        XMC_UART_CH_EVENT_STANDARD_RECEIVE |
        XMC_UART_CH_EVENT_ALTERNATIVE_RECEIVE);

    // Route P2.14 to U1C0.DOUT0 (ALT2)
    XMC_GPIO_SetMode(UART_TX_PORT, UART_TX_PIN, XMC_GPIO_MODE_OUTPUT_PUSH_PULL_ALT2);
}

void UART1_SendByte(uint8_t byte) {
    XMC_UART_CH_Transmit(UART_CHANNEL, byte);
}

void UART1_SendString(const char *str) {
    while (*str != '\0') {
        XMC_UART_CH_Transmit(UART_CHANNEL, (uint8_t)(*str++));
    }
}

bool UART1_HasData(void) {
    uint32_t flags = XMC_UART_CH_GetStatusFlag(UART_CHANNEL);
    return (flags & (XMC_UART_CH_STATUS_FLAG_RECEIVE_INDICATION |
                     XMC_UART_CH_STATUS_FLAG_ALTERNATIVE_RECEIVE_INDICATION)) != 0U;
}

uint8_t UART1_ReadByte(void) {
    XMC_UART_CH_ClearStatusFlag(UART_CHANNEL,
        XMC_UART_CH_STATUS_FLAG_RECEIVE_INDICATION |
        XMC_UART_CH_STATUS_FLAG_ALTERNATIVE_RECEIVE_INDICATION);
    return (uint8_t)XMC_UART_CH_GetReceivedData(UART_CHANNEL);
}