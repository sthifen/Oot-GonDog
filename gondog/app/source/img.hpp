#pragma once
#include <cstdint>
#include <vector>
struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> px; // w*h*3
    bool empty() const { return w <= 0 || h <= 0; }
};
