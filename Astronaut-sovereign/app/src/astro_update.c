/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Update gate. The SDK looks for updates after connecting and every 24 hours,
 * and installs what it finds. With patches/0002 it asks here first.
 *
 * An update is installed only if its MD5 was approved on the serial port. The
 * approval names one exact file, survives a restart and works once.
 */
#include "astro_app.h"

#if !defined(ASTRO_BRINGUP) || (ASTRO_BRINGUP == 0)

#include "tal_api.h"

#define KEY_APPROVED "astro_ota_md5"
#define MD5_LENGTH   32

static bool __read_approved(char approved[MD5_LENGTH + 1])
{
    uint8_t *value = NULL;
    size_t   size  = 0;
    bool     found = false;

    if (OPRT_OK == tal_kv_get(KEY_APPROVED, &value, &size) && value) {
        found = size >= MD5_LENGTH;
        if (found) {
            memcpy(approved, value, MD5_LENGTH);
            approved[MD5_LENGTH] = '\0';
        }
        tal_kv_free(value);
    }
    return found;
}

/* The SDK reads these fields without checking that they exist. */
static bool __complete(const cJSON *upgrade)
{
    return cJSON_IsNumber(cJSON_GetObjectItem(upgrade, "type")) &&
           cJSON_IsString(cJSON_GetObjectItem(upgrade, "size")) &&
           cJSON_IsString(cJSON_GetObjectItem(upgrade, "httpsUrl")) &&
           cJSON_IsString(cJSON_GetObjectItem(upgrade, "hmac")) && cJSON_IsString(cJSON_GetObjectItem(upgrade, "md5"));
}

bool astro_update_approve(const cJSON *upgrade)
{
    char approved[MD5_LENGTH + 1] = {0};

    if (!__complete(upgrade)) {
        astro_console_write("Update refused: incomplete offer.");
        return false;
    }
    const char *md5 = cJSON_GetObjectItem(upgrade, "md5")->valuestring;
    if (!__read_approved(approved) || !update_approved(md5, approved)) {
        astro_console_printf("Update refused: not approved. MD5 %.32s", md5);
        return false;
    }
    if (OPRT_OK != tal_kv_del(KEY_APPROVED)) { /* an approval that stays could install twice */
        astro_console_write("Update refused: the approval could not be cleared.");
        return false;
    }
    astro_console_printf("Approved update starts. MD5 %.32s", md5);
    return true;
}

static void __cmd_approve(int argc, char *argv[])
{
    if (argc != 2 || !update_approved(argv[1], argv[1])) { /* 32 hexadecimal digits */
        astro_console_write("Usage: ota-approve <md5 of the UG file>");
        return;
    }
    if (OPRT_OK == tal_kv_set(KEY_APPROVED, (const uint8_t *)argv[1], MD5_LENGTH)) {
        astro_console_write("Approved once. Restart the device, or wait up to 24 hours.");
    } else {
        astro_console_write("Not stored.");
    }
}

static void __cmd_revoke(int argc, char *argv[])
{
    char approved[MD5_LENGTH + 1];

    (void)argc;
    (void)argv;
    tal_kv_del(KEY_APPROVED);
    astro_console_write(__read_approved(approved) ? "Approval NOT removed." : "No update is approved.");
}

void astro_update_init(void)
{
    static const ASTRO_COMMAND_T commands[] = {
        {"ota-approve", "ota-approve <md5>  allow one update", __cmd_approve},
        {"ota-revoke", "ota-revoke   withdraw the approval", __cmd_revoke},
    };
    astro_console_register(commands, sizeof(commands) / sizeof(commands[0]));
}

#endif /* !ASTRO_BRINGUP */
