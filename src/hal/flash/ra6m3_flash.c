/*_____ I N C L U D E S ____________________________________________________*/
#include "hal_data.h"
#include "isp_project_config.h"
#include "ra6m3_isp.h"
#include "ra6m3_page_writer.h"
#include "ra6m3_board.h"
#include "retarget.h"

/*_____ D E C L A R A T I O N S ____________________________________________*/
static Ra6m3PageWriter g_writer;
static unsigned char g_flash_ready;
static unsigned char g_flash_fault;
static unsigned char g_session;
static unsigned long g_next_erase;
static uint32_t g_ram_vectors[128] __attribute__((aligned(512)));

/*_____ D E F I N I T I O N S ______________________________________________*/

/*_____ M A C R O S ________________________________________________________*/

/*_____ F U N C T I O N S __________________________________________________*/
static void __attribute__((section(".ram_from_flash"), noinline)) RamFault(void)
{
    __disable_irq();
    for (;;)
    {
        __NOP();
    }
}

/* Boot diagnostic first-failure capture. All readers/writers are foreground. */
typedef struct
{
    unsigned long address;
    unsigned long size;
    unsigned long fsp_error;
    unsigned long fstatr;
    unsigned long fastat;
    unsigned long fentryr;
    unsigned long next_erase;
    unsigned long tick_ms;
    unsigned long fclk_hz;
    unsigned char source_head[8];
    unsigned char operation;
    unsigned char api_called;
    unsigned char source_valid;
    unsigned char valid;
    unsigned char printed;
    unsigned char log_failed;
} FlashDiagnostic;

static FlashDiagnostic g_flash_diagnostic;
static unsigned long g_raw_fstatr;
static unsigned long g_raw_fastat;
static unsigned long g_raw_fentryr;
static unsigned long g_raw_previous_error;
static unsigned long g_raw_fcmdr;
static unsigned long g_raw_fsaddr;
static unsigned long g_raw_source;
static unsigned long g_raw_destination;
static unsigned long g_raw_remaining;
static unsigned long g_command_stage;
static unsigned long g_command_words;
static unsigned long g_command_value;
static unsigned char g_command_observed;
static unsigned char g_raw_valid;

void __attribute__((section(".ram_from_flash"), noinline)) Ra6m3FlashDiagnosticRaw(unsigned long previous_error)
{
    if (!g_raw_valid)
    {
        /* Called by the project-local FSP before command-lock recovery clears flags.
         * No UART, clock query, allocation or Flash-resident helper is used here.
         */
        g_raw_fstatr = R_FACI_HP->FSTATR;
        g_raw_fastat = R_FACI_HP->FASTAT;
        g_raw_fentryr = R_FACI_HP->FENTRYR;
        g_raw_fcmdr = R_FACI_HP->FCMDR;
        g_raw_fsaddr = R_FACI_HP->FSADDR;
        g_raw_source = g_flash_ctrl.source_start_address;
        g_raw_destination = g_flash_ctrl.dest_end_address;
        g_raw_remaining = g_flash_ctrl.operations_remaining;
        if (!g_command_observed)
        {
            g_command_stage = 255UL;
            g_command_words = 0UL;
            g_command_value = 0UL;
        }
        g_raw_previous_error = previous_error;
        g_raw_valid = 1U;
    }
}

void __attribute__((section(".ram_from_flash"), noinline)) Ra6m3FlashDiagnosticCommand(
    unsigned long stage, unsigned long words, unsigned long value, unsigned long previous_error)
{
    if (!g_raw_valid)
    {
        g_command_stage = stage;
        g_command_words = words;
        g_command_value = value;
        g_command_observed = 1U;
        Ra6m3FlashDiagnosticRaw(previous_error);
    }
}

