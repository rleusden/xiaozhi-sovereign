/* SPDX-License-Identifier: Apache-2.0 */
/* File functions on littlefs like tal_fs.c; the encryption only pads. */
#include "tal_api.h"
#include "lfs.h"
extern lfs_t *tal_lfs_get(void);

void test_restart(void) { memset(tal_lfs_get(), 0, sizeof(lfs_t)); } /* the leak of the old buffers does not matter */

TUYA_FILE tal_fopen(const char *path, const char *mode)
{
    lfs_file_t *f = calloc(1, sizeof(*f));
    int flags = mode[0] == 'w' ? LFS_O_RDWR | LFS_O_CREAT | LFS_O_TRUNC : LFS_O_RDONLY;
    if (lfs_file_open(tal_lfs_get(), f, path, flags)) { free(f); return NULL; }
    return f;
}
int tal_fclose(TUYA_FILE f) { int r = lfs_file_close(tal_lfs_get(), f); free(f); return r; }
int tal_fread(void *b, int n, TUYA_FILE f) { return lfs_file_read(tal_lfs_get(), f, b, n); }
int tal_fwrite(void *b, int n, TUYA_FILE f) { return lfs_file_write(tal_lfs_get(), f, b, n); }
int tal_fsync(TUYA_FILE f) { return lfs_file_sync(tal_lfs_get(), f); }
int tal_fgetsize(const char *p) { struct lfs_info i; return lfs_stat(tal_lfs_get(), p, &i) ? -1 : (int)i.size; }
int tal_fs_remove(const char *p) { return lfs_remove(tal_lfs_get(), p); }
int tal_dir_open(const char *p, TUYA_DIR *d) { (void)p; (void)d; return -1; }
int tal_dir_close(TUYA_DIR d) { (void)d; return 0; }
int tal_dir_read(TUYA_DIR d, TUYA_FILEINFO *i) { (void)d; (void)i; return -1; }
int tal_dir_name(TUYA_FILEINFO i, const char **n) { (void)i; (void)n; return -1; }
int tal_sha256_ret(const uint8_t *in, size_t n, uint8_t out[32], int x) { (void)x; memset(out, 0, 32); memcpy(out, in, n); return 0; }
int tal_aes128_cbc_encode(uint8_t *in, uint32_t n, uint8_t *k, uint8_t *iv, uint8_t **out, uint32_t *on)
{
    uint8_t pad = (uint8_t)(16 - n % 16);
    (void)k; (void)iv;
    *on = n + pad; *out = malloc(*on); memcpy(*out, in, n); memset(*out + n, pad, pad);
    return 0;
}
int tal_aes128_cbc_decode(uint8_t *in, uint32_t n, uint8_t *k, uint8_t *iv, uint8_t **out, uint32_t *on)
{
    (void)k; (void)iv;
    *on = n; *out = malloc(n); memcpy(*out, in, n);
    return 0;
}
int kv_serialize(const void *d, uint32_t c, char **o, uint32_t *n) { (void)d; (void)c; (void)o; (void)n; return -1; }
int kv_deserialize(const char *i, void *d, uint32_t c) { (void)i; (void)d; (void)c; return -1; }
