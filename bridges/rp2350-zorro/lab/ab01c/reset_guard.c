/* Isolated AB01c feasibility experiment. Use only in a fresh epio instance.
 * Keep the instruction body independent of the emulator and pad init. */
#include <apio.h>

static void assemble_guard(void) {
    APIO_ASM_INIT();
    APIO_SET_BLOCK(1);
    APIO_GPIOBASE_16();
    APIO_SET_SM(0);
    APIO_ADD_INSTR(APIO_SET_PINS(0));
    APIO_ADD_INSTR(APIO_SET_PIN_DIRS(1));
    APIO_WRAP_BOTTOM();
    /* Start disarmed. CPU acknowledges only after old work is cancelled. */
    APIO_ADD_INSTR(APIO_IRQ_SET_WAIT(0));
    APIO_ADD_INSTR(APIO_WAIT_GPIO_HIGH(43 - 16));
    APIO_ADD_INSTR(APIO_SET_PINS(1));
    APIO_ADD_INSTR(APIO_WAIT_GPIO_LOW(43 - 16));
    APIO_WRAP_TOP();
    APIO_ADD_INSTR(APIO_SET_PINS(0));
    APIO_SM_CLKDIV_SET(1, 0);
    APIO_SM_EXECCTRL_SET(0);
    APIO_SM_SHIFTCTRL_SET(0);
    APIO_SM_PINCTRL_SET(APIO_SET_BASE(46 - 16) | APIO_SET_COUNT(1));
    APIO_SM_JMP_TO_START();
    APIO_END_BLOCK();
}

#ifndef APIO_EMULATION
#error "AB01c has no reviewed physical pad or SM ownership setup"
#endif
void reset_guard_fixture(void) {
    APIO_ENABLE_GPIOS();
    APIO_ENABLE_PIOS();
    APIO_GPIO_INIT();
    APIO_GPIO_INPUT_ONLY(43);
    APIO_GPIO_OUTPUT(46, 1);
    assemble_guard();
    APIO_ENABLE_SMS(1, 1);
}
