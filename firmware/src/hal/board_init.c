#include <avr/io.h>
#include "board.h"
#include "board_init.h"

void board_init_early(void)
{
    /* JTAG off: JTD must be written twice within four cycles (datasheet 23.8.1).
     * The JTAGEN fuse is already unprogrammed on this kit; this keeps PF4..PF7
     * usable even if the fuse is ever restored to the factory default. */
    uint8_t m = MCUCSR | (1 << JTD);
    MCUCSR = m;
    MCUCSR = m;

    /* FND off: digit select PG0..PG3 LOW (PORTC is shared with the LCD bus) */
    PORTG &= (uint8_t)~FND_SEL_MASK;
    DDRG  |= FND_SEL_MASK;
}
