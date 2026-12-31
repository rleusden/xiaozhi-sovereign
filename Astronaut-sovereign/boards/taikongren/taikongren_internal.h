/* SPDX-License-Identifier: Apache-2.0 */
#ifndef TAIKONGREN_INTERNAL_H
#define TAIKONGREN_INTERNAL_H

#include "tuya_cloud_types.h"

OPERATE_RET taikongren_face_init(void);
void        taikongren_face_sleep(void); /* blocks until the message has been sent */

OPERATE_RET taikongren_battery_init(void);

#endif /* TAIKONGREN_INTERNAL_H */
