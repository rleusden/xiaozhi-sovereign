/* SPDX-License-Identifier: Apache-2.0 */
/* The few SDK definitions that tal_kv.c needs, for tests on a PC. */
#ifndef ASTRO_TEST_TAL_API_H
#define ASTRO_TEST_TAL_API_H
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef int   OPERATE_RET;
typedef bool  BOOL_T;
typedef void *MUTEX_HANDLE;
typedef void *TUYA_FILE;
typedef void *TUYA_DIR;
typedef void *TUYA_FILEINFO;
#define TRUE  true
#define FALSE false
enum { OPRT_OK = 0, OPRT_COM_ERROR = -1, OPRT_INVALID_PARM = -2, OPRT_MALLOC_FAILED = -3, OPRT_NOT_SUPPORTED = -4,
       OPRT_NOT_FOUND = -5, OPRT_FILE_OPEN_FAILED = -6, OPRT_KVS_WR_FAIL = -7, OPRT_KVS_RD_FAIL = -8,
       OPRT_RESOURCE_NOT_READY = -9 };
#define PR_ERR(...)       ((void)0)
#define PR_WARN(...)      ((void)0)
#define PR_DEBUG(...)     ((void)0)
#define PR_DEBUG_RAW(...) ((void)0)
#define tal_malloc              malloc
#define tal_free                free
#define tal_system_sleep(ms)    ((void)(ms))
#define tal_mutex_create_init(m) (*(m) = (m), OPRT_OK)
#define tal_mutex_lock(m)       ((void)(m))
#define tal_mutex_unlock(m)     ((void)(m))
#define TUYA_FLASH_TYPE_UF 0
typedef struct { struct { uint32_t block_size, start_addr, size; } partition[1]; } TUYA_FLASH_BASE_INFO_T;
OPERATE_RET tkl_flash_read(uint32_t a, uint8_t *d, uint32_t n);
OPERATE_RET tkl_flash_write(uint32_t a, const uint8_t *s, uint32_t n);
OPERATE_RET tkl_flash_erase(uint32_t a, uint32_t n);
OPERATE_RET tkl_flash_get_one_type_info(int type, TUYA_FLASH_BASE_INFO_T *info);
TUYA_FILE tal_fopen(const char *path, const char *mode);
int tal_fclose(TUYA_FILE f);
int tal_fread(void *buf, int n, TUYA_FILE f);
int tal_fwrite(void *buf, int n, TUYA_FILE f);
int tal_fsync(TUYA_FILE f);
int tal_fgetsize(const char *path);
int tal_fs_remove(const char *path);
int tal_dir_open(const char *path, TUYA_DIR *dir);
int tal_dir_close(TUYA_DIR dir);
int tal_dir_read(TUYA_DIR dir, TUYA_FILEINFO *info);
int tal_dir_name(TUYA_FILEINFO info, const char **name);
int tal_sha256_ret(const uint8_t *in, size_t n, uint8_t out[32], int is224);
int tal_aes128_cbc_encode(uint8_t *in, uint32_t n, uint8_t *key, uint8_t *iv, uint8_t **out, uint32_t *out_n);
int tal_aes128_cbc_decode(uint8_t *in, uint32_t n, uint8_t *key, uint8_t *iv, uint8_t **out, uint32_t *out_n);
#define tal_aes_free_data free
#endif
