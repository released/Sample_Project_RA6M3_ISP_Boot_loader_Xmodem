/*_____ I N C L U D E S ____________________________________________________*/
#include "bsp_api.h"
#include "isp_project_config.h"
#include "ra6m3_boot_memory.h"

/*_____ D E C L A R A T I O N S ____________________________________________*/
extern uint32_t g_boot_ram_base[] __asm__("__ram_from_flash$$Base");
extern uint32_t g_boot_ram_limit[] __asm__("__ram_from_flash$$Limit");
extern const uint32_t g_boot_ram_load[] __asm__("__ram_from_flash$$Load");

void __wrap_SystemInit(void);
void __real_SystemInit(void);

/*_____ D E F I N I T I O N S ______________________________________________*/

/*_____ M A C R O S ________________________________________________________*/

/*_____ F U N C T I O N S __________________________________________________*/
void __wrap_SystemInit(void)
{
    size_t words;

    /* FSP's C runtime uses libc memory helpers retained in RAM for Flash PE.
     * Load that section before SystemInit uses them to zero/copy C sections.
     * This Flash-only path uses no initialized state or libc calls.
     */
    words = ((uintptr_t)g_boot_ram_limit - (uintptr_t)g_boot_ram_base) / sizeof(uint32_t);
    Ra6m3BootCopyWords(g_boot_ram_base, g_boot_ram_load, words);
    __DSB();
    __ISB();
    __real_SystemInit();
}
