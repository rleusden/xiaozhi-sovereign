/* SPDX-License-Identifier: Apache-2.0 */
#ifndef A53M_INTERNAL_H
#define A53M_INTERNAL_H

#include "tuya_cloud_types.h"

OPERATE_RET a53m_face_init(void);
void        a53m_face_sleep(void); /* blocks until the message has been sent */

OPERATE_RET a53m_battery_init(void);

#endif /* A53M_INTERNAL_H */
