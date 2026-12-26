#pragma once
#include "types.h"
namespace sanket {
void hmacSha256(const uint8_t* key, size_t keyLen, const uint8_t* data, size_t len, uint8_t out[32]);   // key up to 64 bytes
}
