#ifndef ISP_PROJECT_CONFIG_H
#define ISP_PROJECT_CONFIG_H
/* Editable device link settings; keep FSP configuration and paired images aligned. */
#define ISP_CONTRACT_ID (3UL)
#define ISP_UPDATE_TRANSPORT (4UL)
#define ISP_BOOT_PROTOCOL_ID (88UL)
#define ISP_BUS_RATE (115200UL)
#define ISP_POLICY_UART_BAUD (115200UL)
#define ISP_LINK_PARAMETER_0 (0UL)
#define ISP_LINK_PARAMETER_1 (0UL)
#define ISP_I2C_ADDRESS (32UL)
#define RA6M3_LOG_ENABLE (0UL)
/* Boot text only. Keep FACI protection and protocol behavior independent. */
#ifndef RA6M3_BOOT_LOG_ENABLE
#define RA6M3_BOOT_LOG_ENABLE (0UL)
#endif
#if (RA6M3_BOOT_LOG_ENABLE != 0UL) && (RA6M3_BOOT_LOG_ENABLE != 1UL)
#error RA6M3_BOOT_LOG_ENABLE_must_be_0_or_1
#endif
#endif
