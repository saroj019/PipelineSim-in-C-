#include "memory.h"
#include <iostream>
#include <iomanip>

void DataMemory::dump(uint32_t from_word, uint32_t count) const {
    std::cout << "\n=== Data Memory [word " << from_word
              << " .. " << (from_word + count - 1) << "] ===\n";
    for (uint32_t i = from_word; i < from_word + count && i < mem_.size(); i++) {
        if (mem_[i] != 0) {
            std::cout << "  [" << std::setw(4) << (i * 4) << "] = "
                      << mem_[i] << "\n";
        }
    }
}
