/* cec/uart.h - module UART: the programming cable (UART4) and the Bluetooth module (USART1). Needs CEC_P_UART.
   Exclusive while open: the Dock's CAT / programming protocol on that port pauses. Closed when the app ends. */
#ifndef CEC_UART_H
#define CEC_UART_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_UART  CEC_FOURCC('U', 'A', 'R', 'T')
#define CEC_UART_VER  2u

typedef struct {
    cec_mod_hdr_t h;
    /* rxbuf / txbuf: rings in the app's RAM (NULL rx = the Dock's 1 KB ring, NULL tx = blocking writes). 0 ok, < 0 error */
    int  (*open)(int port, uint32_t baud, void *rxbuf, uint32_t rxlen, void *txbuf, uint32_t txlen);
    void (*close)(int port);                                            /* release the port: the Dock's CAT / programming protocol returns */
    int  (*available)(int port);                                        /* bytes waiting to be read */
    int  (*read)(int port, void *buf, int n);          /* non-blocking */
    int  (*write)(int port, const void *buf, int n);                    /* send n bytes: with a TX ring queues what fits and returns that count */
    int  (*tx_free)(int port);                                          /* free bytes in the TX ring */
    void (*set_baud)(int port, uint32_t baud);         /* 1200 .. 921600 */
    /* --- version 1 ends here --- */
    /* version 2 (Dock 1.7, work38): the Dock's FT-817 CAT while the app owns the port - a PC program keeps tuning / reading the
       radio through the app's own protocol (PC Audio, CEC Remote: A5 'C' + 5 bytes). f5: one 5 byte frame (the Dock's
       extensions too: 0xDB reads up to 256 bytes, 0xDC writes; not 0xDD blocks, not restart / install / app control writes
       to 13131 - those answer 0x56). The reply bytes (an FT-817 answer: 1..5 bytes, 0xDB: n + 3) go into reply (max bytes).
       Returns their count, -1 not the app's port / a 0xDD frame. Call it from the app's tick or key callbacks. */
    int  (*cat)(int port, const void *f5, void *reply, int max);
    /* --- version 2 ends here --- */
} cec_uart_t;

#endif
