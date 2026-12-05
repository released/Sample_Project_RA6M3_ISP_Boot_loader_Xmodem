/*_____ I N C L U D E S ____________________________________________________*/
#include <stdint.h>
#include <string.h>
#include "isp_project_config.h"
#include "ra6m3_isp.h"
#include "ra6m3_image_contract.h"
#include "image_metadata.h"

/*_____ D E C L A R A T I O N S ____________________________________________*/

/*_____ D E F I N I T I O N S ______________________________________________*/

/*_____ M A C R O S ________________________________________________________*/

/*_____ F U N C T I O N S __________________________________________________*/
unsigned char Ra6m3MetadataCheck(const unsigned long *words)
{
    return (unsigned char)(ImageMetadataValidate(words) == IMAGE_METADATA_OK);
}

unsigned char Ra6m3FlashRead(unsigned long address, unsigned char *bytes, unsigned short size)
{
    if (bytes == 0 || address < RA6M3_IMAGE_APP_START ||
        address >= RA6M3_IMAGE_RESERVED_START || size > RA6M3_IMAGE_RESERVED_START - address)
    {
        return 0U;
    }
    memcpy(bytes, (const void *)(uintptr_t)address, size);
    return 1U;
}

unsigned char Ra6m3ImageVerify(unsigned long size, unsigned long crc)
{
    const unsigned char *image;
    const unsigned long *metadata;
    unsigned long calculated;
    unsigned long at;
    unsigned char bit;

#if defined(ISP_DEVICE_BOOT)
    if (!Ra6m3FlashFlush())
    {
        return 0U;
    }
#endif
    if (size < RA6M3_IMAGE_MINIMUM_SIZE || size > RA6M3_IMAGE_APP_CAPACITY || (size & 3UL))
    {
        return 0U;
    }
    image = (const unsigned char *)(uintptr_t)RA6M3_IMAGE_APP_START;
    metadata = (const unsigned long *)(uintptr_t)(RA6M3_IMAGE_APP_START + RA6M3_IMAGE_METADATA_OFFSET);
    if (!Ra6m3MetadataCheck(metadata) || metadata[6] != size ||
        Ra6m3VectorsValidate(image, size) != RA6M3_VECTORS_OK ||
        Ra6m3ImageRead32(image + size - 4UL) != crc)
    {
        return 0U;
    }
    calculated = 0xFFFFFFFFUL;
    for (at = 0UL; at < size - 4UL; ++at)
    {
        calculated ^= image[at];
        for (bit = 0U; bit < 8U; ++bit)
        {
            calculated = (calculated >> 1) ^ ((calculated & 1UL) ? 0xEDB88320UL : 0UL);
        }
    }
    return (unsigned char)((calculated ^ 0xFFFFFFFFUL) == crc);
}

unsigned char Ra6m3Installed(unsigned long *version, unsigned long *build,
                            unsigned long *size, unsigned char *control)
{
    const unsigned long *metadata;
    const unsigned char *image;

    *version = 0UL;
    *build = 0UL;
    *size = 0UL;
    *control = 0U;
    metadata = (const unsigned long *)(uintptr_t)(RA6M3_IMAGE_APP_START + RA6M3_IMAGE_METADATA_OFFSET);
    image = (const unsigned char *)(uintptr_t)RA6M3_IMAGE_APP_START;
    if (!Ra6m3MetadataCheck(metadata) ||
        !Ra6m3ImageVerify(metadata[6], Ra6m3ImageRead32(image + metadata[6] - 4UL)))
    {
        return 0U;
    }
    *version = metadata[4];
    *build = metadata[5];
    *size = metadata[6];
    *control = (unsigned char)metadata[29];
    return 1U;
}
