/***********************************************************************************************************************
 * INCLUDES
 **********************************************************************************************************************/
#include "ra6m3_page_writer.h"
#include <string.h>

/***********************************************************************************************************************
 * FUNCTIONS
 **********************************************************************************************************************/
void Ra6m3PageWriterBegin(Ra6m3PageWriter *writer, Ra6m3ProgramPage program, void *context)
{
    if (writer == 0)
    {
        return;
    }
    memset(writer, 0, sizeof(*writer));
    memset(writer->page.bytes, 0xFF, sizeof(writer->page.bytes));
    writer->program = program;
    writer->context = context;
    writer->next_address = RA6M3_IMAGE_APP_START;
    writer->page_address = RA6M3_IMAGE_APP_START;
    writer->active = (unsigned char)(program != 0);
}

unsigned char Ra6m3PageWriterFlush(Ra6m3PageWriter *writer)
{
    if (writer == 0 || !writer->active || writer->failed || writer->program == 0)
    {
        return 0U;
    }
    if (!writer->used)
    {
        return 1U;
    }
    if (!writer->program(writer->context, writer->page_address, writer->page.bytes))
    {
        /* An unknown/failed physical program is never automatically repeated. */
        writer->failed = 1U;
        return 0U;
    }
    writer->used = 0U;
    writer->page_address = writer->next_address;
    memset(writer->page.bytes, 0xFF, sizeof(writer->page.bytes));
    return 1U;
}

unsigned char Ra6m3PageWriterPut(Ra6m3PageWriter *writer, unsigned long address,
                                const unsigned char *bytes)
{
    if (writer == 0 || bytes == 0 || !writer->active || writer->failed)
    {
        return 0U;
    }
    if (address < RA6M3_IMAGE_APP_START || address > RA6M3_IMAGE_RESERVED_START - 4UL ||
        (address & 3UL) || address != writer->next_address ||
        writer->used > RA6M3_IMAGE_WRITE_SIZE - 4U ||
        (!writer->used && (address & (RA6M3_IMAGE_WRITE_SIZE - 1UL))))
    {
        /* Invalid write ordering poisons this session rather than allowing a
         * caller to flush data after an unexpected address or duplicate write.
         */
        writer->failed = 1U;
        return 0U;
    }
    memcpy(writer->page.bytes + writer->used, bytes, 4U);
    writer->used += 4U;
    writer->next_address += 4UL;
    return (unsigned char)(writer->used < RA6M3_IMAGE_WRITE_SIZE || Ra6m3PageWriterFlush(writer));
}

void Ra6m3PageWriterCancel(Ra6m3PageWriter *writer)
{
    if (writer != 0)
    {
        writer->active = 0U;
        writer->used = 0U;
    }
}
