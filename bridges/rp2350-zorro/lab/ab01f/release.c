/* AB01f experimental sole writer of GPIO44. Standalone block, origin 0.
 * No owned-cycle handler attached. Do not install on a physical board. */
#ifndef APIO_EMULATION
#error "Isolated epio fixture only"
#endif
#include <apio.h>
#define EMIT(i) APIO_ADD_INSTR(i)
void release_fixture(void) {
    APIO_ENABLE_GPIOS();
    APIO_ENABLE_PIOS();
    APIO_GPIO_INIT();
    for (int p = 16; p <= 42; ++p) APIO_GPIO_INPUT_ONLY(p);
    APIO_GPIO_OUTPUT(44, 1);
    APIO_ASM_INIT();
    APIO_SET_BLOCK(1);
    APIO_GPIOBASE_16();
    APIO_SET_SM(0);
    EMIT(APIO_SET_PINS(0));         /* 0 */
    EMIT(APIO_SET_PIN_DIRS(1));
    EMIT(APIO_PULL_BLOCK);          /* only when disarmed */
    EMIT(APIO_MOV_ISR_OSR);         /* frozen page or 256 for no owner */
    APIO_WRAP_BOTTOM();
    EMIT(APIO_MOV_OSR_PINS);        /* 4: sample A16..23, D0..15, strobes */
    EMIT(APIO_OUT_NULL(24));
    EMIT(APIO_OUT_X(2));
    EMIT(APIO_SET_Y(3));
    EMIT(APIO_JMP_X_NOT_Y(10));
    EMIT(APIO_JMP(4));
    EMIT(APIO_MOV_OSR_PINS);        /* 10: check A23..19 */
    EMIT(APIO_OUT_NULL(3));
    EMIT(APIO_OUT_X(5));
    EMIT(APIO_SET_Y(29));
    EMIT(APIO_JMP_X_NOT_Y(4));
    EMIT(APIO_MOV_OSR_PINS);        /* 15: check page and lanes together */
    EMIT(APIO_OUT_X(8));
    EMIT(APIO_MOV_Y_ISR);
    EMIT(APIO_JMP_X_NOT_Y(20));
    EMIT(APIO_JMP(4));              /* owned: leave completion to responder */
    EMIT(APIO_OUT_NULL(16));        /* 20 */
    EMIT(APIO_OUT_X(2));
    EMIT(APIO_SET_Y(3));
    EMIT(APIO_JMP_X_NOT_Y(25));
    EMIT(APIO_JMP(4));
    EMIT(APIO_SET_PINS(1));         /* 25: one fresh ACK edge */
    EMIT(APIO_SET_PINS(0));
    EMIT(APIO_WAIT_GPIO_HIGH(24));
    APIO_WRAP_TOP();
    EMIT(APIO_WAIT_GPIO_HIGH(25));
    APIO_SM_CLKDIV_SET(1, 0);
    APIO_SM_EXECCTRL_SET(0);
    APIO_SM_SHIFTCTRL_SET(APIO_OUT_SHIFTDIR_R | APIO_IN_COUNT(27));
    APIO_SM_PINCTRL_SET(APIO_IN_BASE(0) | APIO_SET_BASE(28) | APIO_SET_COUNT(1));
    APIO_SM_JMP_TO_START();
    APIO_END_BLOCK();
    APIO_ENABLE_SMS(1, 1);
}
