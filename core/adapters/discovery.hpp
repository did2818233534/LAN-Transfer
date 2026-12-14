#pragma once
#include <cstdint>
#include <vector>

// Addresses are stored in network byte order. No scanning of individual hosts.
std::vector<uint32_t> destinations();