static void CaptureFlashFailure(unsigned char operation, unsigned long address,
                                unsigned long size, fsp_err_t result,
                                unsigned char api_called, const unsigned char *bytes)
{
    unsigned short at;

    if (g_flash_diagnostic.valid)
    {
        return;
    }
    g_flash_diagnostic.address = address;
    g_flash_diagnostic.size = size;
    g_flash_diagnostic.fsp_error = (unsigned long)result;
    /* FSP may already have reset/cleared FACI. These are post-return values. */
    g_flash_diagnostic.fstatr = R_FACI_HP->FSTATR;
    g_flash_diagnostic.fastat = R_FACI_HP->FASTAT;
    g_flash_diagnostic.fentryr = R_FACI_HP->FENTRYR;
    g_flash_diagnostic.next_erase = g_next_erase;
    g_flash_diagnostic.tick_ms = Ra6m3BoardMillis();
    g_flash_diagnostic.fclk_hz = R_FSP_SystemClockHzGet(FSP_PRIV_CLOCK_FCLK);
    g_flash_diagnostic.operation = operation;
    g_flash_diagnostic.api_called = api_called;
    g_flash_diagnostic.source_valid = (unsigned char)(bytes != 0);
    for (at = 0U; at < 8U; ++at)
    {
        g_flash_diagnostic.source_head[at] = bytes ? bytes[at] : 0U;
    }
    g_flash_diagnostic.valid = 1U;
}

#if RA6M3_BOOT_LOG_ENABLE
static const char *FlashResultName(unsigned long result)
{
    switch ((fsp_err_t)result)
    {
        case FSP_ERR_TIMEOUT:
            return "TIMEOUT";
        case FSP_ERR_WRITE_FAILED:
            return "WRITE_FAILED";
        case FSP_ERR_CMD_LOCKED:
            return "CMD_LOCKED";
        case FSP_ERR_PE_FAILURE:
            return "PE_FAILURE";
        case FSP_ERR_IN_USE:
            return "IN_USE";
        case FSP_ERR_INVALID_ADDRESS:
            return "INVALID_ADDRESS";
        case FSP_ERR_INVALID_SIZE:
            return "INVALID_SIZE";
        default:
            return "OTHER";
    }
}
#endif

void Ra6m3FlashDiagnosticPoll(void)
{
#if RA6M3_BOOT_LOG_ENABLE
    const char *operation;
    const char *result_name;
    int ret;

    if (!g_flash_diagnostic.valid || g_flash_diagnostic.printed)
    {
        return;
    }
    /* Never retry a failed UART log, recurse, or repeat a physical operation. */
    g_flash_diagnostic.printed = 1U;
    operation = g_flash_diagnostic.operation == 1U ? "WRITE" :
                (g_flash_diagnostic.operation == 2U ? "ERASE" : "ADAPTER");
    result_name = g_flash_diagnostic.api_called ?
                  FlashResultName(g_flash_diagnostic.fsp_error) : "NOT_CALLED";
    ret = tiny_printf("RA6 FLASH_FAIL op=%s addr=0x%08lX size=%lu fsp=%lu(%s) tick=%lu\r\n",
                      operation, g_flash_diagnostic.address, g_flash_diagnostic.size,
                      g_flash_diagnostic.fsp_error, result_name, g_flash_diagnostic.tick_ms);
    if (ret < 1)
    {
        g_flash_diagnostic.log_failed = 1U;
        return;
    }
    if (g_raw_valid)
    {
        ret = tiny_printf("RA6 FLASH_PRESTOP observed=1 prior=%lu FSTATR=0x%08lX FASTAT=0x%02lX FENTRYR=0x%04lX\r\n",
                          g_raw_previous_error, g_raw_fstatr, g_raw_fastat, g_raw_fentryr);
    }
    else
    {
        ret = tiny_printf("RA6 FLASH_PRESTOP observed=0\r\n");
    }
    if (ret < 1)
    {
        g_flash_diagnostic.log_failed = 1U;
        return;
    }
    if (g_raw_valid)
    {
        ret = tiny_printf("RA6 FLASH_CMD stage=%lu words=%lu value=0x%04lX FCMDR=0x%04lX FSADDR=0x%08lX\r\n",
                          g_command_stage, g_command_words, g_command_value,
                          g_raw_fcmdr, g_raw_fsaddr);
        if (ret < 1)
        {
            g_flash_diagnostic.log_failed = 1U;
            return;
        }
        ret = tiny_printf("RA6 FLASH_CURSOR source=0x%08lX dest=0x%08lX remaining=%lu\r\n",
                          g_raw_source, g_raw_destination, g_raw_remaining);
        if (ret < 1)
        {
            g_flash_diagnostic.log_failed = 1U;
            return;
        }
    }
    ret = tiny_printf("RA6 FLASH_POST FSTATR=0x%08lX FASTAT=0x%02lX FENTRYR=0x%04lX\r\n",
                      g_flash_diagnostic.fstatr, g_flash_diagnostic.fastat,
                      g_flash_diagnostic.fentryr);
    if (ret < 1)
    {
        g_flash_diagnostic.log_failed = 1U;
        return;
    }
    ret = tiny_printf("RA6 FLASH_CONTEXT next_erase=0x%08lX FCLK=%lu source_head8=[",
                      g_flash_diagnostic.next_erase, g_flash_diagnostic.fclk_hz);
    if (ret >= 1 && g_flash_diagnostic.source_valid)
    {
        ret = tiny_printf("%02X %02X %02X %02X %02X %02X %02X %02X",
                          (unsigned int)g_flash_diagnostic.source_head[0], (unsigned int)g_flash_diagnostic.source_head[1],
                          (unsigned int)g_flash_diagnostic.source_head[2], (unsigned int)g_flash_diagnostic.source_head[3],
                          (unsigned int)g_flash_diagnostic.source_head[4], (unsigned int)g_flash_diagnostic.source_head[5],
                          (unsigned int)g_flash_diagnostic.source_head[6], (unsigned int)g_flash_diagnostic.source_head[7]);
    }
    if (ret >= 1)
    {
        ret = tiny_printf("]\r\n");
    }
    if (ret < 1)
    {
        g_flash_diagnostic.log_failed = 1U;
    }
#endif
}

