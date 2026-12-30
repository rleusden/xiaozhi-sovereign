/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Licence handling. The SDK's own functions fall back to the licence area in
 * the chip's OTP and flash OTP, which on this device may hold the original
 * manufacturer's identity, and its "auth" command can also write OTP.
 *
 * This file uses key-value storage directly, with the SDK's key names, and
 * replaces the SDK commands. No tuya_authorize_* function may be used:
 * scripts/build.sh fails if the image contains the SDK's OTP licence code.
 */
#include "tal_api.h"

#include "astro_app.h"

#define KEY_UUID        "UUID_TUYAOPEN"
#define KEY_AUTHKEY     "AUTHKEY_TUYAOPEN"
#define UUID_LENGTH     20
#define AUTHKEY_LENGTH  32

static OPERATE_RET __load(const char *key, char *out, size_t length)
{
    uint8_t    *value = NULL;
    size_t      size  = 0;
    OPERATE_RET rt    = tal_kv_get(key, &value, &size);

    if (OPRT_OK != rt || NULL == value) {
        return OPRT_NOT_FOUND;
    }
    if (size >= length) {
        memcpy(out, value, length);
        out[length] = '\0';
    } else {
        rt = OPRT_INVALID_PARM;
    }
    tal_kv_free(value);
    return rt;
}

OPERATE_RET astro_auth_read(tuya_iot_license_t *licence)
{
    static char uuid[UUID_LENGTH + 1]; /* the cloud client keeps these pointers */
    static char authkey[AUTHKEY_LENGTH + 1];
    OPERATE_RET rt = OPRT_OK;

    TUYA_CALL_ERR_RETURN(__load(KEY_UUID, uuid, UUID_LENGTH));
    TUYA_CALL_ERR_RETURN(__load(KEY_AUTHKEY, authkey, AUTHKEY_LENGTH));
    licence->uuid    = uuid;
    licence->authkey = authkey;
    return rt;
}

static void __cmd_auth(int argc, char *argv[])
{
    if (argc != 3) {
        astro_console_write("Usage: auth <uuid> <authkey>   (stored in flash, never in OTP)");
        return;
    }
    if (strlen(argv[1]) != UUID_LENGTH || strlen(argv[2]) != AUTHKEY_LENGTH) {
        astro_console_write("The UUID must have 20 characters and the AuthKey 32.");
        return;
    }
    if (OPRT_OK == tal_kv_set(KEY_UUID, (const uint8_t *)argv[1], UUID_LENGTH) &&
        OPRT_OK == tal_kv_set(KEY_AUTHKEY, (const uint8_t *)argv[2], AUTHKEY_LENGTH)) {
        astro_console_write("Authorization write succeeds. Restart the device.");
    } else {
        astro_console_write("Authorization write failure.");
    }
}

static void __cmd_auth_read(int argc, char *argv[])
{
    tuya_iot_license_t licence = {0};
    char               line[64];

    (void)argc;
    (void)argv;
    if (OPRT_OK != astro_auth_read(&licence)) {
        astro_console_write("No licence stored.");
        return;
    }
    /* Never print the AuthKey, so logs can be shared. */
    snprintf(line, sizeof(line), "UUID: %.6s..., AuthKey: stored", licence.uuid);
    astro_console_write(line);
}

static void __cmd_auth_reset(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    int uuid    = tal_kv_del(KEY_UUID);
    int authkey = tal_kv_del(KEY_AUTHKEY);

    astro_console_write(OPRT_OK == uuid && OPRT_OK == authkey ? "Licence removed." : "No complete licence was stored.");
}

OPERATE_RET astro_auth_init(void)
{
    static const ASTRO_COMMAND_T commands[] = {
        {"auth", "auth <uuid> <authkey>", __cmd_auth},
        {"auth-read", "auth-read    is a licence stored?", __cmd_auth_read},
        {"auth-reset", "auth-reset   remove the licence", __cmd_auth_reset},
    };
    astro_console_register(commands, sizeof(commands) / sizeof(commands[0]));
    return OPRT_OK;
}
