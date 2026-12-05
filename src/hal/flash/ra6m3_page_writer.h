#ifndef RA6M3_PAGE_WRITER_H
#define RA6M3_PAGE_WRITER_H

#include "ra6m3_image_layout.h"

/***********************************************************************************************************************
 * DECLARATIONS
 **********************************************************************************************************************/
typedef unsigned char (*Ra6m3ProgramPage)(void *context, unsigned long address,
                                         const unsigned char *bytes);

typedef struct
{
    Ra6m3ProgramPage program;
    void *context;
    unsigned long next_address;
    unsigned long page_address;
    unsigned short used;
    unsigned char active;
    unsigned char failed;
    union
    {
        unsigned long words[RA6M3_IMAGE_WRITE_SIZE / 4U];
        unsigned char bytes[RA6M3_IMAGE_WRITE_SIZE];
    } page;
} Ra6m3PageWriter;

/***********************************************************************************************************************
 * FUNCTIONS
 **********************************************************************************************************************/
#ifdef __cplusplus
extern "C"
{
#endif

/* Begin is permitted only for a new, validated START with a new App erase.
 * It is not a retry of a previous unknown Flash operation.
 */
void Ra6m3PageWriterBegin(Ra6m3PageWriter *writer, Ra6m3ProgramPage program, void *context);
/* Adapt the existing engine's ordered four-byte writes to physical128-byte pages. */
unsigned char Ra6m3PageWriterPut(Ra6m3PageWriter *writer, unsigned long address,
                                const unsigned char *bytes);
/* Complete the final partial page before full image CRC/vector validation. */
unsigned char Ra6m3PageWriterFlush(Ra6m3PageWriter *writer);
/* RAM/session cleanup only. Never retries a program callback. */
void Ra6m3PageWriterCancel(Ra6m3PageWriter *writer);

#ifdef __cplusplus
}
#endif

#endif
