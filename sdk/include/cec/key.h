/* cec/key.h - module KEY: key codes, events, key state. Key events arrive through cec_app_cb_t.key(type, key). */
#ifndef CEC_KEY_H
#define CEC_KEY_H
#include "../cec_dock.h"

#define CEC_MOD_KEY  CEC_FOURCC('K', 'E', 'Y', ' ')
#define CEC_KEY_VER  1u

#ifndef CEC_HOST
enum {
    K_SIDE_A = 0x00, K_SIDE_B = 0x01, K_VM = 0x02, K_AB = 0x03, K_LEFT = 0x04, K_RIGHT = 0x05,
    K_MENU = 0x06, K_UP = 0x07, K_DOWN = 0x08, K_EXIT = 0x09, K_1 = 0x0A, K_2 = 0x0B, K_3 = 0x0C,
    K_STAR = 0x0D, K_4 = 0x0E, K_5 = 0x0F, K_6 = 0x10, K_0 = 0x11, K_7 = 0x12, K_8 = 0x13,
    K_9 = 0x14, K_HASH = 0x15,
    K_ENC_CW = 0x40, K_ENC_CCW = 0x41,
};
#define EV_PRESS   0x10       /* short press (delivered at release, like the Dock UI) */
#define EV_REPEAT  0x20       /* UP/DOWN/LEFT/RIGHT held */
#define EV_LONG    0x40       /* long press (EXIT long = forced quit of an app, not delivered) */
#define EV_RELEASE 0x80
#define EV_ENC     0x01       /* encoder step: key = K_ENC_CW / K_ENC_CCW */
#endif
#define K_PTT      0x30       /* either PTT key: EV_PRESS when pressed, EV_RELEASE when released */

typedef struct {
    cec_mod_hdr_t h;
    bool (*down)(uint8_t key);            /* current state of a key (K_PTT too) */
    int  (*digit)(uint8_t key);           /* 0..9 for K_0..K_9, -1 otherwise */
    char (*dtmf_char)(uint8_t key);       /* '0'..'9', '*', '#', 0 */
    void (*beep)(void);                   /* the radio's key beep (if the user has it on) */
    /* --- version 1 ends here --- */
} cec_key_t;

#endif