/* Boot diagnostic foreground progress, after the Flash API leaves PE mode. */
static unsigned long g_page_diagnostic_count;
static unsigned char g_page_diagnostic_log_failed;
#if RA6M3_BOOT_LOG_ENABLE
static unsigned char g_page_diagnostic_uart[ISP_DIAGNOSTIC_BYTES];
#endif

static void PageDiagnosticComplete(unsigned long address, unsigned long started)
{
#if RA6M3_BOOT_LOG_ENABLE
    unsigned long completed;
    int ret;

    completed = Ra6m3BoardMillis();
    ++g_page_diagnostic_count;
    if (g_page_diagnostic_log_failed)
    {
        return;
    }
    Ra6m3BusDiagnostics(g_page_diagnostic_uart);
    ret = tiny_printf("RA6 PAGE n=%lu addr=0x%08lX len=128 dt=%lu tick=%lu rxerr=%lu drop=%lu\r\n",
                      g_page_diagnostic_count, address,
                      (unsigned long)(completed - started), completed,
                      IspRead32(g_page_diagnostic_uart + 4U),
                      IspRead32(g_page_diagnostic_uart + 8U));
    if (ret < 1)
    {
        g_page_diagnostic_log_failed = 1U;
    }
#else
    (void)address;
    (void)started;
#endif
}

static unsigned char ProgramPage(void *context, unsigned long address, const unsigned char *bytes)
{
    fsp_err_t result;
    unsigned long started = 0UL;

    (void)context;
    if (!g_flash_ready || g_flash_fault || !g_session ||
        address < RA6M3_IMAGE_APP_START || address >= RA6M3_IMAGE_RESERVED_START ||
        (address & 127UL) || ((uintptr_t)bytes & 3U) ||
        (uintptr_t)bytes < RA6M3_IMAGE_RAM_START ||
        (uintptr_t)bytes > RA6M3_IMAGE_STACK_END - RA6M3_IMAGE_WRITE_SIZE)
    {
        CaptureFlashFailure(3U, address, RA6M3_IMAGE_WRITE_SIZE, FSP_SUCCESS, 0U, 0);
        return 0U;
    }
    /* Active IRQ vectors, their complete code/constant closure and the FSP PE
     * chain live in RAM. Keep IIC/SCI/tick service running during Code Flash PE.
     */
#if RA6M3_BOOT_LOG_ENABLE
    started = Ra6m3BoardMillis();
#endif
    result = R_FLASH_HP_Write(&g_flash_ctrl, (uint32_t)(uintptr_t)bytes,
                              (uint32_t)address, RA6M3_IMAGE_WRITE_SIZE);
    if (result != FSP_SUCCESS)
    {
        CaptureFlashFailure(1U, address, RA6M3_IMAGE_WRITE_SIZE, result, 1U, bytes);
        g_flash_fault = 1U;
        return 0U;
    }
    PageDiagnosticComplete(address, started);
    return 1U;
}

