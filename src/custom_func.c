/*_____ I N C L U D E S ____________________________________________________*/
#include <string.h>

#include "misc_config.h"
#include "custom_func.h"
#include "retarget.h"
#include "isp_project_config.h"
#include "hal/isp/ra6m3_isp.h"
#include "hal/device/ra6m3_board.h"

/*_____ D E C L A R A T I O N S ____________________________________________*/

volatile struct flag_32bit flag_PROJ_CTL;
#define FLAG_PROJ_TIMER_PERIOD_1000MS                     (flag_PROJ_CTL.bit0)
#define FLAG_PROJ_TIMER_PERIOD_500MS                      (flag_PROJ_CTL.bit1)

static APP_STATUS_T g_AppStatus;
static unsigned char flag_gpio;

/*_____ D E F I N I T I O N S ______________________________________________*/

volatile unsigned long counter_tick = 0UL;
static unsigned short timer_500ms_counter;
static unsigned short timer_1000ms_counter;

/*_____ M A C R O S ________________________________________________________*/

/*_____ F U N C T I O N S __________________________________________________*/

unsigned long get_tick(void)
{
    return (counter_tick);
}

void set_tick(unsigned long t)
{
    unsigned long irq_state;

    irq_state = Ra6m3BoardIrqSave();
    counter_tick = t;
    Ra6m3BoardIrqRestore(irq_state);
}

void tick_counter(void)
{
    counter_tick++;
}

void tmr_1ms_IRQ(void)
{
    tick_counter();

    /* Keep periodic dividers independent of the wrapping millisecond count. */
    timer_500ms_counter++;
    if (timer_500ms_counter >= 500U)
    {
        timer_500ms_counter = 0U;
        FLAG_PROJ_TIMER_PERIOD_500MS = 1U;
    }
    timer_1000ms_counter++;
    if (timer_1000ms_counter >= 1000U)
    {
        timer_1000ms_counter = 0U;
        FLAG_PROJ_TIMER_PERIOD_1000MS = 1U;
    }
}

void LED_Toggle(void)
{
    if (!g_AppStatus.initialized || g_AppStatus.led_error)
    {
        return;
    }
    flag_gpio = (unsigned char)!flag_gpio;
    if (!Ra6m3BoardLedWrite(flag_gpio))
    {
        g_AppStatus.led_error = 1U;
    }
}

void loop(void)
{
    int ret;
    unsigned long irq_state;
    unsigned char timer_period_500ms;
    unsigned char timer_period_1000ms;

    if (!g_AppStatus.initialized)
    {
        return;
    }
    IspProjectPoll();
    /* Atomically consume the flags; an IRQ after restore remains pending.
     * UART formatting and GPIO work execute outside this short critical section.
     */
    irq_state = Ra6m3BoardIrqSave();
    timer_period_500ms = FLAG_PROJ_TIMER_PERIOD_500MS;
    timer_period_1000ms = FLAG_PROJ_TIMER_PERIOD_1000MS;
    FLAG_PROJ_TIMER_PERIOD_500MS = 0U;
    FLAG_PROJ_TIMER_PERIOD_1000MS = 0U;
    Ra6m3BoardIrqRestore(irq_state);

    if (timer_period_500ms)
    {
        LED_Toggle();
    }
    if (RA6M3_BOOT_LOG_ENABLE && RA6M3_LOG_ENABLE && timer_period_1000ms && !g_AppStatus.log_error)
    {
        ret = tiny_printf("ALIVE tick=%lu ms | LED command=%u error=%u\r\n", get_tick(),
                          (unsigned int)flag_gpio, (unsigned int)g_AppStatus.led_error);
        if (ret < 1)
        {
            g_AppStatus.log_error = 1U;
        }
    }
}

int SendChar(unsigned char ch)
{
    return Ra6m3BoardLogPutChar(ch);
}

void hardware_init(void)
{
    int ret;
    unsigned long irq_state;

    irq_state = Ra6m3BoardIrqSave();
    FLAG_PROJ_TIMER_PERIOD_1000MS = 0U;
    FLAG_PROJ_TIMER_PERIOD_500MS = 0U;
    counter_tick = 0UL;
    timer_500ms_counter = 0U;
    timer_1000ms_counter = 0U;
    Ra6m3BoardIrqRestore(irq_state);
    memset(&g_AppStatus, 0, sizeof(g_AppStatus));
    flag_gpio = 0U;
    if (!Ra6m3BoardInit())
    {
        g_AppStatus.init_error = 1U;
        return;
    }
    g_AppStatus.initialized = 1U;
#if RA6M3_BOOT_LOG_ENABLE
    /* Independent diagnostic identity is visible before ISP/installed-image checks. */
    ret = tiny_printf("RA6 XBOOT | Xmodem Boot | SCI7 115200 TX=P613 J23-2 | page=128 faci=atomic1\r\n");
    if (ret < 1)
    {
        g_AppStatus.log_error = 1U;
    }
#endif
    IspProjectInit();
    if (!IspProjectReady())
    {
        g_AppStatus.initialized = 0U;
        g_AppStatus.init_error = 1U;
        if (RA6M3_BOOT_LOG_ENABLE && RA6M3_LOG_ENABLE)
        {
            (void)tiny_printf("ISP initialization failed; check FSP/link configuration\r\n");
        }
        return;
    }
    if (RA6M3_BOOT_LOG_ENABLE && RA6M3_LOG_ENABLE)
    {
        ret = tiny_printf("RA6M3 serial ISP ready | SCI7 Log 115200 8-N-1\r\n");
        if (ret >= 1)
        {
            ret = tiny_printf("LOG TX P613 J23-2 | RX P614 J23-1\r\n");
        }
        if (ret < 1)
        {
            g_AppStatus.log_error = 1U;
        }
    }
}

const APP_STATUS_T *AppStatusGet(void)
{
    return &g_AppStatus;
}
