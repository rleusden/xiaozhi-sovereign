/* SPDX-License-Identifier: Apache-2.0 */
/* Runs the SDK's real tal_kv.c and littlefs on a simulated flash. */
#include <stdio.h>
#include "tal_kv.h"
#include "tkl_flash.h"

static uint8_t flash[65536], before[65536];
static int     bad_reads, checks, failures;
extern void    test_restart(void);

#define CHECK(x) do { checks++; if (!(x)) { failures++; printf("line %d: %s\n", __LINE__, #x); } } while (0)

OPERATE_RET tkl_flash_read(uint32_t a, uint8_t *d, uint32_t n)
{
    memcpy(d, flash + a, n);
    if (bad_reads > 0) {
        bad_reads--;
        memset(d, 0x5A, n); /* wrong data without an error, as the T5 driver can do */
    }
    return OPRT_OK;
}
OPERATE_RET tkl_flash_write(uint32_t a, const uint8_t *s, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) flash[a + i] &= s[i];
    return OPRT_OK;
}
OPERATE_RET tkl_flash_erase(uint32_t a, uint32_t n) { memset(flash + a, 0xFF, n); return OPRT_OK; }
OPERATE_RET tkl_flash_get_one_type_info(int t, TUYA_FLASH_BASE_INFO_T *i)
{
    (void)t;
    i->partition[0].block_size = 4096; i->partition[0].start_addr = 0; i->partition[0].size = sizeof(flash);
    return OPRT_OK;
}

static int start(void)
{
    static tal_kv_cfg_t cfg = {.seed = "0123456789abcdef", .key = "fedcba9876543210"};
    test_restart();
    return tal_kv_init(&cfg);
}
static int has_licence(void)
{
    uint8_t *v = NULL; size_t n = 0;
    int ok = OPRT_OK == tal_kv_get("K", &v, &n) && n == 7 && 0 == memcmp(v, "LICENCE", 7);
    if (v) tal_kv_free(v);
    return ok;
}

int main(void)
{
    memset(flash, 0xFF, sizeof(flash));
    CHECK(OPRT_OK == start());
    CHECK(OPRT_OK == tal_kv_set("K", (const uint8_t *)"LICENCE", 7) && has_licence());
    CHECK(OPRT_OK == start() && has_licence());
#ifdef ORIGINAL
    bad_reads = 2;
    start();
    printf("unpatched SDK after one failed opening: licence %s\n", has_licence() ? "kept" : "LOST");
    return has_licence();
#else
    int error = 0, tries = 0;
    CHECK(TAL_KV_OK == tal_kv_state(&error, &tries) && tries == 1 && error == 0);
    CHECK(OPRT_OK != tal_kv_erase_damaged() && has_licence()); /* refused on good storage */

    bad_reads = 2; /* one failed opening */
    CHECK(OPRT_OK == start() && has_licence());
    CHECK(TAL_KV_OK == tal_kv_state(&error, &tries) && tries == 2 && error != 0);

    memcpy(before, flash, sizeof(flash));
    bad_reads = 1000; /* every opening fails */
    CHECK(OPRT_OK != start() && TAL_KV_DAMAGED == tal_kv_state(NULL, NULL));
    bad_reads = 0;
    CHECK(0 == memcmp(before, flash, sizeof(flash)));
    uint8_t *v; size_t n;
    CHECK(OPRT_OK != tal_kv_get("K", &v, &n) && OPRT_OK != tal_kv_set("K", (const uint8_t *)"x", 1));
    CHECK(OPRT_OK != tal_kv_del("K") && 0 == memcmp(before, flash, sizeof(flash)));
    CHECK(OPRT_OK == start() && has_licence()); /* next start: all still there */

    memset(flash, 0x33, sizeof(flash)); /* foreign data */
    memcpy(before, flash, sizeof(flash));
    CHECK(OPRT_OK != start() && 0 == memcmp(before, flash, sizeof(flash)));
    CHECK(OPRT_OK == tal_kv_erase_damaged() && TAL_KV_NEW == tal_kv_state(NULL, NULL));
    CHECK(OPRT_OK == tal_kv_set("K", (const uint8_t *)"LICENCE", 7) && OPRT_OK == start() && has_licence());
    printf("storage: %d checks, %d failures\n", checks, failures);
    return failures != 0;
#endif
}
