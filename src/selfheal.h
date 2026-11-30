#pragma once
#include <cstdint>
#include <optional>
#include <string>

#include "memory.h"

namespace selfheal {

std::optional<uintptr_t> fuzzyFind(const Memory& mem,
                                    uintptr_t base, size_t size,
                                    const uint8_t* bytes,
                                    const uint8_t* mask,
                                    size_t len,
                                    int maxDiff);

bool validateEntityList(const Memory& mem, uintptr_t addr,
                        int& scoreOut, std::string& reason);

bool validateLocalPlayer(const Memory& mem, uintptr_t addr,
                         int& scoreOut, std::string& reason);

bool validateViewMatrix(const Memory& mem, uintptr_t addr,
                        int& scoreOut, std::string& reason);

} // namespace selfheal
