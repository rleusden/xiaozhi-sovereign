# Experimental Tuya audio backend

Requires a separately deployed compatible worker. Keep the software device identity and Tuya credentials on that worker. Only one client should use a registration at a time. This adapter does not provide a cross-process lock. Audio is sent to Tuya.

Copy compose.tuya.example.yaml to compose.tuya.yaml. Supply TUYA_WORKER_HOST, TUYA_CLIENT_CERT_DIR (absolute path outside the checkout) and XIAOZHI_ALLOWED_DEVICE_ID in a private .env. The default worker port is 9443. Mount only ca.crt, gateway.crt and gateway.key, readable by the gateway UID. Use a dedicated CA and a server certificate matching the host. Never mount the CA private key. Set the normal gateway build and bootstrap secrets as described in the gateway README. Use a clean build directory. Do not copy deployment directories into Git.

    docker compose -f compose.yaml -f compose.tuya.yaml config --quiet
    docker compose -f compose.yaml -f compose.tuya.yaml up -d --build gateway

Validate the authenticated /gateway/info response and a short audio turn. To switch back, run the base Compose project with the original backend configuration. The example uses /run/tuya-tls. For an existing mount at another location set TUYA_TLS_DIR to the actual in-container path.

## Worker protocol

One mutually authenticated TLS connection per turn. Send ASCII HAR1, an unsigned 32-bit big-endian byte count and mono 16 kHz signed 16-bit little-endian PCM (maximum 30 seconds). Receive the same length prefix followed by PCM of the same format (maximum 60 seconds). The gateway buffers the reply and converts it to 24 kHz. There is no transcript or text-only response. Cancellation closes the connection. A long reply can exceed the device playback deadline. Test the device separately.
