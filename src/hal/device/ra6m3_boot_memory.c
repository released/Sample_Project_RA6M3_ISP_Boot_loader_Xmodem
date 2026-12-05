/*_____ I N C L U D E S ____________________________________________________*/
#include "ra6m3_boot_memory.h"

/*_____ D E C L A R A T I O N S ____________________________________________*/

/*_____ D E F I N I T I O N S ______________________________________________*/

/*_____ M A C R O S ________________________________________________________*/

/*_____ F U N C T I O N S __________________________________________________*/
void Ra6m3BootCopyWords(volatile uint32_t *destination,
                       const uint32_t *source, size_t word_count)
{
    size_t at;

    /* Volatile stores prevent lowering this pre-runtime loop into RAM memcpy. */
    for (at = 0U; at < word_count; ++at)
    {
        destination[at] = source[at];
    }
}
