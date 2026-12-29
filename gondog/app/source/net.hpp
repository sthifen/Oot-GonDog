#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

void net_init();
void net_exit();

struct HttpResult {
    bool ok = false;
    long status = 0;
    std::string content_type;
    std::string final_url;
    std::vector<uint8_t> body;
    std::string error;
};

// GET sencillo. cancel puede apuntar a una bandera para abortar.
// first: pedir solo esos primeros bytes (0 = todo).
HttpResult http_get(const std::string& url, const std::atomic<bool>* cancel = nullptr, long timeout_s = 30, long first = 0);

bool net_stuck(); // quedó una petición abandonada que no termina
std::string local_ip(); // "" sin red
