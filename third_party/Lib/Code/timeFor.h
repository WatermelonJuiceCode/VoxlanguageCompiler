#ifndef TIME_FOR_H
#define TIME_FOR_H

#include <chrono>
#include <cstdint>

namespace random {
    inline int64_t vox_time_now() {
        using namespace std::chrono;
        return duration_cast<milliseconds>(
            system_clock::now().time_since_epoch()
        ).count();
    }
}

#endif