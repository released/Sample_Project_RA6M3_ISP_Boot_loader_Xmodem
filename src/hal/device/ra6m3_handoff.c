/*_____ I N C L U D E S ____________________________________________________*/
#include "hal_data.h"
#include "isp_project_config.h"
#include "ra6m3_isp.h"
#include "ra6m3_image_layout.h"

/*_____ D E C L A R A T I O N S ____________________________________________*/
static volatile uint32_t *const g_cookie = (volatile uint32_t *)RA6M3_IMAGE_HANDOFF_ADDRESS;

/*_____ D E F I N I T I O N S ______________________________________________*/
#define RA6M3_COOKIE_MAGIC (0x41364852UL)
#define RA6M3_APP_ENTRY (0x41505052UL)

/*_____ M A C R O S ________________________________________________________*/

/*_____ F U N C T I O N S __________________________________________________*/
void Ra6m3RequestReset(unsigned long reason)
{
    __disable_irq();
    g_cookie[0] = 0U;
    g_cookie[1] = (uint32_t)reason;
    g_cookie[2] = ~(uint32_t)reason;
    g_cookie[3] = ~RA6M3_COOKIE_MAGIC;
    __DMB();
    g_cookie[0] = RA6M3_COOKIE_MAGIC;
    __DSB();
    NVIC_SystemReset();
}

unsigned char Ra6m3TakeBootRequest(void)
{
    unsigned char enter;

    enter = 0U;
    /* Cold/external reset never trusts possibly retained or uninitialized RAM. */
    if (R_SYSTEM->RSTSR1_b.SWRF && !R_SYSTEM->RSTSR0_b.PORF &&
        g_cookie[0] == RA6M3_COOKIE_MAGIC && g_cookie[3] == ~RA6M3_COOKIE_MAGIC &&
        g_cookie[1] == RA6M3_RESET_ENTER && g_cookie[2] == ~RA6M3_RESET_ENTER)
    {
        enter = 1U;
    }
    g_cookie[0] = 0U;
    __DMB();
    /* Reset-source bits are sticky; consume them with the one-shot request. */
    R_SYSTEM->RSTSR0 = 0U;
    R_SYSTEM->RSTSR1 = 0U;
    R_SYSTEM->RSTSR2 = 0U;
    return enter;
}

unsigned char Ra6m3AppEntryValid(void)
{
    unsigned char valid;

    valid = (unsigned char)(g_cookie[0] == RA6M3_COOKIE_MAGIC &&
        g_cookie[1] == RA6M3_APP_ENTRY && g_cookie[2] == ~RA6M3_APP_ENTRY &&
        g_cookie[3] == ~RA6M3_COOKIE_MAGIC);
    g_cookie[0] = 0U;
    __DMB();
    return valid;
}

#if defined(ISP_DEVICE_BOOT)
static void __attribute__((naked, noreturn)) JumpToReset(uint32_t stack __attribute__((unused)),
                                                       uint32_t entry __attribute__((unused)))
{
    __asm volatile(
        "msr msp, r0\n"
        "movs r2, #0\n"
        "msr control, r2\n"
        "msr basepri, r2\n"
        "msr faultmask, r2\n"
        "isb\n"
        "cpsie i\n"
        "bx r1\n");
}

void Ra6m3LaunchApp(void)
{
    const uint32_t *vectors;
    unsigned long at;

    __disable_irq();
    Ra6m3BusStop();
    (void)R_GPT_Close(&g_timer_tick_ctrl);
    (void)R_SCI_UART_Close(&g_uart_log_ctrl);
    SysTick->CTRL = 0U;
    SysTick->LOAD = 0U;
    SysTick->VAL = 0U;
    for (at = 0UL; at < 3UL; ++at)
    {
        NVIC->ICER[at] = 0xFFFFFFFFUL;
        NVIC->ICPR[at] = 0xFFFFFFFFUL;
    }
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk | SCB_ICSR_PENDSVCLR_Msk;
#if BSP_FEATURE_BSP_HAS_SP_MON
    /* The App owns a different stack. Release the Boot bounds before changing
     * MSP; PRIMASK cannot suppress the resulting stack-monitor NMI. Leave the
     * registers writable, as at reset, for FSP SystemInit to install App bounds.
     */
    R_MPU_SPMON->SP[0].PT = 0xA500U;
    R_MPU_SPMON->SP[1].PT = 0xA500U;
    R_MPU_SPMON->SP[0].CTL = 0U;
    R_MPU_SPMON->SP[1].CTL = 0U;
#endif
    g_cookie[0] = 0U;
    g_cookie[1] = RA6M3_APP_ENTRY;
    g_cookie[2] = ~RA6M3_APP_ENTRY;
    g_cookie[3] = ~RA6M3_COOKIE_MAGIC;
    __DMB();
    g_cookie[0] = RA6M3_COOKIE_MAGIC;
    vectors = (const uint32_t *)(RA6M3_IMAGE_APP_START + RA6M3_IMAGE_VECTOR_OFFSET);
    SCB->VTOR = (uint32_t)(uintptr_t)vectors;
    __set_FPSCR(0U);
    FPU->FPCCR = FPU_FPCCR_ASPEN_Msk | FPU_FPCCR_LSPEN_Msk;
    __DSB();
    __ISB();
    JumpToReset(vectors[0], vectors[1]);
}
#endif
