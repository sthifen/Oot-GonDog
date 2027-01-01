#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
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
// got: se llama mientras baja, con los bytes que van.
HttpResult http_get(const std::string& url, const std::atomic<bool>* cancel = nullptr, long timeout_s = 30, long first = 0,
                    const std::function<void(uint64_t)>& got = {});

bool net_stuck(); // quedó una petición abandonada que no termina
std::string local_ip(); // "" sin red
