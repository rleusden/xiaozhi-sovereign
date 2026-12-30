/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * PETRA test protocol: parsing, request life cycle and event output.
 * No SDK dependencies and no threads, so it is tested on a PC.
 * Specification: docs/petra-protocol.md
 */
#ifndef ASTRO_PETRA_CORE_H
#define ASTRO_PETRA_CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PETRA_PREFIX         "@PETRA "
#define PETRA_VERSION        2
#define PETRA_MAX_LINE       4096 /* one request line without line ending */
#define PETRA_MAX_TEXT       1024 /* question, UTF-8 bytes after JSON decoding */
#define PETRA_MAX_ID         64
#define PETRA_MAX_CHUNK      256  /* answer text per event, UTF-8 bytes */

#define PETRA_START_MS       30000  /* no answer or no progress */
#define PETRA_TOTAL_MS       180000 /* whole answer including speech */
#define PETRA_AFTER_SPEECH_MS 500
#define PETRA_NO_SPEECH_MS   5000   /* text finished, speech never started */
#define PETRA_DRAIN_MS       2000   /* silence needed after a failed request */
#define PETRA_RESET_QUIET_MS 300    /* same, after a new session */

typedef enum {
    PETRA_RESET_OK = 0,
    PETRA_RESET_UNSUPPORTED, /* no different session came out of it */
    PETRA_RESET_FAILED,      /* the old session is closed, no new one opened */
} PETRA_RESET_E;

typedef struct {
    void (*emit)(const char *line);     /* one complete line, without line ending */
    bool (*send)(const char *question); /* hand the question to the agent */
    void (*finish)(bool cancel);        /* answer over; cancel = stop the agent */
    PETRA_RESET_E (*reset)(uint32_t *session); /* may block; NULL = not supported */
} PETRA_OPS_T;

typedef struct {
    bool     online;
    bool     ready;    /* online, and not in a spoken conversation */
    bool     speaking;
    uint32_t session;  /* changes when the agent starts without earlier context */
    bool        session_open;
    const char *network; /* first step that does not work, or "ready" */
} PETRA_DEVICE_T;

typedef enum { PETRA_IDLE = 0, PETRA_ACTIVE, PETRA_DRAIN } PETRA_PHASE_E;

typedef struct {
    PETRA_OPS_T    ops;
    const char    *firmware;
    const char    *character;
    const char    *boot_id;
    uint32_t       now;
    PETRA_DEVICE_T device;
    PETRA_PHASE_E  phase;
    bool           announced_ready;
    uint32_t       seq;
    /* current request */
    char     id[PETRA_MAX_ID + 1];
    uint32_t chunks, bytes;
    bool     text_done, spoke;
    uint32_t started_ms, activity_ms, drain_ms;
    bool     restart_quiet; /* start waiting for silence at the next poll */
} PETRA_CORE_T;

typedef enum { PETRA_TEXT_PART = 0, PETRA_TEXT_END } PETRA_TEXT_E;

/* Times are a free-running millisecond counter; it may wrap. */
void petra_init(PETRA_CORE_T *core, uint32_t now, const PETRA_OPS_T *ops, const char *firmware, const char *character,
                const char *boot_id);
/* A request without prefix and line ending. too_long: the line did not fit. */
void petra_line(PETRA_CORE_T *core, uint32_t now, const char *line, size_t length, bool too_long);
/* Answer text from the agent. */
void petra_text(PETRA_CORE_T *core, uint32_t now, PETRA_TEXT_E kind, const char *text, size_t length);
/* Somebody pressed the button, or data was lost. */
void petra_abort(PETRA_CORE_T *core, uint32_t now, const char *code);
/* Call regularly with the current device condition. */
void petra_poll(PETRA_CORE_T *core, uint32_t now, const PETRA_DEVICE_T *device);

/* Length of the valid UTF-8 character at p, or 0. */
size_t petra_utf8_length(const char *p, size_t available);

#endif /* ASTRO_PETRA_CORE_H */
