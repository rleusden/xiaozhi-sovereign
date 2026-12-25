#pragma once
// Both endpoints must match your trusted reverse proxy, including port and trailing slash.
constexpr char bootstrap_url[] = "https://gateway.example.invalid/xiaozhi/ota/";
constexpr char allowed_socket[] = "wss://gateway.example.invalid:8443/xiaozhi/ws";
constexpr char time_server[] = "pool.ntp.org";