unsigned char Ra6m3FlashInit(void)
{
    const uint32_t *vectors;
    uint32_t used;
    uint32_t at;
    unsigned long irq;

    if (g_flash_ready || R_FSP_SystemClockHzGet(FSP_PRIV_CLOCK_FCLK) < 20000000UL ||
        R_FSP_SystemClockHzGet(FSP_PRIV_CLOCK_FCLK) > 60000000UL ||
        g_flash_cfg.data_flash_bgo || R_FLASH_HP_Open(&g_flash_ctrl, &g_flash_cfg) != FSP_SUCCESS)
    {
        return 0U;
    }
    vectors = (const uint32_t *)(uintptr_t)SCB->VTOR;
    used = 16U + VECTOR_DATA_IRQ_COUNT;
    if (used > RA6M3_IMAGE_VECTOR_COUNT)
    {
        return 0U;
    }
    irq = Ra6m3BoardIrqSave();
    for (at = 0U; at < 128U; ++at)
    {
        g_ram_vectors[at] = (at < used) ? vectors[at] : 0U;
        if (at >= 2U && at < 16U && g_ram_vectors[at])
        {
            g_ram_vectors[at] = (uint32_t)(uintptr_t)RamFault;
        }
        if (at >= 16U && g_ram_vectors[at] &&
            (g_ram_vectors[at] < RA6M3_IMAGE_RAM_START ||
             g_ram_vectors[at] >= RA6M3_IMAGE_STACK_END || !(g_ram_vectors[at] & 1U)))
        {
            Ra6m3BoardIrqRestore(irq);
            return 0U;
        }
    }
    SCB->VTOR = (uint32_t)(uintptr_t)g_ram_vectors;
    __DSB();
    __ISB();
    Ra6m3BoardIrqRestore(irq);
    g_flash_ready = 1U;
    g_next_erase = RA6M3_IMAGE_APP_START;
    return 1U;
}

unsigned char Ra6m3FlashErase(unsigned long address)
{
    fsp_err_t result;

    if (!g_flash_ready || g_flash_fault || address < RA6M3_IMAGE_APP_START ||
        address >= RA6M3_IMAGE_RESERVED_START || (address & (RA6M3_IMAGE_ERASE_SIZE - 1UL)))
    {
        return 0U;
    }
    if (address == RA6M3_IMAGE_APP_START)
    {
        /* A new validated START reaches this callback at its first WRITE. */
        Ra6m3PageWriterBegin(&g_writer, ProgramPage, 0);
        g_session = 1U;
        g_next_erase = address;
    }
    if (!g_session || address != g_next_erase)
    {
        CaptureFlashFailure(3U, address, RA6M3_IMAGE_ERASE_SIZE, FSP_SUCCESS, 0U, 0);
        g_flash_fault = 1U;
        Ra6m3PageWriterCancel(&g_writer);
        return 0U;
    }
    result = R_FLASH_HP_Erase(&g_flash_ctrl, (uint32_t)address, 1U);
    if (result != FSP_SUCCESS)
    {
        CaptureFlashFailure(2U, address, RA6M3_IMAGE_ERASE_SIZE, result, 1U, 0);
        g_flash_fault = 1U;
        Ra6m3PageWriterCancel(&g_writer);
        return 0U;
    }
    g_next_erase += RA6M3_IMAGE_ERASE_SIZE;
    return 1U;
}

unsigned char Ra6m3FlashWrite(unsigned long address, const unsigned char *bytes)
{
    unsigned char result;

    result = (unsigned char)(g_flash_ready && !g_flash_fault && g_session &&
                             Ra6m3PageWriterPut(&g_writer, address, bytes));
    if (!result && !g_flash_diagnostic.valid)
    {
        CaptureFlashFailure(3U, address, 4UL, FSP_SUCCESS, 0U, 0);
    }
    return result;
}

unsigned char Ra6m3FlashFlush(void)
{
    if (g_flash_fault)
    {
        return 0U;
    }
    return (unsigned char)(!g_session || Ra6m3PageWriterFlush(&g_writer));
}

void Ra6m3FlashCancel(void)
{
    Ra6m3PageWriterCancel(&g_writer);
    g_session = 0U;
}

void Ra6m3FlashDiagnosticReset(void)
{
    memset(&g_flash_diagnostic, 0, sizeof(g_flash_diagnostic));
    g_raw_valid = 0U;
    g_command_stage = 255UL;
    g_command_words = 0UL;
    g_command_value = 0UL;
    g_command_observed = 0U;
    g_page_diagnostic_count = 0UL;
    g_page_diagnostic_log_failed = 0U;
}
