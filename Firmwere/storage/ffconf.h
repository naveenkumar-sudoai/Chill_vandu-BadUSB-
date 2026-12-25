/*
 * FatFs R0.15 configuration for Chill Vandu Rev 2.0.
 *
 * Two logical volumes are used:
 *   0: microSD (PIO SPI, 1-bit mode)
 *   1: reserved QSPI flash region (fallback)
 */

#ifndef CHILL_VANDU_FFCONF_H
#define CHILL_VANDU_FFCONF_H

#define FFCONF_DEF 80286

/* --- Function configuration --- */
#define FF_FS_READONLY 0
#define FF_FS_MINIMIZE 0
#define FF_USE_FIND 0
#define FF_USE_MKFS 1
#define FF_USE_FASTSEEK 0
#define FF_USE_EXPAND 0
#define FF_USE_CHMOD 0
#define FF_USE_LABEL 0
#define FF_USE_FORWARD 0
#define FF_USE_STRFUNC 0
#define FF_PRINT_LLI 0
#define FF_PRINT_FLOAT 0
#define FF_STRF_ENCODE 0

/* --- Locale and namespace --- */
#define FF_CODE_PAGE 437
/*
 * Static LFN working buffer: no heap dependency.  FF_MAX_LFN is deliberately
 * moderate because all firmware-created paths are short; this leaves more
 * SRAM for TinyUSB and the action engines.
 */
#define FF_USE_LFN 1
#define FF_MAX_LFN 127
#define FF_LFN_UNICODE 2
#define FF_LFN_BUF 128
#define FF_SFN_BUF 12
#define FF_FS_RPATH 0

/* --- Drive/volume configuration --- */
#define FF_VOLUMES 2
#define FF_STR_VOLUME_ID 0
#define FF_VOLUME_STRS "SD", "FLASH"
#define FF_MULTI_PARTITION 0
#define FF_MIN_SS 512
#define FF_MAX_SS 512
#define FF_LBA64 1
#define FF_MIN_GPT 0x10000000
#define FF_USE_TRIM 0

/* --- System configuration --- */
#define FF_FS_TINY 0
#define FF_FS_EXFAT 1
#define FF_FS_NORTC 1
#define FF_NORTC_MON 1
#define FF_NORTC_MDAY 1
#define FF_NORTC_YEAR 2026
#define FF_FS_NOFSINFO 0
#define FF_FS_LOCK 0
#define FF_FS_REENTRANT 0
#define FF_FS_TIMEOUT 1000

#endif
